#include <cmath>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>

#include "stb.h"
#include "conftest.hpp"

// bm3d(): the picture must get closer to the clean one, the result must not depend on the number of threads, and
// the edges of the contract (channels, alpha, types, sizes, arguments) must hold.

namespace {

using stb::image8u;
using stb::mat32f;

// Gaussian noise of standard deviation `sigma` (in levels) from a small generator, the same on every machine.
struct rng {
    std::uint32_t s;
    double uniform() {
        s = s * 1664525u + 1013904223u;
        return (double(s >> 8) + 0.5) / 16777216.0;
    }
    double normal() { return std::sqrt(-2.0 * std::log(uniform())) * std::cos(6.283185307179586 * uniform()); }
};

// A gradient, two flat rectangles with edges and a repeating pattern: smooth parts, edges and similar blocks.
image8u scene(int w, int h, int c) {
    image8u m(w, h, stb::pixel_format_from_channels(c));
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            int v = 60 + (x * 80) / w;
            if (x > w / 4 && x < w / 2 && y > h / 4 && y < 3 * h / 4) v = 200;
            if (x > 5 * w / 8 && y > h / 2) v = ((x / 4 + y / 4) % 2) ? 40 : 170;
            for (int k = 0; k < c; ++k) m.row(y)[x * c + k] = std::uint8_t(k == 3 ? 255 : std::min(255, v + 10 * k));
        }
    return m;
}

image8u noisy(const image8u& clean, double sigma, std::uint32_t seed) {
    image8u m = clean.copy();
    rng r{seed};
    const int c = m.channels();
    for (int y = 0; y < m.height(); ++y)
        for (int x = 0; x < m.width(); ++x)
            for (int k = 0; k < c; ++k) {
                if (c == 2 && k == 1) continue;
                if (c == 4 && k == 3) continue;
                const double v = double(m.row(y)[x * c + k]) + sigma * r.normal();
                m.row(y)[x * c + k] = std::uint8_t(std::min(255.0, std::max(0.0, std::round(v))));
            }
    return m;
}

bool same(const image8u& a, const image8u& b) {
    return a.width() == b.width() && a.height() == b.height() && a.channels() == b.channels() &&
           std::memcmp(a.data(), b.data(), std::size_t(a.height()) * std::size_t(a.stride())) == 0;
}

}  // namespace

UTEST(libstb_denoise_tests, test_bm3d_brings_a_noisy_picture_much_closer_to_the_clean_one) {
    const image8u clean = scene(96, 96, 1), bad = noisy(clean, 25.0, 1);
    const image8u good = stb::bm3d(bad, 25.0f / 255.0f);
    const double before = stb::psnr(bad, clean), after = stb::psnr(good, clean);
    ASSERT_TRUE(after > before + 5.0);
    ASSERT_TRUE(after > stb::psnr(stb::gaussian_blur(bad, 1.5f), clean));
    ASSERT_EQ(96, good.width());
    ASSERT_EQ(1, good.channels());
}

UTEST(libstb_denoise_tests, test_colour_is_denoised_and_alpha_is_copied) {
    for (const int c : {3, 4}) {
        const image8u clean = scene(64, 64, c), bad = noisy(clean, 20.0, 7);
        const image8u good = stb::bm3d(bad, 20.0f / 255.0f);
        ASSERT_TRUE(stb::psnr(good, clean) > stb::psnr(bad, clean) + 4.0);
        if (c == 4)
            for (int y = 0; y < 64; ++y)
                for (int x = 0; x < 64; ++x) ASSERT_EQ(int(bad.row(y)[x * 4 + 3]), int(good.row(y)[x * 4 + 3]));
    }
    const image8u ga = noisy(scene(40, 40, 2), 15.0, 3);
    const image8u out = stb::bm3d(ga, 15.0f / 255.0f);
    ASSERT_EQ(2, out.channels());
    for (int y = 0; y < 40; ++y)
        for (int x = 0; x < 40; ++x) ASSERT_EQ(int(ga.row(y)[x * 2 + 1]), int(out.row(y)[x * 2 + 1]));
}

UTEST(libstb_denoise_tests, test_the_result_does_not_depend_on_the_number_of_threads) {
    const image8u bad = noisy(scene(120, 100, 3), 25.0, 5);
    image8u one, four, eight;
    {
        stb::thread_scope t(1);
        one = stb::bm3d(bad, 25.0f / 255.0f);
    }
    {
        stb::thread_scope t(4);
        four = stb::bm3d(bad, 25.0f / 255.0f);
    }
    {
        stb::thread_scope t(8);
        eight = stb::bm3d(bad, 25.0f / 255.0f);
    }
    ASSERT_TRUE(same(one, four));
    ASSERT_TRUE(same(one, eight));
}

UTEST(libstb_denoise_tests, test_a_flat_picture_stays_flat_and_tiny_sigma_changes_little) {
    image8u flat(33, 21, stb::pixel_format::gray);
    for (int y = 0; y < 21; ++y)
        for (int x = 0; x < 33; ++x) flat.row(y)[x] = 117;
    ASSERT_TRUE(same(flat, stb::bm3d(flat, 0.1f)));
    const image8u clean = scene(48, 48, 1);
    ASSERT_TRUE(stb::psnr(stb::bm3d(clean, 1e-4f), clean) > 60.0);
}

UTEST(libstb_denoise_tests, test_every_pixel_type_and_the_size_and_argument_limits) {
    const image8u clean = scene(40, 40, 1), bad = noisy(clean, 20.0, 9);
    const mat32f f = stb::cast<float>(bad);
    const stb::mat<std::uint16_t> u16 = stb::cast<std::uint16_t>(bad);
    const double e8 = stb::mse(stb::cast<float>(stb::bm3d(bad, 20.0f / 255.0f)), stb::cast<float>(clean));
    ASSERT_TRUE(std::fabs(stb::mse(stb::bm3d(f, 20.0f / 255.0f), stb::cast<float>(clean)) - e8) < 2e-4);
    ASSERT_TRUE(std::fabs(stb::mse(stb::cast<float>(stb::bm3d(u16, 20.0f / 255.0f)), stb::cast<float>(clean)) - e8) < 2e-4);
    ASSERT_TRUE(stb::bm3d(image8u(), 0.1f).empty());
    ASSERT_THROWS(stb::bm3d(bad, 0.0f), std::invalid_argument);
    ASSERT_THROWS(stb::bm3d(bad, -1.0f), std::invalid_argument);
    ASSERT_THROWS(stb::bm3d(bad, std::nanf("")), std::invalid_argument);
    ASSERT_THROWS(stb::bm3d(image8u(7, 20, stb::pixel_format::gray), 0.1f), std::invalid_argument);
    ASSERT_THROWS(stb::bm3d(stb::mat32f(20, 20, 5), 0.1f), std::invalid_argument);
    ASSERT_EQ(8, stb::bm3d(image8u(8, 8, stb::pixel_format::gray), 0.1f).width());
}
