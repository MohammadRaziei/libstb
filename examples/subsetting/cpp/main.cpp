#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <vector>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");
    const stb::font font = stb::font::open("Vazirmatn-Regular.ttf");

    // What the license says about putting the font inside a document, such as a PDF.
    const stb::font_embedding embedding = font.embedding();
    std::cout << "may be embedded without limits: " << (embedding.permission() == stb::font_embedding::level::installable ? "yes" : "no") << "\n";
    std::cout << "may be subset: " << (embedding.subsetting_allowed() ? "yes" : "no") << "\n";
    stb::subsetter subsetter(font);
    std::cout << "libstb can subset it: " << (subsetter.supported() ? "yes" : "no") << "\n";

    // Shape the text first: the glyphs it needs are the ones the shaper chose.
    std::set<std::uint32_t> wanted;
    for (const stb::shaped_glyph& g : font.shape("Hello")) wanted.insert(g.glyph);
    subsetter.glyphs(std::vector<std::uint32_t>(wanted.begin(), wanted.end()));
    const stb::font_subset sub = subsetter.run();
    std::cout << "glyphs kept: " << sub.glyph_count() << " of " << font.glyph_count() << "\n";
    std::cout << "bytes: " << sub.data().size() << "\n";

    // The glyphs are numbered again: new_index() says where a glyph of the original went.
    const std::uint32_t h = font.glyph_index(U'H');
    std::cout << "H was glyph " << h << " and is now glyph " << sub.new_index(h) << "\n";

    // The subset is a font file of its own, with the same outlines.
    const stb::font small = stb::font::from_memory(sub.data());
    std::cout << "outline of H has the same commands: " << (font.outline(h).size() == small.outline(sub.new_index(h)).size() ? "yes" : "no") << "\n";

    std::ofstream("out/subset.ttf", std::ios::binary).write(reinterpret_cast<const char*>(sub.data().data()), std::streamsize(sub.data().size()));
}
