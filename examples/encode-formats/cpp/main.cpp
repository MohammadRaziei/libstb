#include <cstdint>
#include <stdexcept>
#include <vector>

#include "stb.h"

int main() {
    stb::path("out").mkdirs();
    const stb::image img = stb::image::open("chelsea.png");

    // to_* returns the bytes of a file; each format has its own setting.
    stb::print("png, compression 1: ", img.to_png(1).size(), " bytes");
    stb::print("png, compression 9: ", img.to_png(9).size(), " bytes");
    for (int quality : {20, 60, 90}) stb::print("jpg, quality ", quality, ": ", img.to_jpg(quality).size(), " bytes");
    stb::print("bmp: ", img.to_bmp().size(), " bytes");
    stb::print("tga, rle: ", img.to_tga(true).size(), " bytes");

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
        stb::print("webp: rejected");
    }

    // PNG is lossless: the pixels come back exactly. JPEG is not, and quality decides how far off they are.
    const std::vector<std::uint8_t> png = img.to_png();
    const stb::image back = stb::image::decode(png.data(), png.size());
    stb::print("png round trip exact: ", (img.equal(back) ? "yes" : "no"));
    for (int quality : {20, 90}) {
        const std::vector<std::uint8_t> jpg = img.to_jpg(quality);
        const stb::image jpeg = stb::image::decode(jpg.data(), jpg.size());
        const int worst = int(img.diff_inf(jpeg));
        stb::print("jpg quality ", quality, ": the worst channel value is off by ", worst);
    }
}
