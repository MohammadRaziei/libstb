#include <filesystem>
#include <iostream>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");

    const stb::image img = stb::image::open("astronaut.png");
    std::cout << img.width() << " " << img.height() << " " << img.channels() << "\n";

    // The thumbnail fits inside the box and keeps the proportions.
    const stb::image thumb = img.thumbnail(128, 128);
    std::cout << thumb.width() << " " << thumb.height() << "\n";

    thumb.write_jpg("out/thumbnail.jpg", 85);
}
