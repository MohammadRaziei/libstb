#include <filesystem>
#include <iostream>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");

    // A cat, so every flip and turn is easy to see.
    const stb::image img = stb::image::open("chelsea.png").thumbnail(240, 160);
    std::cout << "source: " << img.width() << " x " << img.height() << "\n";

    // The rectangle (x, y, width, height) has to lie inside the image.
    const stb::image face = img.crop(80, 20, 100, 100);
    std::cout << "crop: " << face.width() << " x " << face.height() << "\n";

    const stb::image mirrored = img.flip_horizontal();
    const stb::image upside_down = img.flip_vertical();
    const stb::image turned = img.rotate90();  // one quarter turn counter-clockwise
    std::cout << "rotate90: " << turned.width() << " x " << turned.height() << "\n";
    const stb::image transposed = img.transpose();  // swap rows and columns

    // A border of the given widths: left, top, right, bottom.
    const stb::image framed = img.pad(10, 10, 10, 10, {255, 255, 255});
    std::cout << "pad: " << framed.width() << " x " << framed.height() << "\n";

    // A thumbnail fits in the box and never enlarges.
    const stb::image small = img.thumbnail(64, 64);
    std::cout << "thumbnail: " << small.width() << " x " << small.height() << "\n";
    const stb::image same = img.thumbnail(1000, 1000);
    std::cout << "already small enough: " << same.width() << " x " << same.height() << "\n";

    // Nothing above changed the source.
    std::cout << "source: " << img.width() << " x " << img.height() << "\n";

    const stb::image sheet = stb::image::hstack({&img, &mirrored, &upside_down, &turned, &transposed, &framed}, 8, "white", stb::align::center);
    sheet.write("out/geometry.png");
    face.write("out/face.png");
}
