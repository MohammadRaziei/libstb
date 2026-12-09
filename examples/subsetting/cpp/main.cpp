#include <algorithm>
#include <fstream>
#include <set>
#include <vector>

#include "stb.h"

int main() {
    stb::path("out").mkdirs();
    const stb::font font = stb::font::open("Vazirmatn-Regular.ttf");

    // What the license says about putting the font inside a document, such as a PDF.
    const stb::font_embedding embedding = font.embedding();
    stb::print("may be embedded without limits: ", (embedding.permission() == stb::font_embedding::level::installable ? "yes" : "no"));
    stb::print("may be subset: ", (embedding.subsetting_allowed() ? "yes" : "no"));
    stb::subsetter subsetter(font);
    stb::print("libstb can subset it: ", (subsetter.supported() ? "yes" : "no"));

    // Shape the text first: the glyphs it needs are the ones the shaper chose.
    std::set<std::uint32_t> wanted;
    for (const stb::shaped_glyph& g : font.shape("Hello")) wanted.insert(g.glyph);
    subsetter.glyphs(std::vector<std::uint32_t>(wanted.begin(), wanted.end()));
    const stb::font_subset sub = subsetter.run();
    stb::print("glyphs kept: ", sub.glyph_count(), " of ", font.glyph_count());
    stb::print("bytes: ", sub.data().size());

    // The glyphs are numbered again: new_index() says where a glyph of the original went.
    const std::uint32_t h = font.glyph_index(U'H');
    stb::print("H was glyph ", h, " and is now glyph ", sub.new_index(h));

    // The subset is a font file of its own, with the same outlines.
    const stb::font small = stb::font::from_memory(sub.data());
    stb::print("outline of H has the same commands: ", (font.outline(h).size() == small.outline(sub.new_index(h)).size() ? "yes" : "no"));

    std::ofstream("out/subset.ttf", std::ios::binary).write(reinterpret_cast<const char*>(sub.data().data()), std::streamsize(sub.data().size()));
}
