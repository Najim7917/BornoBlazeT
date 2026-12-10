#include "ime_core.h"

// Reuse the original engine untouched (its CLI main() is renamed away).
#define main bornoblaze_cli_main
#include "engine/bornoblaze_fixed__8_.cpp"
#undef main

struct ImeCore::Impl {
    bornoblaze::Transliterator transliterator;
    bornoblaze::SuggestionEngine suggestions{transliterator};
    bornoblaze::ThreadPool workers{2};
};

static std::u16string utf8To16(const std::string& s) {
    std::u16string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        char32_t cp = 0xFFFD;
        int n = 1;
        if (c < 0x80) { cp = c; }
        else if ((c >> 5) == 6 && i + 1 < s.size()) { cp = ((c & 0x1F) << 6) | (s[i+1] & 0x3F); n = 2; }
        else if ((c >> 4) == 14 && i + 2 < s.size()) { cp = ((c & 0x0F) << 12) | ((s[i+1] & 0x3F) << 6) | (s[i+2] & 0x3F); n = 3; }
        else if ((c >> 3) == 30 && i + 3 < s.size()) { cp = ((c & 0x07) << 18) | ((s[i+1] & 0x3F) << 12) | ((s[i+2] & 0x3F) << 6) | (s[i+3] & 0x3F); n = 4; }
        i += n;
        if (cp >= 0x10000) {
            cp -= 0x10000;
            out.push_back(static_cast<char16_t>(0xD800 + (cp >> 10)));
            out.push_back(static_cast<char16_t>(0xDC00 + (cp & 0x3FF)));
        } else out.push_back(static_cast<char16_t>(cp));
    }
    return out;
}

ImeCore::ImeCore() : impl_(std::make_unique<Impl>()) {}
ImeCore::~ImeCore() = default;

void ImeCore::refresh() {
    items_.clear();
    sel_ = 1;
    if (raw_.empty()) return;
    items_.push_back(utf8To16(raw_));
    items_.push_back(utf8To16(bornoblaze::Transliterator::convert(raw_)));
    for (const auto& a : impl_->suggestions.generate(raw_, impl_->workers))
        items_.push_back(utf8To16(a.text));
}

void ImeCore::typeChar(char c, bool shift) {
    if (c <= 32 || c >= 127) return;
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) {
        const char lower = (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c;
        c = shift ? static_cast<char>(lower - 32) : lower;
    }
    raw_.push_back(c);
    refresh();
}

bool ImeCore::backspace() {
    if (raw_.empty()) return false;
    raw_.pop_back();
    refresh();
    return true;
}

void ImeCore::next() {
    if (!composing()) return;
    sel_ = (sel_ + 1) % static_cast<int>(items_.size());
}
void ImeCore::prev() {
    if (!composing()) return;
    sel_ = (sel_ + static_cast<int>(items_.size()) - 1) % static_cast<int>(items_.size());
}
void ImeCore::reset() { raw_.clear(); items_.clear(); sel_ = 1; }
