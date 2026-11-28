#include <filesystem>
#include <iostream>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");
    const stb::image photo = stb::image::open("astronaut.png");
    const stb::font font = stb::font::open("Vazirmatn-Regular.ttf");

    // The canvas copies the picture once. The shapes and texts are collected and drawn, in order, by finish().
    stb::canvas canvas(photo);

    // Defaults for the texts added from now on.
    canvas.set_font(font, 48).set_color("white");

    // Shapes: smooth edges, filled with the color you give.
    canvas.add_rect(10, 10, 220, 60).fill({0, 0, 0, 140}).radius(12).stroke(2, "white");
    canvas.add_line(10, 78, 230, 78).stroke(3, "#ffcc00");

    canvas.add_text("Title", 20, 20);  // uses the defaults

    // Settings for one text only.
    canvas.add_text("Subtitle", 20, 80).color("#ffcc00").bg_color("#222222").padding(10);

    // With the center alignment x is the middle of every line.
    const int middle = photo.width() / 2;
    canvas.add_text("first line\nsecond, longer line", middle, photo.height() - 140).align(stb::text_align::center);

    // Translucent text on a translucent box: the alpha of a color is honored.
    canvas.add_text("watermark", middle, photo.height() - 50)
        .align(stb::text_align::center)
        .color({255, 255, 255, 120})
        .bg_color({0, 0, 0, 90})
        .padding(6)
        .size(24);

    const stb::image result = canvas.finish();
    std::cout << "result: " << result.width() << " x " << result.height() << "\n";
    result.write("out/canvas.png");
}
