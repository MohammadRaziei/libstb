#include <cmath>
#include <filesystem>
#include <iostream>
#include <string_view>
#include <utility>

#include "stb.h"

// Draws `utf8` as vector outlines; the first pen position is (x, baseline). `angle` is in radians, clockwise.
static void draw_vector_text(stb::image& img, const stb::font& font, std::string_view utf8, float size, float x, float baseline,
                             const stb::color& color, float angle = 0.f) {
    const stb::font_design_metrics d = font.design_metrics();
    const float scale = size / float(d.ascent - d.descent);  // font units to pixels
    const float pitch = float(d.ascent - d.descent + d.line_gap) * scale;  // from one baseline to the next
    float pen = 0.f;
    int line = 0;
    for (const stb::shaped_glyph& g : font.shape(utf8)) {
        if (g.glyph == 0) {  // a line break
            ++line;
            pen = 0.f;
            continue;
        }
        // Each call applies to a point first: scale and flip y, place the glyph on the line, turn the line, put it on the image.
        const stb::matrix m = stb::matrix()
                                  .translate(x, baseline)
                                  .rotate(angle)
                                  .translate((pen + g.x_offset) * scale, float(line) * pitch - g.y_offset * scale)
                                  .scale(scale, -scale);
        const stb::outline glyph(font.outline(g.glyph));
        stb::painter(img, glyph, color).transform(m).fill();
        pen += g.x_advance;
    }
}

int main() {
    std::filesystem::create_directories("out");
    const stb::font font = stb::font::open("Vazirmatn-Regular.ttf");

    // The font's own grid, and what it holds.
    const stb::font_design_metrics d = font.design_metrics();
    std::cout << "units per em: " << d.units_per_em << "\n";
    std::cout << "glyphs: " << font.glyph_count() << " faces: " << stb::font::face_count(std::filesystem::path("Vazirmatn-Regular.ttf")) << "\n";

    // A character is a glyph index (0 is "no glyph"). Metrics and outlines are in font units, with y pointing up.
    const std::uint32_t a = font.glyph_index(U'A'), v = font.glyph_index(U'V');
    std::cout << "A is glyph " << a << " with advance " << std::lround(font.glyph_info(a).advance) << "\n";
    std::cout << "outline of A: " << font.outline(a).size() << " commands\n";
    const std::pair<const char*, stb::kerning_mode> modes[] = {
        {"none", stb::kerning_mode::none}, {"kern_table", stb::kerning_mode::kern_table}, {"automatic", stb::kerning_mode::automatic}};
    for (const auto& [name, mode] : modes) std::cout << "kerning of A and V (" << name << "): " << std::lround(font.glyph_kerning(a, v, mode)) << "\n";

    // Shaping decides which glyphs a text becomes, in visual order, left to right on the page.
    std::cout << "shape AV: " << font.shape("AV").size() << " glyphs\n";
    const std::string_view persian = "سلام دنیا";
    const std::vector<stb::shaped_glyph> shaped = font.shape(persian);
    std::cout << "shape Persian: " << shaped.size() << " glyphs, the first from byte " << shaped[0].cluster << "\n";

    stb::image img = stb::image::open("astronaut.png").crop(0, 0, 512, 300);
    img.fill(stb::color(245, 243, 238));
    draw_vector_text(img, font, "Hello, AV kerning", 44, 20, 60, stb::color("#1e1e1e"));
    draw_vector_text(img, font, persian, 44, 20, 120, stb::color("#1d3557"));
    draw_vector_text(img, font, "one\ntwo lines", 30, 20, 175, stb::color("#e63946"));
    draw_vector_text(img, font, "tilted text", 40, 230, 270, stb::color("#2a9d8f"), -0.35f);
    img.write("out/vector_text.png");
}
