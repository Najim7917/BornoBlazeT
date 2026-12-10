#include <algorithm>
#include <array>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <iostream>
#include <memory>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

namespace bornoblaze {
namespace {

// ============================================================
// FAST ASCII HELPERS (LOCALE-INDEPENDENT, NO UB)
// ============================================================

[[nodiscard]] constexpr bool isAsciiUpper(unsigned char ch) noexcept {
    return ch >= 'A' && ch <= 'Z';
}

[[nodiscard]] constexpr bool isAsciiLower(unsigned char ch) noexcept {
    return ch >= 'a' && ch <= 'z';
}

[[nodiscard]] constexpr char toAsciiLower(unsigned char ch) noexcept {
    return isAsciiUpper(ch) ? static_cast<char>(ch + ('a' - 'A'))
                            : static_cast<char>(ch);
}

[[nodiscard]] constexpr char toAsciiUpper(unsigned char ch) noexcept {
    return isAsciiLower(ch) ? static_cast<char>(ch - ('a' - 'A'))
                            : static_cast<char>(ch);
}

[[nodiscard]] [[maybe_unused]] constexpr bool isAsciiSpaceOrPunct(unsigned char ch) noexcept {
    if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r'
        || ch == '\v' || ch == '\f') {
        return true;
    }
    return (ch >= 33 && ch <= 47)
        || (ch >= 58 && ch <= 64)
        || (ch >= 91 && ch <= 96)
        || (ch >= 123 && ch <= 126);
}

// ============================================================
// 1. THREAD POOL (RAII MOVE-ONLY TASKS, NO SHARED_PTR OVERHEAD)
//    Background workers are used for alternative suggestions.
// ============================================================

class MoveOnlyTask {
public:
    MoveOnlyTask() = default;

    template<class Fn,
             class = std::enable_if_t<
                 !std::is_same_v<std::decay_t<Fn>, MoveOnlyTask>>>
    explicit MoveOnlyTask(Fn&& fn)
        : impl_(std::make_unique<Model<std::decay_t<Fn>>>(std::forward<Fn>(fn))) {}

    MoveOnlyTask(const MoveOnlyTask&) = delete;
    MoveOnlyTask& operator=(const MoveOnlyTask&) = delete;

    MoveOnlyTask(MoveOnlyTask&&) noexcept = default;
    MoveOnlyTask& operator=(MoveOnlyTask&&) noexcept = default;

    explicit operator bool() const noexcept {
        return static_cast<bool>(impl_);
    }

    void operator()() const {
        if (impl_) {
            impl_->invoke();
        }
    }

private:
    struct Concept {
        virtual ~Concept() = default;
        virtual void invoke() = 0;
    };

    template<class Fn>
    struct Model final : Concept {
        Fn fn;
        explicit Model(Fn&& f) : fn(std::move(f)) {}
        void invoke() override { fn(); }
    };

    std::unique_ptr<Concept> impl_;
};

class ThreadPool {
public:
    explicit ThreadPool(std::size_t threadCount) {
        threadCount = std::max<std::size_t>(1, threadCount);
        workers_.reserve(threadCount);

        for (std::size_t i = 0; i < threadCount; ++i) {
            workers_.emplace_back([this] {
                for (;;) {
                    MoveOnlyTask task;
                    {
                        std::unique_lock lock(mutex_);
                        condition_.wait(lock, [this] {
                            return stopping_ || !tasks_.empty();
                        });

                        if (stopping_ && tasks_.empty()) {
                            return;
                        }

                        task = std::move(tasks_.front());
                        tasks_.pop();
                    }
                    task();
                }
            });
        }
    }

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    ~ThreadPool() {
        {
            std::lock_guard lock(mutex_);
            stopping_ = true;
        }
        condition_.notify_all();

        for (auto& worker : workers_) {
            if (worker.joinable()) {
                worker.join();
            }
        }
    }

    template<class Function>
    auto submit(Function&& function)
        -> std::future<std::invoke_result_t<Function>> {

        using Result = std::invoke_result_t<Function>;
        std::packaged_task<Result()> packaged(std::forward<Function>(function));
        auto result = packaged.get_future();

        {
            std::lock_guard lock(mutex_);
            if (stopping_) {
                throw std::runtime_error("ThreadPool is stopping");
            }
            tasks_.emplace(std::move(packaged));
        }

        condition_.notify_one();
        return result;
    }

private:
    std::vector<std::thread> workers_;
    std::queue<MoveOnlyTask> tasks_;
    std::mutex mutex_;
    std::condition_variable condition_;
    bool stopping_ = false;
};

// ============================================================
// MODULAR RULE FILES (the rest of the original engine is unchanged)
// Edit these files to tune mappings, phonetic conversion and suggestions.
// ============================================================
#include "keymap.h"
#include "phoneticrules.h"
#include "suggestionrules.h"

// ============================================================
// 6. TERMINAL INPUT MODE
// ============================================================

class ConsoleInput {
public:
    ConsoleInput() {
#ifdef _WIN32
        SetConsoleOutputCP(CP_UTF8);
        SetConsoleCP(CP_UTF8);

        HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
        if (handle != INVALID_HANDLE_VALUE && GetConsoleMode(handle, &oldMode_)) {
            SetConsoleMode(
                handle,
                oldMode_ | ENABLE_VIRTUAL_TERMINAL_PROCESSING
            );
            restoreMode_ = true;
        }
#else
        if (tcgetattr(STDIN_FILENO, &oldTermios_) == 0) {
            termios raw = oldTermios_;
            raw.c_lflag &= static_cast<tcflag_t>(~(ICANON | ECHO));
            raw.c_iflag &= static_cast<tcflag_t>(~(IXON | ICRNL));
            raw.c_cc[VMIN] = 1;
            raw.c_cc[VTIME] = 0;
            restoreTermios_ = (tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0);
        }
#endif
    }

    ConsoleInput(const ConsoleInput&) = delete;
    ConsoleInput& operator=(const ConsoleInput&) = delete;

    ~ConsoleInput() {
#ifdef _WIN32
        if (restoreMode_) {
            SetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), oldMode_);
        }
#else
        if (restoreTermios_) {
            tcsetattr(STDIN_FILENO, TCSANOW, &oldTermios_);
        }
#endif
    }

    [[nodiscard]] int readKey() {
#ifdef _WIN32
        // Expand repeated key events one character at a time.
        if (repeatsRemaining_ > 0) {
            --repeatsRemaining_;
            return repeatedKey_;
        }

        HANDLE inputHandle = GetStdHandle(STD_INPUT_HANDLE);
        if (inputHandle == INVALID_HANDLE_VALUE || inputHandle == nullptr) {
            return -1;
        }

        for (;;) {
            INPUT_RECORD record{};
            DWORD eventsRead = 0;
            if (!ReadConsoleInputW(inputHandle, &record, 1, &eventsRead)
                || eventsRead == 0) {
                return -1;
            }

            if (record.EventType == FOCUS_EVENT) {
                // A Shift release may be missed while the window is out of
                // focus, so never carry a held Shift across a focus change.
                shiftHeld_ = false;
                capsKeyHeld_ = false;
                continue;
            }
            if (record.EventType != KEY_EVENT) {
                continue;
            }

            const KEY_EVENT_RECORD& keyEvent = record.Event.KeyEvent;

            // Track the Shift and Caps Lock keys themselves. This is the
            // most reliable source: it does not depend on the character
            // the console builds, which Caps Lock has already flipped.
            const WORD vk = keyEvent.wVirtualKeyCode;
            if (vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT) {
                shiftHeld_ = (keyEvent.bKeyDown != FALSE);
                sawShiftEvent_ = true;
                continue;
            }
            if (vk == VK_CAPITAL) {
                if (keyEvent.bKeyDown) {
                    if (!capsKeyHeld_) {
                        capsToggled_ = !capsToggled_; // Ignore auto-repeat.
                        capsKeyHeld_ = true;
                    }
                } else {
                    capsKeyHeld_ = false;
                }
                continue;
            }

            if (!keyEvent.bKeyDown) {
                continue;
            }

            const wchar_t character = keyEvent.uChar.UnicodeChar;
            if (character == L'\0') {
                continue; // Ignore function and extended keys.
            }

            int key = static_cast<int>(character);
            if ((key >= 'A' && key <= 'Z') || (key >= 'a' && key <= 'z')) {
                // Only Shift may change the case. Caps Lock must never matter.
                const bool charIsUpper = (key >= 'A' && key <= 'Z');

                if (!capsInitialised_) {
                    capsToggled_ = (GetKeyState(VK_CAPITAL) & 0x0001) != 0;
                    capsInitialised_ = true;
                }
                const bool capsOn =
                    capsToggled_
                    || (keyEvent.dwControlKeyState & CAPSLOCK_ON) != 0;

                const bool asyncShift = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
                // If Shift key events reach us, they are authoritative.
                // Otherwise undo Caps Lock's effect on the letter the console gave us.
                //   Caps off: 'A' => Shift,  'a' => no Shift
                //   Caps on : 'a' => Shift,  'A' => no Shift
                const bool shiftPressed = sawShiftEvent_
                    ? (shiftHeld_ || asyncShift)
                    : ((charIsUpper != capsOn) || asyncShift);

                if (debugKeys_) {
                    std::fprintf(stderr,
                        "[key] char=%c vk=0x%02X ctrl=0x%04lX caps=%d "
                        "shiftHeld=%d sawShift=%d -> %s\n",
                        static_cast<char>(key), vk,
                        static_cast<unsigned long>(keyEvent.dwControlKeyState),
                        capsOn ? 1 : 0, shiftHeld_ ? 1 : 0,
                        sawShiftEvent_ ? 1 : 0,
                        shiftPressed ? "UPPER" : "lower");
                }
                const auto letter = static_cast<unsigned char>(key);
                key = shiftPressed
                    ? static_cast<int>(toAsciiUpper(letter))
                    : static_cast<int>(toAsciiLower(letter));
            }

            repeatedKey_ = key;
            repeatsRemaining_ = keyEvent.wRepeatCount > 1
                ? static_cast<WORD>(keyEvent.wRepeatCount - 1)
                : 0;
            return key;
        }
#else
        unsigned char key = 0;
        const ssize_t count = ::read(STDIN_FILENO, &key, 1);
        return count == 1 ? static_cast<int>(key) : -1;
#endif
    }

private:
#ifdef _WIN32
    DWORD oldMode_ = 0;
    bool restoreMode_ = false;
    int repeatedKey_ = -1;
    WORD repeatsRemaining_ = 0;
    bool shiftHeld_ = false;
    bool sawShiftEvent_ = false;
    bool capsToggled_ = false;
    bool capsKeyHeld_ = false;
    bool capsInitialised_ = false;
    // Set the environment variable BORNO_DEBUG_KEYS=1 to print what the
    // console reports for each letter (goes to stderr).
    bool debugKeys_ = std::getenv("BORNO_DEBUG_KEYS") != nullptr;
#else
    termios oldTermios_{};
    bool restoreTermios_ = false;
#endif
};

// ============================================================
// 7. SELF-TESTS
// ============================================================

bool runSelfTests(
    [[maybe_unused]] const Transliterator& transliterator,
    const SuggestionEngine& suggestions,
    ThreadPool& workers
) {
    struct TestCase {
        std::string_view input;
        std::string_view expected;
    };

    // No manual array size: adding a test cannot break the count.
    constexpr TestCase tests[] = {
        {"koi", "কই"},
        {"A", "আ"}, {"E", "এ"}, {"e", "এ"},
        {"kE", "কে"}, {"ke", "কে"}, {"kA", "কা"},
        {"RRI", "ঋ"}, {"rri", "ঋ"},
        {"kOU", "কৌ"}, {"kOI", "কৈ"}, {"kO", "কো"},
        {"kI", "কী"}, {"kU", "কূ"},
        {"kok", "কক"},
        {"nei", "নেই"},
        {"bw", "ব্ব"},
        {"kk", "ক্ক"},
        {"abba", "আব্বা"},
        {"an``n", "আন্‌ন"},
        {"oi", "ঐ"},
        {"Oi", "ঐ"},
        {"ou", "ঔ"},
        {"bangla", "বাংলা"},
        {"bongo", "বঙ্গ"},
        {"vanga", "ভাঙ্গা"},
        {"nga", "ঙ্গা"},
        {"ng", "ং"},
        {"di", "দি"},
        {"dI", "দী"},
        {"din", "দিন"},
        {"dIn", "দীন"},
        {"du\"din", "দু\"দিন"},
        // Quotes stay literal; consonant state is retained on both sides.
        {"d'd", "দ'্দ"},
        {"b\"b", "ব\"্ব"},
        {"ka", "কা"},
        {"kO", "কো"},
        {"OU", "ঔ"},
        {"kOU", "কৌ"},
        {"kOI", "কৈ"},
        {"Ng", "ঙ"},
        {"NG", "ঞ"},
        {"Gy", "জ্ঞ"},
        {"K", "ক"},
        {"G", "গ"},
        {"Kh", "খ"},
        {"KH", "খ"},
        {"Gh", "ঘ"},
        {"GH", "ঘ"},
        {"C", "চ"},
        {"Ch", "ছ"},
        {"CH", "ছ"},
        {"Jh", "ঝ"},
        {"JH", "ঝ"},
        {"P", "প"},
        {"Ph", "ফ"},
        {"PH", "ফ"},
        {"F", "ফ"},
        {"B", "ব"},
        {"Bh", "ভ"},
        {"BH", "ভ"},
        {"M", "ম"},
        {"L", "ল"},
        {"S", "স"},
        {"rri", "ঋ"},
        {"y", "য়"},
        {"ay", "আয়"},
        {"ky", "ক্য"},
        {"kya", "ক্যা"},
        {"kkh", "ক্ষ"},
        {"ksh", "ক্ষ"},
        {"d", "দ"},
        {"v", "ভ"},
        {"da", "দা"},
        {"va", "ভা"},
        {"dh", "ধ"},
        {"Dh", "ঢ"},
        {"bh", "ভ"},
        {"D", "ড"}
    };

    bool allPassed = true;
    std::size_t passedCount = 0;

    std::cout << "\n--- BornoBlaze Self Test ---\n";

    for (const auto& test : tests) {
        const std::string actual = Transliterator::convert(test.input);
        const bool passed = (actual == test.expected);

        std::cout << (passed ? "[PASS] " : "[FAIL] ")
                  << test.input << " -> " << actual;

        if (!passed) {
            std::cout << " (expected " << test.expected << ')';
        }
        std::cout << '\n';

        if (passed) ++passedCount;
        allPassed = allPassed && passed;
    }

    const bool combinedOK =
        Transliterator::convert("koi", ConversionMode::CombinedVowels) == "কৈ";
    const bool oKarKoiOK =
        Transliterator::convert("koi", ConversionMode::LowercaseOKar) == "কোই";
    const bool oKarKokOK =
        Transliterator::convert("kok", ConversionMode::LowercaseOKar) == "কোক";
    const bool dashOK =
        Transliterator::convert("-", ConversionMode::EmDash) == "—";

    const auto koiSuggestions = suggestions.generate("koi", workers);
    const auto kokSuggestions = suggestions.generate("kok", workers);
    const auto apostropheSuggestions = suggestions.generate("k'k", workers);

    const auto hasSuggestion = [](const auto& list, std::string_view text) {
        return std::any_of(list.begin(), list.end(), [&](const Suggestion& item) {
            return item.text == text;
        });
    };

    const bool koiHasCombinedOi = hasSuggestion(koiSuggestions, "কৈ");
    const bool koiHasOKarOi = hasSuggestion(koiSuggestions, "কোই");
    const bool kokHasOKarKok = hasSuggestion(kokSuggestions, "কোক");
    const bool apostropheHasNoSpuriousSuggestion = apostropheSuggestions.empty();
    const std::array<std::pair<std::string_view, bool>, 8> extraChecks{{
        {"koi -> কৈ", combinedOK},
        {"koi -> কোই", oKarKoiOK},
        {"kok -> কোক", oKarKokOK},
        {"hyphen -> em dash", dashOK},
        {"koi suggestions include কৈ", koiHasCombinedOi},
        {"koi suggestions include কোই", koiHasOKarOi},
        {"kok suggestions include কোক", kokHasOKarKok},
        {"apostrophe input has no spurious suggestion", apostropheHasNoSpuriousSuggestion}
    }};

    for (const auto& [label, passed] : extraChecks) {
        std::cout << (passed ? "[PASS] " : "[FAIL] ") << label << '\n';
        if (passed) ++passedCount;
        allPassed = allPassed && passed;
    }

    std::cout << "\nTests passed: " << passedCount
              << " / " << (std::size(tests) + extraChecks.size()) << '\n';
    std::cout << (allPassed ? "All tests passed.\n" : "Some tests failed.\n");

    return allPassed;
}

// ============================================================
// 8. TERMINAL UI
// ============================================================

class TerminalUI {
public:
    TerminalUI(
        const Transliterator& transliterator,
        const SuggestionEngine& suggestions,
        ThreadPool& workers
    ) : transliterator_(transliterator),
        suggestions_(suggestions),
        workers_(workers) {}

    [[nodiscard]] int run() const {
        ConsoleInput console;
        std::string input;
        input.reserve(128);

        std::cout
            << "\nBornoBlaze | English -> Bangla | C++26\n"
            << "Type input (live preview) | Enter or Space = final output and suggestions\n"
            << "Backspace = delete | ESC = exit | :q + Enter = quit\n"
            << "Examples: koi, kok, nei, bw, kk, abba, bangla\n"
            << "--------------------------------------------------------\n"
            << "> " << std::flush;

        for (;;) {
            const int key = console.readKey();

            if (key == -1 || key == 27 || key == 3) {
                break;
            }
            if (key == -2) {
                continue;
            }

            // A leading space is ignored: Space only completes a word.
            if (key == 32 && input.empty()) {
                continue;
            }

            // Enter or Space completes the word.
            if (key == 13 || key == 10 || key == 32) {
                clearLine();
                std::cout << "\x1b[J"; // Also erase the live preview below.

                if (input == ":q" || input == ":quit") {
                    break;
                }

                if (!input.empty()) {
                    std::cout << "Input  : " << input << '\n'
                              << "Output : " << Transliterator::convert(input) << '\n';

                    const auto alternatives = suggestions_.generate(input, workers_);
                    if (alternatives.empty()) {
                        std::cout << "Suggestions: none\n";
                    } else {
                        std::cout << "Suggestions:\n";
                        for (std::size_t i = 0; i < alternatives.size(); ++i) {
                            std::cout << "  " << (i + 1) << ". "
                                      << alternatives[i].text << " ["
                                      << alternatives[i].reason << "]\n";
                        }
                    }
                }

                input.clear();
                std::cout << "\n> " << std::flush;
                continue;
            }

            // Backspace (the input is ASCII phonetic text).
            if (key == 8 || key == 127) {
                if (!input.empty()) {
                    input.pop_back();
                    renderLive(input);
                }
            } else if (key >= 32 && key <= 126) {
                input.push_back(static_cast<char>(key));
                renderLive(input);
            }
        }

        std::cout << "\x1b[J"; // Erase the live preview before exiting.
        std::cout << "\n\nBornoBlaze closed.\n" << std::flush;
        return 0;
    }

private:
    // Redraws "> input" and, below it, the live Bangla output and
    // suggestions. The cursor always ends at the end of the input line.
    void renderLive(const std::string& input) const {
        std::string frame = "\r\x1b[J> ";
        frame += input;

        std::size_t extraLines = 0;
        if (!input.empty() && input.front() != ':') {
            frame += "\n  Output : ";
            frame += Transliterator::convert(input);
            ++extraLines;

            const auto alternatives = suggestions_.generate(input, workers_);
            for (std::size_t i = 0; i < alternatives.size(); ++i) {
                frame += "\n  " + std::to_string(i + 1) + ". "
                       + alternatives[i].text + " ["
                       + alternatives[i].reason + "]";
                ++extraLines;
            }
        }

        if (extraLines > 0) {
            // Go back up to the input line, just after the typed text.
            frame += "\x1b[" + std::to_string(extraLines) + "A\r\x1b["
                   + std::to_string(input.size() + 2) + "C";
        }
        std::cout << frame << std::flush;
    }

    static void clearLine() {
#ifdef _WIN32
        // Clear the current console row through Win32 as well as VT mode.
        // This avoids stale live-preview fragments on Windows terminals where
        // ANSI erase-line handling is unavailable or inconsistently enabled.
        HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
        CONSOLE_SCREEN_BUFFER_INFO info{};
        if (handle != INVALID_HANDLE_VALUE
            && GetConsoleScreenBufferInfo(handle, &info)) {
            const COORD rowStart{0, info.dwCursorPosition.Y};
            DWORD written = 0;
            FillConsoleOutputCharacterW(
                handle, L' ', static_cast<DWORD>(info.dwSize.X), rowStart, &written
            );
            FillConsoleOutputAttribute(
                handle, info.wAttributes, static_cast<DWORD>(info.dwSize.X),
                rowStart, &written
            );
            SetConsoleCursorPosition(handle, rowStart);
            return;
        }
#endif
        std::cout << '\r' << "\x1b[2K";
    }

    [[maybe_unused]] const Transliterator& transliterator_;
    const SuggestionEngine& suggestions_;
    ThreadPool& workers_;
};

} // namespace
} // namespace bornoblaze

// ============================================================
// 9. MAIN
// ============================================================

int main(int argc, char* argv[]) {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    using namespace bornoblaze;

    Transliterator transliterator;
    SuggestionEngine suggestions(transliterator);

    const unsigned int hardwareThreads = std::thread::hardware_concurrency();
    const std::size_t workerCount = hardwareThreads == 0
        ? 3
        : std::min<unsigned int>(3, hardwareThreads);

    ThreadPool workers(workerCount);

    if (argc > 1 && std::string_view(argv[1]) == "--self-test") {
        return runSelfTests(transliterator, suggestions, workers) ? 0 : 1;
    }

    TerminalUI terminal(transliterator, suggestions, workers);
    return terminal.run();
}