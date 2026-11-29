#include <filesystem>
#include <iostream>
#include <vector>

#include "stb.h"

int main() {
    // Every face of every font file under the folders you give (subfolders too), sorted by path.
    // Without the argument it looks in the system font folders: stb::font::system_font_dirs().
    const std::vector<stb::system_font_info> faces = stb::font::system_fonts(std::vector<std::filesystem::path>{"."});
    for (const stb::system_font_info& face : faces) {
        std::cout << face.path.filename().string() << ": " << face.family_name << ", " << (face.bold ? "bold" : "regular") << ", weight " << face.weight
                  << " (can be " << face.weight_min << " to " << face.weight_max << ")\n";
    }

    // Choose by what the faces say about themselves, and open the one you want: a path and the number of the face in its file.
    for (const stb::system_font_info& face : faces) {
        if (face.family_name == "Vazirmatn" && face.weight == 700) {
            const stb::font font = stb::font::open(face.path, face.index);
            std::cout << "opened: " << font.family_name() << " weight " << font.weight() << " bold: " << (font.is_bold() ? "yes" : "no") << "\n";
            break;
        }
    }

    // One file, read for its name and style only: no glyph, outline or metric is parsed.
    const stb::font_face_info info = stb::font::scan(std::filesystem::path("Vazirmatn-Variable.ttf")).front();
    std::cout << "scanned: " << info.family_name << " from weight " << info.weight_min << " to " << info.weight_max << "\n";
}
