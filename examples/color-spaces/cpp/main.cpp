#include <filesystem>
#include <iomanip>
#include <iostream>
#include <vector>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");
    const stb::image img = stb::image::open("astronaut.png").thumbnail(256, 256);

    // The channels of the result are (H, S, V), each from 0 to 255 in 8 bits.
    const stb::image hsv = stb::convert_color(img, stb::color_space::rgb, stb::color_space::hsv);
    const std::vector<stb::image> planes = hsv.split();
    planes[0].write("out/hue.png");
    planes[1].write("out/saturation.png");
    planes[2].write("out/value.png");

    // Change one plane, put the planes back together and convert to RGB again.
    const stb::image saturation = stb::gamma(planes[1], 0.6f);
    const stb::image boosted = stb::convert_color(stb::image::merge(std::vector<const stb::image*>{&planes[0], &saturation, &planes[2]}),
                                                  stb::color_space::hsv, stb::color_space::rgb);
    boosted.write("out/boosted.png");

    // YCbCr is the color space of JPEG: Y is the brightness.
    stb::convert_color(img, stb::color_space::rgb, stb::color_space::ycbcr).split()[0].write("out/luma.png");

    // A round trip through a space gives back almost the same picture.
    const stb::image back = stb::convert_color(hsv, stb::color_space::hsv, stb::color_space::rgb);
    std::cout << std::fixed << std::setprecision(2);
    std::cout << "round trip through hsv: mean absolute error " << stb::mae(img, back) << "\n";
    std::cout << "saturation boosted: mean absolute change " << stb::mae(img, boosted) << "\n";
}
