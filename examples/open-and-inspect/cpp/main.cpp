#include <filesystem>
#include <iostream>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");

    // The header alone: the size and the channels, with no pixel decoded.
    for (const char* name : {"camera.png", "astronaut.png", "badge.png", "rocket.jpg"}) {
        const stb::image_info info = stb::image_info::read_file(name);
        std::cout << name << ": " << info.width << "x" << info.height << ", " << info.channels() << " channel(s)\n";
    }

    const stb::image img = stb::image::open("astronaut.png");
    std::cout << "red of the pixel (0, 0): " << int(img(0, 0, 0)) << "\n";

    // Ask for another channel count while decoding.
    const stb::image gray = stb::loader("astronaut.png").format(stb::pixel_format::gray).run();
    const stb::image rgba = stb::loader("astronaut.png").format(stb::pixel_format::rgba).run();
    std::cout << "gray has " << gray.channels() << ", rgba has " << rgba.channels() << "\n";

    // Or turn it over while decoding.
    const stb::image flipped = stb::loader("astronaut.png").flip().run();

    gray.write("out/gray.png");
    flipped.write("out/flipped.png");
}
