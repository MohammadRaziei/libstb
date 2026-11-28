#include <filesystem>
#include <iostream>
#include <vector>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");

    // A phone held sideways stores the picture turned and writes a tag that says how to turn it back.
    const stb::image_info info = stb::image_info::read_file("sideways.jpg");
    std::cout << "orientation tag: " << info.orientation << "\n";
    std::cout << "stored size: " << info.width << " x " << info.height << "\n";

    const stb::image stored = stb::image::open("sideways.jpg");  // the pixels as they are stored
    const stb::image upright = stb::loader("sideways.jpg").exif_orient().run();  // turned by the tag while decoding
    std::cout << "with exif_orient: " << upright.width() << " x " << upright.height() << "\n";

    // Or in two steps, when you want to look at the tag first.
    const stb::image manual = stored.orient(info.orientation);
    std::cout << "orient(): " << manual.width() << " x " << manual.height() << "\n";

    // All eight values of the tag, applied to the upright picture.
    std::vector<stb::image> tiles;
    for (int tag = 1; tag <= 8; ++tag) tiles.push_back(upright.orient(tag));
    const stb::image sheet = stb::image::hstack(tiles, 6, "white", stb::align::center);

    stored.write("out/stored.png");
    upright.write("out/upright.png");
    sheet.write("out/orientations.png");
}
