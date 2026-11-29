#include <filesystem>
#include <iomanip>
#include <iostream>
#include <stdexcept>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");
    const stb::image img = stb::image::open("astronaut.png").thumbnail(256, 256);
    std::cout << std::fixed << std::setprecision(2);

    // A kernel is a list of rows with an odd number of values each, laid over every pixel as it is.
    const stb::mat32f sharpen_kernel{{0, -1, 0}, {-1, 5, -1}, {0, -1, 0}};
    const stb::mat32f edge_kernel{{-1, -1, -1}, {-1, 8, -1}, {-1, -1, -1}};
    const float v = 1.f / 25.f;
    const stb::mat32f box_kernel{{v, v, v, v, v}, {v, v, v, v, v}, {v, v, v, v, v}, {v, v, v, v, v}, {v, v, v, v, v}};
    const stb::image sharpen = stb::convolve(img, sharpen_kernel);
    const stb::image edges = stb::convolve(img.convert(stb::pixel_format::gray), edge_kernel);
    const stb::image box = stb::convolve(img, box_kernel);
    sharpen.write("out/sharpen.png");
    edges.write("out/edges.png");
    box.write("out/box.png");
    std::cout << "sharpen: mean absolute change " << stb::mae(img, sharpen) << "\n";
    std::cout << "box 5 x 5: mean absolute change " << stb::mae(img, box) << "\n";

    // A kernel that is a product of a row and a column can be given as the two, which costs 5 + 5 multiplications per value, not 25.
    const stb::mat32f taps{{1.f / 16, 4.f / 16, 6.f / 16, 4.f / 16, 1.f / 16}};  // the binomial row, close to a Gaussian with sigma 1
    const stb::image separable = stb::convolve(img, taps, taps);
    separable.write("out/binomial.png");
    std::cout << "binomial against gaussian_blur(sigma 1): mean absolute difference " << stb::mae(separable, stb::gaussian_blur(img, 1.f)) << "\n";

    // An even-sized kernel has no center: an error, not a guess.
    try {
        stb::convolve(img, stb::mat32f{{1, 1}, {1, 1}});
    } catch (const std::invalid_argument&) {
        std::cout << "a 2 x 2 kernel: rejected\n";
    }
}
