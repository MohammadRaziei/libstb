#include <iomanip>
#include <iostream>
#include <utility>
#include <vector>

#include "stb.h"

int main() {
    const stb::image original = stb::image::open("chelsea.png");

    // Three ways to damage a picture.
    std::vector<std::pair<const char*, stb::image>> copies;
    const std::vector<std::uint8_t> q90 = original.to_jpg(90), q20 = original.to_jpg(20);
    copies.emplace_back("jpeg quality 90", stb::image::decode(q90.data(), q90.size()));
    copies.emplace_back("jpeg quality 20", stb::image::decode(q20.data(), q20.size()));
    copies.emplace_back("gaussian blur 2", stb::gaussian_blur(original, 2.f));

    std::cout << "copy: MAE, MSE, PSNR, SSIM\n";
    for (const auto& [name, copy] : copies) {
        const double mae = stb::mae(original, copy);  // the mean absolute difference, in levels
        const double mse = stb::mse(original, copy);  // the mean squared difference
        const double psnr = stb::psnr(original, copy);  // the peak signal to noise ratio, in dB: higher is closer
        const double ssim = stb::ssim(original, copy);  // structural similarity, 1 for identical pictures
        std::cout << name << ": " << std::fixed << std::setprecision(2) << mae << ", " << std::setprecision(1) << mse << ", " << psnr << " dB, "
                  << std::setprecision(3) << ssim << "\n";
    }
}
