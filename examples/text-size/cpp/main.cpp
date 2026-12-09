#include <cmath>
#include <utility>

#include "stb.h"

int main() {
    const char* text = "Hello, libstb";

    // Without any font file: fixed tables for three generic families, the same numbers on every machine.
    const std::pair<const char*, stb::font_family> families[] = {
        {"sans", stb::font_family::sans}, {"serif", stb::font_family::serif}, {"mono", stb::font_family::mono}};
    for (const auto& [name, family] : families) {
        const stb::text_size size = stb::estimate_text(text, 16.f, family);
        stb::print(name, ": ", std::lround(size.width), " x ", std::lround(size.height));
    }

    // With a real font the number is exact.
    const stb::font font = stb::font::open("Vazirmatn-Regular.ttf");
    const stb::text_size real = font.measure(text, 16.f);
    stb::print("Vazirmatn: ", std::lround(real.width), " x ", std::lround(real.height));

    // Lines work the same way in both.
    stb::print("lines: ", stb::estimate_text("one\ntwo\nthree", 16.f).lines);
    stb::print("estimated ascent at 16 px: ", std::lround(stb::estimate_metrics(16.f).ascent));
}
