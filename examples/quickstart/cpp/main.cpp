
#include "stb.h"

int main() {
    stb::path("out").mkdirs();

    const stb::image img = stb::image::open("astronaut.png");
    stb::print(img.width(), " ", img.height(), " ", img.channels());

    // The thumbnail fits inside the box and keeps the proportions.
    const stb::image thumb = img.thumbnail(128, 128);
    stb::print(thumb.width(), " ", thumb.height());

    thumb.write_jpg("out/thumbnail.jpg", 85);
}
