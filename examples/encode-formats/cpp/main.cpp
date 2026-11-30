#include <cstdint>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <vector>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");
    const stb::image img = stb::image::open("chelsea.png");

    // to_* returns the bytes of a file; each format has its own setting.
    std::cout << "png, compression 1: " << img.to_png(1).size() << " bytes\n";
    std::cout << "png, compression 9: " << img.to_png(9).size() << " bytes\n";
    for (int quality : {20, 60, 90}) std::cout << "jpg, quality " << quality << ": " << img.to_jpg(quality).size() << " bytes\n";
    std::cout << "bmp: " << img.to_bmp().size() << " bytes\n";
    std::cout << "tga, rle: " << img.to_tga(true).size() << " bytes\n";

    // write_* encodes and writes the file; write() picks the format from the extension.
    img.write_png("out/best.png", 9);
    img.write_jpg("out/q40.jpg", 40);
    img.write_bmp("out/picture.bmp");
    img.write_tga("out/picture.tga", true);
    img.write("out/default.jpeg");

    // An extension libstb does not write is an error, never a guess.
    try {
        img.write("out/picture.webp");
    } catch (const std::invalid_argument&) {
        std::cout << "webp: rejected\n";
    }

    // PNG is lossless: the pixels come back exactly. JPEG is not, and quality decides how far off they are.
    const std::vector<std::uint8_t> png = img.to_png();
    const stb::image back = stb::image::decode(png.data(), png.size());
    std::cout << "png round trip exact: " << (img.equal(back) ? "yes" : "no") << "\n";
    for (int quality : {20, 90}) {
        const std::vector<std::uint8_t> jpg = img.to_jpg(quality);
        const stb::image jpeg = stb::image::decode(jpg.data(), jpg.size());
        const int worst = int(img.diff_inf(jpeg));
        std::cout << "jpg quality " << quality << ": the worst channel value is off by " << worst << "\n";
    }
}
