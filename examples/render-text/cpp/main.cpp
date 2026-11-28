#include <cmath>
#include <filesystem>
#include <iostream>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");

    const stb::font font = stb::font::open("Vazirmatn-Regular.ttf");
    const float size = 32.f;  // the pixel height of the text

    // Numbers in pixels for that height.
    const stb::font_metrics metrics = font.metrics(size);
    std::cout << "ascent " << std::lround(metrics.ascent) << " descent " << std::lround(metrics.descent) << "\n";
    std::cout << "advance of A: " << std::lround(font.advance(U'A', size)) << "\n";
    std::cout << "kerning of A and V: " << std::lround(font.kerning(U'A', U'V', size)) << "\n";
    const stb::text_size box = font.measure("Hello\nworld", size);  // '\n' starts a new line
    std::cout << "two lines: " << std::lround(box.width) << " x " << std::lround(box.height) << " px, " << box.lines << " lines\n";

    // draw_text puts a text on a copy of the image; (x, y) is the top-left of the text.
    const stb::image photo = stb::image::open("astronaut.png");
    stb::image labeled = font.draw_text(photo, "Hello\nworld", size, 20, 16, stb::color("white"));

    // With another alignment, x is the middle or the right edge of every line.
    labeled = font.draw_text(labeled, "centered", 24, 256, 110, stb::color("#ffcc00"), stb::text_align::center);
    labeled = font.draw_text(labeled, "right", 24, 492, 150, stb::color("#ffcc00"), stb::text_align::right);

    // Another face is just another font.
    const stb::font bold = stb::font::open("Vazirmatn-Bold.ttf");
    labeled = bold.draw_text(labeled, "Bold", 44, 20, 400, stb::color("white"));
    labeled.write("out/labeled.png");

    // render() gives a whole text as a 1-channel coverage bitmap, for your own colors or masks.
    const stb::text_bitmap text = font.render("Hello", size);
    std::cout << "coverage bitmap: " << text.bitmap.width() << " x " << text.bitmap.height() << "\n";
    text.bitmap.write("out/coverage.png");

    // One glyph, and a packed sheet of glyphs with the table a renderer needs.
    const stb::glyph glyph = font.render_glyph(U'A', size);
    std::cout << "glyph A: " << glyph.bitmap.width() << " x " << glyph.bitmap.height() << "\n";
    const stb::atlas atlas = font.make_atlas(U"ABCabc123", size, 256, 256);
    atlas.bitmap().write("out/atlas.png");
    if (const stb::atlas_glyph* a = atlas.find(U'A')) std::cout << "A in the atlas: " << a->x0 << " " << a->y0 << " " << a->x1 << " " << a->y1 << "\n";
}
