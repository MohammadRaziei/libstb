
#include "stb.h"

int main() {
    stb::path("out").mkdirs();

    // The header alone: the size and the channels, with no pixel decoded.
    for (const char* name : {"camera.png", "astronaut.png", "badge.png", "rocket.jpg"}) {
        const stb::image_info info = stb::image_info::read_file(name);
        stb::print(name, ": ", info.width, "x", info.height, ", ", info.channels(), " channel(s)");
    }

    const stb::image img = stb::image::open("astronaut.png");
    stb::print("red of the pixel (0, 0): ", int(img(0, 0, 0)));

    // Ask for another channel count while decoding.
    const stb::image gray = stb::loader("astronaut.png").format(stb::pixel_format::gray).run();
    const stb::image rgba = stb::loader("astronaut.png").format(stb::pixel_format::rgba).run();
    stb::print("gray has ", gray.channels(), ", rgba has ", rgba.channels());

    // Or turn it over while decoding.
    const stb::image flipped = stb::loader("astronaut.png").flip().run();

    gray.write("out/gray.png");
    flipped.write("out/flipped.png");
}
