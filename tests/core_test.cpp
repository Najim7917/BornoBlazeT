#include "../src/ime_core.h"
#include <cstdio>
#include <string>
static std::string to8(const std::u16string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); ++i) {
        char32_t c = s[i];
        if (c >= 0xD800 && c < 0xDC00 && i + 1 < s.size()) c = 0x10000 + ((c - 0xD800) << 10) + (s[++i] - 0xDC00);
        if (c < 0x80) o += char(c);
        else if (c < 0x800) { o += char(0xC0 | (c >> 6)); o += char(0x80 | (c & 63)); }
        else if (c < 0x10000) { o += char(0xE0 | (c >> 12)); o += char(0x80 | ((c >> 6) & 63)); o += char(0x80 | (c & 63)); }
        else { o += char(0xF0 | (c >> 18)); o += char(0x80 | ((c >> 12) & 63)); o += char(0x80 | ((c >> 6) & 63)); o += char(0x80 | (c & 63)); }
    }
    return o;
}
int main() {
    struct T { const char* in; const char* want; } tests[] = {
        {"ami", "আমি"}, {"keno", "কেন"}, {"bangla", "বাংলা"}, {"tumi.", "তুমি।"}, {"2026", "২০২৬"}, {"kok", "কক"}};
    int fail = 0;
    for (auto& t : tests) {
        ImeCore c;
        for (const char* p = t.in; *p; ++p) c.typeChar(*p, false);
        std::string got = to8(c.current());
        std::printf("%-8s -> %s  (%zu items)  %s\n", t.in, got.c_str(), c.items().size(), got == t.want ? "OK" : "MISMATCH");
        if (got != t.want) ++fail;
    }
    ImeCore c;                       // backspace / Tab / Shift-case checks
    c.typeChar('k', false); c.typeChar('a', true); c.typeChar('b', false);
    std::printf("raw=%s\n", to8(c.items()[0]).c_str());
    c.next(); c.prev(); c.backspace(); c.backspace(); c.backspace();
    std::printf("after 3 backspaces composing=%d\n", c.composing());
    return fail;
}
