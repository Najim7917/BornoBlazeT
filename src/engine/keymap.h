// BornoBlaze modular rule file.
// Included by bornoblaze_fixed__8_.cpp inside bornoblaze's internal namespace.
// Keep this file as a rule module; do not compile it as a separate translation unit.
#pragma once

// ============================================================
// 2. COMMON DATA TYPES
// ============================================================

struct Token {
    std::string_view key;
    std::string_view value;
};

enum class ConversionMode {
    Primary,
    CombinedVowels,
    LowercaseOKar,
    EmDash
};

// ============================================================
// 3. MAPPING TABLE (LONGEST-FIRST BUCKETED INDEX)
//    Add or edit keyboard mappings here. No array count needed.
// ============================================================

class MappingTable {
public:
    inline static constexpr Token consonants[] = {
        // Longest-match spellings for ক্ষ and জ্ঞ.
        {"kkh", "ক্ষ"}, {"ksh", "ক্ষ"}, {"Gy", "জ্ঞ"},

        // These consonants have no separate Shift spelling. Accept every
        // case combination so Shift changes nothing in their output.
        {"kh", "খ"}, {"Kh", "খ"}, {"kH", "খ"}, {"KH", "খ"},
        {"gh", "ঘ"}, {"Gh", "ঘ"}, {"gH", "ঘ"}, {"GH", "ঘ"},
        {"ch", "ছ"}, {"Ch", "ছ"}, {"cH", "ছ"}, {"CH", "ছ"},
        {"jh", "ঝ"}, {"Jh", "ঝ"}, {"jH", "ঝ"}, {"JH", "ঝ"},
        {"ph", "ফ"}, {"Ph", "ফ"}, {"pH", "ফ"}, {"PH", "ফ"},
        {"bh", "ভ"}, {"Bh", "ভ"}, {"bH", "ভ"}, {"BH", "ভ"},

        // x/X are aliases for the "ks" consonant sequence.
       {"x", "ক্স"}, {"ক্স", "ks"},
       // Explicit alternative spellings remain case-sensitive.
        {"Ng", "ঙ"}, {"NG", "ঞ"},
        {"Th", "ঠ"}, {"th", "থ"},
        {"Dh", "ঢ"}, {"dh", "ধ"},
        {"sh", "শ"}, {"Sh", "ষ"},

        {"K", "ক"}, {"k", "ক"}, {"G", "গ"}, {"g", "গ"},
        {"C", "চ"}, {"c", "চ"}, {"j", "জ"},
        {"T", "ট"}, {"t", "ত"},
        {"D", "ড"}, {"d", "দ"},
        {"N", "ণ"}, {"n", "ন"},
        {"P", "প"}, {"p", "প"}, {"F", "ফ"}, {"f", "ফ"},
        {"B", "ব"}, {"b", "ব"}, {"V", "ভ"}, {"v", "ভ"},
        {"M", "ম"}, {"m", "ম"}, {"Z", "য"}, {"z", "য"},
        {"J", "য"}, {"r", "র"},
        {"L", "ল"}, {"l", "ল"}, {"S", "স"}, {"s", "স"},
        {"H", "হ"}, {"h", "হ"}, {"R", "ড়"},
        {"\\", "ৎ"}
    };

    // English digits -> Bangla digits (0..9).
    inline static constexpr std::string_view banglaDigits[10] = {
        "০", "১", "২", "৩", "৪", "৫", "৬", "৭", "৮", "৯"
    };

    // Full stop -> Bangla dari (purno biram).
    inline static constexpr std::string_view dari = "।";

    inline static constexpr Token vowels[] = {
        {"a", "আ"}, {"A", "আ"}, {"i", "ই"}, {"I", "ঈ"},
        {"u", "উ"}, {"U", "ঊ"}, {"e", "এ"}, {"E", "এ"},
        {"w", "ও"}
    };

    [[nodiscard]] static constexpr bool startsWith(
        std::string_view text,
        std::string_view prefix
    ) noexcept {
        return text.size() >= prefix.size()
            && text.substr(0, prefix.size()) == prefix;
    }

    [[nodiscard]] static constexpr bool startsWithVowel(
        std::string_view text
    ) noexcept {
        if (text.empty()) return false;

        // Include the vowel spellings handled by Transliterator below.
        return startsWith(text, "rri") || startsWith(text, "RRI")
            || startsWith(text, "OI") || startsWith(text, "OU")
            || startsWith(text, "Oi") || startsWith(text, "oi")
            || startsWith(text, "ou")
            || text.front() == 'a' || text.front() == 'A'
            || text.front() == 'E' || text.front() == 'i'
            || text.front() == 'I' || text.front() == 'u'
            || text.front() == 'U' || text.front() == 'e'
            || text.front() == 'o' || text.front() == 'O';
    }

    [[nodiscard]] static const Token* matchConsonant(
        std::string_view remaining
    ) noexcept {
        if (remaining.empty()) return nullptr;
        const auto ch = static_cast<unsigned char>(remaining.front());
        if (ch >= 128) return nullptr;

        const auto& index = bucketIndex();
        const std::size_t start = index.offsets[ch];
        const std::size_t end = start + index.counts[ch];

        // Sorted longest-key-first inside each bucket: first match wins.
        for (std::size_t idx = start; idx < end; ++idx) {
            const Token& token = index.sorted[idx];
            if (startsWith(remaining, token.key)) {
                return &token;
            }
        }
        return nullptr;
    }

    [[nodiscard]] static const Token* matchVowel(
        std::string_view remaining
    ) noexcept {
        if (remaining.empty()) return nullptr;
        for (const auto& token : vowels) {
            if (!token.key.empty() && token.key.front() == remaining.front()
                && startsWith(remaining, token.key)) {
                return &token;
            }
        }
        return nullptr;
    }

    [[nodiscard]] static constexpr std::string_view vowelKar(
        std::string_view key
    ) noexcept {
        if (key == "a" || key == "A") return "া";
        if (key == "i") return "ি";
        if (key == "I") return "ী";
        if (key == "u") return "ু";
        if (key == "U") return "ূ";
        if (key == "e" || key == "E") return "ে";
        if (key == "rri") return "ৃ";
        if (key == "OI" || key == "Oi") return "ৈ";
        if (key == "OU") return "ৌ";
        return {};
    }

private:
    static constexpr std::size_t kConsonantCount = std::size(consonants);

    struct BucketData {
        std::array<Token, kConsonantCount> sorted{};
        std::array<std::size_t, 128> offsets{};
        std::array<std::size_t, 128> counts{};
    };

    static constexpr BucketData buildBuckets() noexcept {
        BucketData data{};
        std::array<std::size_t, 128> freq{};

        for (const auto& tok : consonants) {
            const auto first = static_cast<unsigned char>(tok.key.front());
            if (first < 128) {
                ++freq[first];
            }
        }

        std::size_t running = 0;
        for (std::size_t c = 0; c < 128; ++c) {
            data.offsets[c] = running;
            data.counts[c] = freq[c];
            running += freq[c];
        }

        std::array<std::size_t, 128> writePos = data.offsets;
        for (const auto& tok : consonants) {
            const auto first = static_cast<unsigned char>(tok.key.front());
            if (first < 128) {
                data.sorted[writePos[first]++] = tok;
            }
        }

        // Sort each bucket descending by key length (stable insertion sort)
        // so the first matching token is guaranteed to be the longest match.
        for (std::size_t c = 0; c < 128; ++c) {
            const std::size_t start = data.offsets[c];
            const std::size_t end = start + data.counts[c];
            for (std::size_t i = start + 1; i < end; ++i) {
                const Token current = data.sorted[i];
                std::size_t j = i;
                while (j > start && data.sorted[j - 1].key.size() < current.key.size()) {
                    data.sorted[j] = data.sorted[j - 1];
                    --j;
                }
                data.sorted[j] = current;
            }
        }

        return data;
    }

    [[nodiscard]] static const BucketData& bucketIndex() noexcept {
        static constexpr BucketData kBuckets = buildBuckets();
        return kBuckets;
    }
};
