#pragma once
// BornoBlazeT - IME core (no Windows, no Qt).  Author: Najim Hossain
// Wraps the original BornoBlaze typing engine (src/engine, unchanged).
#include <memory>
#include <string>
#include <vector>

class ImeCore {
public:
    ImeCore();
    ~ImeCore();

    // Append one printable ASCII char. Caps Lock is ignored: only `shift` decides case.
    void typeChar(char c, bool shift);
    // Remove last raw char. Returns false if nothing was being composed.
    bool backspace();
    void next();
    void prev();
    void reset();

    bool composing() const { return !raw_.empty(); }
    // items()[0] = raw english, items()[1] = primary bangla, rest = alternatives
    const std::vector<std::u16string>& items() const { return items_; }
    int sel() const { return sel_; }
    const std::u16string& current() const { return items_[static_cast<size_t>(sel_)]; }

private:
    void refresh();
    struct Impl;
    std::unique_ptr<Impl> impl_;
    std::string raw_;
    std::vector<std::u16string> items_;
    int sel_ = 1;
};
