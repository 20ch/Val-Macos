// The chunks of the skins: what is whole opens the same, and what is damaged is refused without touching anything outside.
#include "engine/core/lz4.h"
#include <cstdio>
#include <string>
#include <vector>

static int failures = 0;

static void check(bool ok, const char* what) {
    if (!ok) failures++;
    std::printf("%s %s\n", ok ? "ok    " : "FAILED", what);
}

static bool opens(const std::string& packed, const std::string& whole) {
    std::string out(whole.size() + 8, '#');
    return unpackLz4(packed.data(), packed.size(), out.data(), whole.size()) && out == whole + "########";
}

int main() {
    const std::string tail = std::string("\x50", 1) + "abcde";
    check(opens(tail, "abcde"), "only plain bytes");
    check(opens(std::string("\x35" "abc\x03\x00", 6) + tail, "abcabcabcabcabcde"), "repeats what it is writing");
    check(opens(std::string("\x1f" "z\x01\x00\xff\x01", 6) + tail, std::string(1 + 4 + 15 + 255 + 1, 'z') + "abcde"), "a long repeat");
    check(opens(std::string("\xf0\x05", 2) + std::string(20, 'q'), std::string(20, 'q')), "many plain bytes");

    const std::string good = std::string("\x35" "abc\x03\x00", 6) + tail, whole = "abcabcabcabcabcde";
    bool refused = true, inside = true;
    for (size_t n = 0; n < good.size(); n++) {
        std::string out(whole.size() + 8, '#');
        refused = refused && !unpackLz4(good.data(), n, out.data(), whole.size());
        inside = inside && out.substr(whole.size()) == "########";
    }
    check(refused, "cut short at any byte");
    // any byte changed: it may open as something else, but never writes past the end
    for (size_t n = 0; n < good.size(); n++)
        for (int v = 0; v < 256; v++) {
            std::string bad = good, out(whole.size() + 8, '#');
            bad[n] = char(v);
            unpackLz4(bad.data(), bad.size(), out.data(), whole.size());
            inside = inside && out.substr(whole.size()) == "########";
        }
    check(inside, "nothing is written outside");
    check(!opens(std::string("\x10" "a\x05\x00", 4) + tail, "aaaaaabcde"), "repeats what is before the start");
    check(!opens(tail, "abcdef") && !opens(tail, "abcd"), "another size");
    return failures != 0;
}
