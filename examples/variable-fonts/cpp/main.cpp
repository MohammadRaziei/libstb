#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");
    const stb::font font = stb::font::open("Vazirmatn-Variable.ttf");

    // A variable font is one file with design axes. This one has a single axis, the weight.
    for (const stb::font_axis& axis : font.axes()) {
        std::cout << "axis " << axis.tag << ": " << int(axis.min) << " to " << int(axis.max) << ", default " << int(axis.default_value) << "\n";
    }
    std::cout << "weight now: " << font.weight() << "\n";

    // with_weight() is a new font that shares the file's bytes. The font you called it on does not change.
    for (int weight : {100, 400, 900}) {
        std::cout << "width of 'Hello' at weight " << weight << ": " << std::lround(font.with_weight(weight).measure("Hello", 32.f).width) << "\n";
    }
    std::cout << "the original is still at weight " << font.weight() << "\n";

    // Five weights, and one in between with the axis by its name, on a flat background.
    stb::image page = stb::image::open("astronaut.png").crop(0, 0, 512, 330);
    page.fill(stb::color(245, 243, 238));
    int i = 0;
    for (int weight : {100, 300, 400, 700, 900}) {
        const stb::font at = font.with_weight(weight);
        page = at.draw_text(page, "Hello, libstb " + std::to_string(weight), 36, 20, 10 + 52 * i++, stb::color("#1d3557"));
    }
    page = font.with_variation("wght", 550.f).draw_text(page, "Hello, libstb 550", 36, 20, 270, stb::color("#e63946"));
    page.write("out/weights.png");

    // A value outside the range is clamped to it; an axis the font does not have is an error.
    std::cout << "weight 2000 is clamped to " << font.with_weight(2000).weight() << "\n";
    try {
        font.with_variation("wdth", 80.f);
    } catch (const std::invalid_argument&) {
        std::cout << "an axis the font does not have: rejected\n";
    }

    // A font that is not variable comes back unchanged.
    const stb::font regular = stb::font::open("Vazirmatn-Regular.ttf");
    std::cout << "a static font with_weight(700) has weight " << regular.with_weight(700).weight() << " and " << regular.axes().size() << " axes\n";
}
