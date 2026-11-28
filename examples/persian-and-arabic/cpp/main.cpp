#include <cmath>
#include <filesystem>
#include <iostream>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");

    const stb::font font = stb::font::open("Vazirmatn-Regular.ttf");

    // A flat background (the picture is painted over with one color).
    stb::image page = stb::image::open("astronaut.png").crop(0, 0, 512, 260);
    page.fill(stb::color(245, 243, 238));

    // Write the text as you would type it. The letters join, the ligatures form and the line runs right to left.
    page = font.draw_text(page, "سلام دنیا", 56, 492, 20, stb::color("#1d3557"), stb::text_align::right);
    page = font.draw_text(page, "مرحبا بالعالم", 40, 492, 100, stb::color("#e63946"), stb::text_align::right);

    // Mixed text keeps each script in its own order.
    page = font.draw_text(page, "libstb یعنی کتابخانه 2026", 32, 492, 170, stb::color("#2a9d8f"), stb::text_align::right);
    page.write("out/persian.png");

    std::cout << "the font has the letter seen: " << (font.has_glyph(U'\u0633') ? "yes" : "no") << "\n";
    std::cout << "width of the first line: " << std::lround(font.measure("سلام دنیا", 56).width) << "\n";
}
