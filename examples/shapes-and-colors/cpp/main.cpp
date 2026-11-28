#include <filesystem>
#include <iostream>
#include <utility>
#include <vector>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");
    const stb::font font = stb::font::open("Vazirmatn-Regular.ttf");

    // A flat background of 512 x 300 pixels.
    stb::image background(512, 300, stb::pixel_format::rgb);
    background.fill(stb::color(245, 243, 238));

    stb::canvas canvas(background);
    canvas.set_font(font, 14).set_color("#333333");

    // One rounded square for each way of writing a color.
    const std::vector<std::pair<const char*, stb::color>> swatches = {
        {"name", stb::color("tomato")},
        {"#rrggbb", stb::color("#2a9d8f")},
        {"#rgb", stb::color("#f90")},
        {"(r, g, b)", stb::color(29, 53, 87)},
        {"(r, g, b, a)", stb::color(230, 57, 70, 128)},
    };
    for (std::size_t i = 0; i < swatches.size(); ++i) {
        const int x = 16 + int(i) * 98;
        canvas.add_rect(x, 16, 88, 88).fill(swatches[i].second).radius(14);
        canvas.add_text(swatches[i].first, x, 112);
    }

    // Fill and stroke, stroke only, and a line.
    canvas.add_ellipse(16, 160, 130, 80).fill("#a8dadc").stroke(4, "#1d3557");
    canvas.add_rect(170, 160, 130, 80).no_fill().stroke(4, "#e63946").radius(20);
    canvas.add_line(330, 170, 490, 240).stroke(6, "#2a9d8f");
    canvas.add_text("fill and stroke", 16, 250);
    canvas.add_text("stroke only", 170, 250);
    canvas.add_text("a line", 330, 250);

    canvas.finish().write("out/shapes.png");
    std::cout << "drawn: " << swatches.size() << " swatches and 3 shapes\n";
}
