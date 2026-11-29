#include <algorithm>
#include <filesystem>
#include <iomanip>
#include <iostream>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");
    const stb::image img = stb::image::open("astronaut.png").thumbnail(256, 256);
    std::cout << std::fixed << std::setprecision(2);

    // guided_filter(img, radius, eps): smooths inside every (2 * radius + 1) square and keeps the edges of the guide.
    // eps is in units of the full range squared: 1e-3 is gentle, and a larger value smooths more.
    const stb::image gentle = stb::guided_filter(img, 6, 0.001f);
    const stb::image strong = stb::guided_filter(img, 6, 0.05f);
    const stb::image blur = stb::gaussian_blur(img, 4.f);
    gentle.write("out/gentle.png");
    strong.write("out/strong.png");
    blur.write("out/blur.png");
    std::cout << "eps 0.001: mean absolute change " << stb::mae(img, gentle) << "\n";
    std::cout << "eps 0.05: mean absolute change " << stb::mae(img, strong) << "\n";
    std::cout << "gaussian blur, sigma 4: mean absolute change " << stb::mae(img, blur) << "\n";

    // The guide can be another picture of the same size, gray or color: here the edges of the gray version steer the smoothing.
    // In C++ the guide comes before the radius.
    const stb::image guided = stb::guided_filter(img, img.convert(stb::pixel_format::gray), 6, 0.01f);
    guided.write("out/gray_guide.png");
    std::cout << "with a gray guide the result has " << guided.channels() << " channels\n";

    // A radius of 0 changes nothing.
    const stb::image same = stb::guided_filter(img, 0, 0.01f);
    const std::size_t n = std::size_t(img.width()) * img.height() * img.channels();
    std::cout << "radius 0 changes the picture: " << (std::equal(same.data(), same.data() + n, img.data()) ? "no" : "yes") << "\n";
}
