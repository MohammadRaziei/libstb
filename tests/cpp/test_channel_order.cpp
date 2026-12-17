// permute / permute_channels / swap_red_blue, and from_pixels / copy_to (ADR-0007): the channel order and memory
// that has a gap between the rows.
#include <algorithm>
#include <cstdint>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

#include "conftest.hpp"

using stb::image;
using stb::pixel_format;

namespace {

std::vector<std::uint8_t> ramp(std::size_t n, unsigned seed = 1) {
    std::vector<std::uint8_t> v(n);
    std::uint32_t x = seed * 2654435761u + 12345u;
    for (auto& b : v) {
        x = x * 1664525u + 1013904223u;
        b = std::uint8_t(x >> 24);
    }
    return v;
}

// what permute must give, written the plain way
std::vector<std::uint8_t> reference(const std::vector<std::uint8_t>& src, int sc, const std::vector<int>& order) {
    const std::size_t n = src.size() / std::size_t(sc), dc = order.size();
    std::vector<std::uint8_t> out(n * dc);
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t k = 0; k < dc; ++k) out[i * dc + k] = src[i * std::size_t(sc) + std::size_t(order[k])];
    return out;
}

pixel_format format_of(int channels) {
    switch (channels) {
        case 1: return pixel_format::gray;
        case 2: return pixel_format::gray_alpha;
        case 3: return pixel_format::rgb;
        default: return pixel_format::rgba;
    }
}

}  // namespace

UTEST(libstb_pixels_tests, test_from_pixels_packed_is_a_copy_that_owns_its_pixels) {
    std::vector<std::uint8_t> src = ramp(3 * 2 * 3);
    image img = image::from_pixels(3, 2, pixel_format::rgb, src.data());
    ASSERT_EQ(3, img.width());
    ASSERT_EQ(2, img.height());
    ASSERT_EQ(3, img.channels());
    for (std::size_t i = 0; i < src.size(); ++i) ASSERT_EQ(src[i], img.data()[i]);
    const std::uint8_t first = src[0];
    src[0] = std::uint8_t(first + 1);
    ASSERT_EQ(first, img.data()[0]);
    image same = image::from_pixels(3, 2, pixel_format::rgb, src.data(), 9);  // stride == a row is the same thing
    ASSERT_EQ(src[0], same.data()[0]);
}

UTEST(libstb_pixels_tests, test_from_pixels_skips_the_gap_and_copy_to_leaves_it_alone) {
    // rows 12 bytes apart: 9 bytes of pixels and 3 of padding that is neither read nor written
    const std::vector<std::uint8_t> p = ramp(18, 2);
    std::vector<std::uint8_t> padded(12 * 2 - 3, 0xEE);
    for (std::size_t y = 0; y < 2; ++y)
        for (std::size_t i = 0; i < 9; ++i) padded[y * 12 + i] = p[y * 9 + i];
    image img = image::from_pixels(3, 2, pixel_format::rgb, padded.data(), 12);
    for (std::size_t i = 0; i < p.size(); ++i) ASSERT_EQ(p[i], img.data()[i]);

    std::vector<std::uint8_t> out(12 * 2 - 3, 0x55);
    img.copy_to(out.data(), 12);
    for (std::size_t i = 0; i < 9; ++i) ASSERT_EQ(p[i], out[i]);
    for (std::size_t i = 9; i < 12; ++i) ASSERT_EQ(0x55, int(out[i]));  // the gap
    for (std::size_t i = 0; i < 9; ++i) ASSERT_EQ(p[9 + i], out[12 + i]);

    std::vector<std::uint8_t> packed(18);
    img.copy_to(packed.data());  // stride 0: packed
    for (std::size_t i = 0; i < p.size(); ++i) ASSERT_EQ(p[i], packed[i]);
}

UTEST(libstb_pixels_tests, test_from_pixels_and_copy_to_bad_arguments_throw) {
    std::vector<std::uint8_t> src = ramp(18);
    ASSERT_THROWS(image::from_pixels(3, 2, pixel_format::rgb, nullptr), std::invalid_argument);
    ASSERT_THROWS(image::from_pixels(0, 2, pixel_format::rgb, src.data()), std::invalid_argument);
    ASSERT_THROWS(image::from_pixels(3, 0, pixel_format::rgb, src.data()), std::invalid_argument);
    ASSERT_THROWS(image::from_pixels(3, 2, pixel_format::rgb, src.data(), 8), std::invalid_argument);  // < width * 3

    image img = image::from_pixels(3, 2, pixel_format::rgb, src.data());
    std::vector<std::uint8_t> out(18);
    ASSERT_THROWS(img.copy_to(nullptr), std::invalid_argument);
    ASSERT_THROWS(img.copy_to(out.data(), 8), std::invalid_argument);
    ASSERT_THROWS(image().copy_to(out.data()), std::invalid_argument);
}

UTEST(libstb_permute_tests, test_swap_red_blue_swaps_red_and_blue_and_keeps_green_and_alpha) {
    const std::vector<std::uint8_t> px3 = {1, 2, 3, 4, 5, 6};
    image bgr = image::from_pixels(2, 1, pixel_format::rgb, px3.data()).swap_red_blue();
    const std::uint8_t want3[] = {3, 2, 1, 6, 5, 4};
    for (int i = 0; i < 6; ++i) ASSERT_EQ(want3[i], bgr.data()[i]);

    const std::vector<std::uint8_t> px4 = {1, 2, 3, 4, 5, 6, 7, 8};
    image rgba = image::from_pixels(2, 1, pixel_format::rgba, px4.data());
    image bgra = rgba.swap_red_blue();
    const std::uint8_t want4[] = {3, 2, 1, 4, 7, 6, 5, 8};
    for (int i = 0; i < 8; ++i) ASSERT_EQ(want4[i], bgra.data()[i]);
    ASSERT_EQ(1, int(rgba.data()[0]));  // the original is untouched

    image back = bgra.swap_red_blue();  // twice is the identity
    for (int i = 0; i < 8; ++i) ASSERT_EQ(px4[std::size_t(i)], back.data()[i]);
}

UTEST(libstb_permute_tests, test_swap_red_blue_of_gray_is_a_plain_copy_and_of_an_empty_image_throws) {
    const std::vector<std::uint8_t> g = {9, 8, 7, 6};
    image gray = image::from_pixels(2, 2, pixel_format::gray, g.data());
    image same = gray.swap_red_blue();
    ASSERT_EQ(1, same.channels());
    for (int i = 0; i < 4; ++i) ASSERT_EQ(g[std::size_t(i)], same.data()[i]);
    ASSERT_TRUE(same.data() != gray.data());  // a copy, not a view

    const std::vector<std::uint8_t> ga = {1, 2, 3, 4};
    ASSERT_EQ(2, image::from_pixels(2, 1, pixel_format::gray_alpha, ga.data()).swap_red_blue().channels());
    ASSERT_THROWS(image().swap_red_blue(), std::invalid_argument);
}

UTEST(libstb_permute_tests, test_permute_names_the_common_cases) {
    const std::vector<std::uint8_t> rgba = {10, 20, 30, 40};
    image img = image::from_pixels(1, 1, pixel_format::rgba, rgba.data());

    image argb = img.permute({3, 0, 1, 2});  // RGBA -> ARGB: alpha first
    const std::uint8_t want_argb[] = {40, 10, 20, 30};
    for (int i = 0; i < 4; ++i) ASSERT_EQ(want_argb[i], argb.data()[i]);

    image bgr = img.permute({2, 1, 0});  // BGR and no alpha: fewer channels
    ASSERT_EQ(3, bgr.channels());
    ASSERT_EQ(30, int(bgr.data()[0]));
    ASSERT_EQ(10, int(bgr.data()[2]));

    const std::vector<std::uint8_t> g = {77};
    image rgb = image::from_pixels(1, 1, pixel_format::gray, g.data()).permute({0, 0, 0});  // gray -> RGB
    ASSERT_EQ(3, rgb.channels());
    for (int i = 0; i < 3; ++i) ASSERT_EQ(77, int(rgb.data()[i]));

    const std::vector<int> order = {1, 0};  // the vector overload
    ASSERT_EQ(20, int(img.permute(order).data()[0]));  // {1, 0}: green first, then red
    ASSERT_EQ(10, int(img.permute(order).data()[1]));
}

UTEST(libstb_permute_tests, test_permute_bad_arguments_throw) {
    const std::vector<std::uint8_t> px = ramp(6);
    image img = image::from_pixels(2, 1, pixel_format::rgb, px.data());
    ASSERT_THROWS(img.permute(std::vector<int>{}), std::invalid_argument);        // no entries
    ASSERT_THROWS(img.permute({0, 1, 2, 0, 1}), std::invalid_argument);           // five entries
    ASSERT_THROWS(img.permute({0, 1, 3}), std::invalid_argument);                 // channel 3 of a 3-channel image
    ASSERT_THROWS(img.permute({0, -1, 2}), std::invalid_argument);
    ASSERT_THROWS(img.permute(nullptr, 3), std::invalid_argument);
    ASSERT_THROWS(image().permute({0}), std::invalid_argument);
}

UTEST(libstb_permute_tests, test_permute_channels_in_place_and_with_strides) {
    // in place, same stride: every pixel is read before it is written
    std::vector<std::uint8_t> a = ramp(4 * 9, 3);
    const std::vector<std::uint8_t> want = reference(a, 4, {1, 2, 3, 0});
    stb::permute_channels(a.data(), 36, a.data(), 36, 9, 1, 4, {1, 2, 3, 0});
    ASSERT_TRUE(a == want);

    // 4 -> 3 channels between two buffers with a gap after each row, which must stay as it was
    const int w = 5, h = 3;
    std::vector<std::uint8_t> src = ramp(std::size_t(w) * 4 * std::size_t(h) + 8, 4);  // rows of 20 + 3 spare = 23
    std::vector<std::uint8_t> dst(std::size_t(h) * 17, 0xAB);                          // rows of 15 + 2 spare = 17
    stb::permute_channels(dst.data(), 17, src.data(), 23, w, h, 4, {2, 1, 0});
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x)
            for (int k = 0; k < 3; ++k)
                ASSERT_EQ(src[std::size_t(y) * 23 + std::size_t(x) * 4 + std::size_t(2 - k)],
                          dst[std::size_t(y) * 17 + std::size_t(x) * 3 + std::size_t(k)]);
        if (y + 1 < h)
            for (int g = 15; g < 17; ++g) ASSERT_EQ(0xAB, int(dst[std::size_t(y) * 17 + std::size_t(g)]));
    }

    // nothing to do for an empty size, and a stride below a row is an error
    stb::permute_channels(nullptr, 0, nullptr, 0, 0, 5, 4, {2, 1, 0});
    ASSERT_THROWS(stb::permute_channels(dst.data(), 14, src.data(), 23, w, h, 4, {2, 1, 0}), std::invalid_argument);
    ASSERT_THROWS(stb::permute_channels(dst.data(), 17, src.data(), 19, w, h, 4, {2, 1, 0}), std::invalid_argument);
    ASSERT_THROWS(stb::permute_channels(nullptr, 17, src.data(), 23, w, h, 4, {2, 1, 0}), std::invalid_argument);
}

UTEST(libstb_permute_tests, test_every_order_matches_the_plain_loop_on_every_backend) {
    // widths that are not a multiple of any vector length, so the tails run too
    for (int width : {1, 2, 3, 4, 5, 7, 16, 37}) {
    const int height = 5;
    std::vector<std::pair<int, std::vector<int>>> cases;
    for (int sc : {3, 4}) {
        std::vector<int> o;
        o.resize(std::size_t(sc));
        std::iota(o.begin(), o.end(), 0);
        do cases.push_back({sc, o});
        while (std::next_permutation(o.begin(), o.end()));
    }
    cases.push_back({3, {0, 0, 2}});
    cases.push_back({3, {1, 1, 1}});
    cases.push_back({4, {2, 1, 0}});
    cases.push_back({4, {0, 1, 2}});
    cases.push_back({4, {3, 1, 0}});
    cases.push_back({4, {1, 1, 3}});
    cases.push_back({4, {3, 0}});
    cases.push_back({4, {0, 0, 0, 3}});
    cases.push_back({2, {1, 0}});
    cases.push_back({1, {0, 0, 0}});
    cases.push_back({3, {2, 1, 0, 0}});
    cases.push_back({3, {1}});

    for (const std::string& be : stb::simd_backends()) {
        stb::simd_scope scope(be);
        for (const auto& c : cases) {
            const int sc = c.first;
            const std::vector<std::uint8_t> src = ramp(std::size_t(width) * std::size_t(height) * std::size_t(sc), unsigned(sc));
            image img = image::from_pixels(width, height, format_of(sc), src.data());
            image got = img.permute(c.second);
            const std::vector<std::uint8_t> want = reference(src, sc, c.second);
            ASSERT_EQ(int(c.second.size()), got.channels());
            ASSERT_TRUE(std::equal(want.begin(), want.end(), got.data()));
        }
    }
    }
}
