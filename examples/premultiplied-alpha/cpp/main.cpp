#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iostream>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");
    const stb::image badge = stb::image::open("badge.png");  // straight alpha, as every image
    const int w = badge.width(), h = badge.height();
    const std::uint8_t* straight = badge.data();

    // The first pixel of the soft rim: neither opaque nor invisible.
    int index = 0;
    while (index < w * h && !(straight[index * 4 + 3] > 0 && straight[index * 4 + 3] < 255)) ++index;
    const int r = straight[index * 4], g = straight[index * 4 + 1], b = straight[index * 4 + 2], a = straight[index * 4 + 3];
    std::cout << "pixel (" << index % w << ", " << index / w << "), straight: (" << r << ", " << g << ", " << b << ", " << a << ")\n";

    // Premultiplied: each color is multiplied by alpha / 255 (and truncated), so the pixel is already "what it adds".
    const stb::image premultiplied = badge.premultiplied();
    const std::uint8_t* pm = premultiplied.data() + index * 4;
    std::cout << "premultiplied: (" << int(pm[0]) << ", " << int(pm[1]) << ", " << int(pm[2]) << ", " << int(pm[3]) << ")\n";
    std::cout << "equals color * alpha / 255: " << (pm[0] == r * a / 255 && pm[1] == g * a / 255 && pm[2] == b * a / 255 ? "yes" : "no") << "\n";

    // Back again. It is exact where alpha is 255, and not where alpha is small: the colors lost their low bits.
    const stb::image restored = premultiplied.unpremultiplied();
    int worst = 0, at = 0;
    for (int i = 0; i < w * h; ++i) {
        int error = 0;
        for (int c = 0; c < 3; ++c) error = std::max(error, std::abs(int(restored.data()[i * 4 + c]) - int(straight[i * 4 + c])));
        if (error > worst) {
            worst = error;
            at = straight[i * 4 + 3];
        }
    }
    std::cout << "round trip: the worst color error is " << worst << ", at alpha " << at << "\n";

    // Reading premultiplied bytes as if they were straight is a classic mistake: the rim turns dark.
    badge.flatten({255, 255, 255}).write("out/correct.png");
    premultiplied.flatten({255, 255, 255}).write("out/misread.png");

    // premultiplied_image is a separate type, one 32-bit word per pixel: no blend, no encoder, no resize, so it cannot be misread.
    const stb::premultiplied_image p = stb::premultiplied_image::from_image(badge);
    std::cout << "premultiplied image: " << p.width() << " x " << p.height() << ", rows " << p.stride() << " bytes apart\n";
    const stb::image from_p = p.to_image();
    std::cout << "to_image() gives the same pixels as unpremultiplied(): "
              << (std::equal(from_p.data(), from_p.data() + w * h * 4, restored.data()) ? "yes" : "no") << "\n";
}
