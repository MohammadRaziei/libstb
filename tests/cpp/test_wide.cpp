#include <algorithm>
#include <cstdint>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <type_traits>
#include <vector>

#include "conftest.hpp"
#include "stb/colorspace.hpp"
#include "stb/filter.hpp"
#include "stb/metrics.hpp"
#include "stb/morphology.hpp"
#include "stb/threshold.hpp"
#include "stb/tone.hpp"
#include "stb/warp.hpp"

// A "wide" pixel (an unsigned integer that is not 8 bits: 16 and 32 bits) has no code of its own in the algorithms: it goes through
// float, as cast<float> reads it, and comes back with the rounding and clamping of its type. Here the same picture is run in 8 bits
// and as a wide image and the two answers are compared in 8-bit levels (a wide result is brought back with cast<uint8_t>).

namespace {

using stb::mat32f;
using stb::mat8u;

// a picture with smooth parts, a step and some noise, made by hand (no random generator)
mat8u make_picture(int w, int h, int channels) {
    mat8u m(w, h, channels);
    std::uint32_t state = 12345u;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            for (int c = 0; c < channels; ++c) {
                state = state * 1664525u + 1013904223u;
                int v = (x * 255 / (w - 1)) / 2 + (y * 255 / (h - 1)) / 4 + int((state >> 24) & 31u);
                if (x > w / 2 && y > h / 2) v += 60;
                m.row(y)[x * channels + c] = std::uint8_t(std::min(255, v + c * 10));
            }
    return m;
}

template <class T>
stb::mat<T> widen(const mat8u& src) {
    return stb::cast<T>(src);
}

template <class T>
mat8u narrow(const stb::mat<T>& src) {
    return mat8u(stb::cast<std::uint8_t>(src));
}

// the largest difference of two 8-bit pictures, and whether they are of the same shape
int largest_difference(const mat8u& a, const mat8u& b) {
    if (a.width() != b.width() || a.height() != b.height() || a.channels() != b.channels()) return 1000;
    int worst = 0;
    for (std::size_t i = 0; i < a.size(); ++i) worst = std::max(worst, std::abs(int(a.data()[i]) - int(b.data()[i])));
    return worst;
}

// the 8-bit answer and the answer of the same picture widened to T (and brought back to 8 bits): the largest difference in levels
template <class T, class F8, class FW>
int difference_from_8_bit(const mat8u& src, F8 f8, FW fw) {
    const mat8u expected = f8(src);
    const mat8u got = narrow(fw(widen<T>(src)));
    return largest_difference(expected, got);
}

float largest_gradient_difference(const stb::gradients& a, const stb::gradients& b) {
    float worst = 0.0f;
    if (a.dx.size() != b.dx.size() || a.dy.size() != b.dy.size()) return 1e9f;
    for (std::size_t i = 0; i < a.dx.size(); ++i) worst = std::max(worst, std::fabs(a.dx.data()[i] - b.dx.data()[i]));
    for (std::size_t i = 0; i < a.dy.size(); ++i) worst = std::max(worst, std::fabs(a.dy.data()[i] - b.dy.data()[i]));
    return worst;
}

// all the filters of filter.hpp: each gives the largest difference (in 8-bit levels) between the 8-bit run and the run on T
template <class T>
int worst_filter_difference(const mat8u& src) {
    const stb::mat32f sharpen = {{0, -1, 0}, {-1, 5, -1}, {0, -1, 0}};
    const stb::mat32f row = stb::gaussian_kernel(1.2f);
    const stb::mat32f col = stb::gaussian_kernel(0.8f);
    int worst = 0;
    worst = std::max(worst, difference_from_8_bit<T>(src, [&](const auto& m) { return stb::convolve(m, sharpen); }, [&](const auto& m) { return stb::convolve(m, sharpen); }));
    worst = std::max(worst, difference_from_8_bit<T>(src, [&](const auto& m) { return stb::convolve(m, row, col); }, [&](const auto& m) { return stb::convolve(m, row, col); }));
    worst = std::max(worst, difference_from_8_bit<T>(src, [](const auto& m) { return stb::gaussian_blur(m, 1.5f); }, [](const auto& m) { return stb::gaussian_blur(m, 1.5f); }));
    worst = std::max(worst, difference_from_8_bit<T>(src, [](const auto& m) { return stb::box_blur(m, 2); }, [](const auto& m) { return stb::box_blur(m, 2); }));
    worst = std::max(worst, difference_from_8_bit<T>(src, [](const auto& m) { return stb::median_filter(m, 2); }, [](const auto& m) { return stb::median_filter(m, 2); }));
    worst = std::max(worst, difference_from_8_bit<T>(src, [](const auto& m) { return stb::bilateral_filter(m, 3, 2.0f, 0.1f); }, [](const auto& m) { return stb::bilateral_filter(m, 3, 2.0f, 0.1f); }));
    worst = std::max(worst, difference_from_8_bit<T>(src, [](const auto& m) { return stb::guided_filter(m, 2, 1e-3f); }, [](const auto& m) { return stb::guided_filter(m, 2, 1e-3f); }));
    worst = std::max(worst, difference_from_8_bit<T>(src, [](const auto& m) { return stb::guided_filter(m, m, 2, 1e-3f); }, [](const auto& m) { return stb::guided_filter(m, m, 2, 1e-3f); }));
    return worst;
}

}  // namespace

UTEST(libstb_wide_tests, test_every_unsigned_integer_up_to_32_bits_is_one_family_of_pixels) {
    using stb::traits::is_unsigned_pixel_v;
    static_assert(is_unsigned_pixel_v<std::uint8_t> && is_unsigned_pixel_v<std::uint16_t> && is_unsigned_pixel_v<std::uint32_t>);
    static_assert(!is_unsigned_pixel_v<std::uint64_t> && !is_unsigned_pixel_v<std::int16_t> && !is_unsigned_pixel_v<bool> && !is_unsigned_pixel_v<float>);
    // only uint8_t has compiled code: the others go through float
    static_assert(!stb::traits::is_emulated_pixel_v<std::uint8_t> && stb::traits::is_emulated_pixel_v<std::uint16_t> && stb::traits::is_emulated_pixel_v<std::uint32_t>);
    EXPECT_TRUE(is_unsigned_pixel_v<std::uint16_t>);
    EXPECT_FALSE(is_unsigned_pixel_v<std::uint64_t>);
}

UTEST(libstb_wide_tests, test_the_functions_take_a_wide_image_and_give_back_a_wide_image) {
    static_assert(std::is_same_v<decltype(stb::gamma(std::declval<const stb::mat<std::uint16_t>&>(), 2.0f)), stb::mat<std::uint16_t>>);
    static_assert(std::is_same_v<decltype(stb::equalize(std::declval<stb::mat<std::uint32_t>>())), stb::mat<std::uint32_t>>);
    static_assert(std::is_same_v<decltype(stb::threshold(std::declval<const stb::mat<std::uint16_t>&>(), std::uint16_t(1))), mat8u>);
    static_assert(std::is_same_v<decltype(stb::otsu_threshold(std::declval<const stb::mat<std::uint16_t>&>())), std::uint16_t>);
    static_assert(stb::traits::is_pixel_input_v<stb::mat<std::uint16_t>>);
    static_assert(stb::traits::is_pixel_input_v<stb::mat<std::uint32_t>>);
    static_assert(!stb::traits::is_pixel_input_v<stb::mat<std::int16_t>>);  // a signed integer is not a picture
    static_assert(!stb::traits::is_pixel_input_v<stb::mat<double>>);
    EXPECT_TRUE(stb::traits::is_pixel_input_v<stb::mat<std::uint16_t>>);
    EXPECT_FALSE(stb::traits::is_pixel_input_v<stb::mat<std::int16_t>>);
}

UTEST(libstb_wide_tests, test_a_wide_function_changes_neither_size_nor_channels_and_leaves_its_argument_alone) {
    const stb::mat<std::uint16_t> w = widen<std::uint16_t>(make_picture(13, 9, 3));
    const stb::mat<std::uint16_t> keep = w.copy();
    const stb::mat<std::uint16_t> out = stb::gamma(w, 1.8f);
    EXPECT_EQ(13, out.width());
    EXPECT_EQ(9, out.height());
    EXPECT_EQ(3, out.channels());
    for (std::size_t i = 0; i < w.size(); ++i) ASSERT_EQ(int(keep.data()[i]), int(w.data()[i]));
}

UTEST(libstb_wide_tests, test_order_filters_are_exact_because_the_widening_keeps_the_order) {
    const mat8u src = make_picture(17, 11, 3);
    const mat8u se = stb::structuring_element(stb::morph_shape::rect, 3);
    for (int variant = 0; variant < 2; ++variant) {
        const mat8u want = variant == 0 ? stb::erode(src, se) : stb::dilate(src, se);
        const mat8u got16 = narrow(variant == 0 ? stb::erode(widen<std::uint16_t>(src), se) : stb::dilate(widen<std::uint16_t>(src), se));
        const mat8u got32 = narrow(variant == 0 ? stb::erode(widen<std::uint32_t>(src), se) : stb::dilate(widen<std::uint32_t>(src), se));
        EXPECT_EQ(0, largest_difference(want, got16));
        EXPECT_EQ(0, largest_difference(want, got32));
    }
}

UTEST(libstb_wide_tests, test_tone_functions_agree_with_the_8_bit_ones_to_a_level) {
    const mat8u src = make_picture(19, 13, 3);
    const stb::mat<std::uint16_t> w = widen<std::uint16_t>(src);
    EXPECT_LE(largest_difference(stb::gamma(src, 1.7f), narrow(stb::gamma(w, 1.7f))), 1);
    EXPECT_LE(largest_difference(stb::levels(src, 0.1f, 0.9f, 1.3f, 0.05f, 0.95f), narrow(stb::levels(w, 0.1f, 0.9f, 1.3f, 0.05f, 0.95f))), 1);
    EXPECT_LE(largest_difference(stb::auto_contrast(src, 2.0f), narrow(stb::auto_contrast(w, 2.0f))), 2);
    EXPECT_LE(largest_difference(stb::unsharp_mask(src, 1.2f, 1.0f, 0.0f), narrow(stb::unsharp_mask(w, 1.2f, 1.0f, 0.0f))), 1);
    EXPECT_LE(largest_difference(stb::pixelize(src, 3, 3), narrow(stb::pixelize(w, 3, 3))), 1);
}

UTEST(libstb_wide_tests, test_equalize_and_clahe_spread_the_levels_of_a_wide_image) {
    mat8u low(16, 16, 1);
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x) low.row(y)[x] = std::uint8_t(90 + (x + y) % 12);  // levels 90 to 101 only
    const stb::mat<std::uint16_t> out = stb::equalize(widen<std::uint16_t>(low));
    std::uint16_t lo = 65535, hi = 0;
    for (std::size_t i = 0; i < out.size(); ++i) {
        lo = std::min(lo, out.data()[i]);
        hi = std::max(hi, out.data()[i]);
    }
    EXPECT_GT(int(hi) - int(lo), 40000);  // the 12 levels now cover most of the 16-bit range
    const stb::mat<std::uint16_t> c = stb::clahe(widen<std::uint16_t>(make_picture(32, 32, 1)), 2.0f, 4, 4);
    EXPECT_EQ(32, c.width());
}

UTEST(libstb_wide_tests, test_match_histogram_and_convert_color_of_a_wide_image) {
    const mat8u a = make_picture(15, 11, 3), b = make_picture(12, 14, 3);
    const stb::mat<std::uint16_t> m = stb::match_histogram(widen<std::uint16_t>(a), widen<std::uint16_t>(b));
    EXPECT_EQ(15, m.width());
    EXPECT_EQ(3, m.channels());
    const stb::mat<std::uint16_t> hsv = stb::convert_color(widen<std::uint16_t>(a), stb::color_space::rgb, stb::color_space::hsv);
    const stb::mat<std::uint16_t> back = stb::convert_color(hsv, stb::color_space::hsv, stb::color_space::rgb);
    EXPECT_LE(largest_difference(a, narrow(back)), 1);  // a round trip through hsv, in 16 bits
}

UTEST(libstb_wide_tests, test_threshold_is_exact_and_otsu_adaptive_canny_follow_the_8_bit_ones) {
    mat8u gray(21, 17, 1);
    {
        const mat8u p = make_picture(21, 17, 1);
        gray = p.copy();
    }
    const stb::mat<std::uint16_t> w16 = widen<std::uint16_t>(gray);
    const stb::mat<std::uint32_t> w32 = widen<std::uint32_t>(gray);
    for (int level : {0, 37, 100, 128, 200, 254}) {
        const mat8u want = stb::threshold(gray, std::uint8_t(level));
        EXPECT_EQ(0, largest_difference(want, stb::threshold(w16, std::uint16_t(level * 257))));
        EXPECT_EQ(0, largest_difference(want, stb::threshold(w32, std::uint32_t(level) * 16843009u)));
    }
    const int otsu8 = stb::otsu_threshold(gray);
    const int otsu16 = int(stb::otsu_threshold(w16)) / 257;
    EXPECT_LE(std::abs(otsu8 - otsu16), 2);
    // the offset is in levels of the type: 4 levels of 8 bits are 4 * 257 levels of 16 bits
    EXPECT_EQ(0, largest_difference(stb::adaptive_threshold(gray, 3, 4.0f), stb::adaptive_threshold(w16, 3, 4.0f * 257.0f)));
    EXPECT_EQ(0, largest_difference(stb::canny(gray), stb::canny(w16)));
}

UTEST(libstb_wide_tests, test_a_wide_image_is_warped_like_an_8_bit_one) {
    const mat8u src = make_picture(18, 12, 3);
    const stb::matrix shift = stb::matrix::translation(3.0f, 2.0f);
    const mat8u want = stb::warp_affine(src, shift, 0, 0, stb::interpolation_method::nearest);
    const mat8u got = narrow(stb::warp_affine(widen<std::uint16_t>(src), shift, 0, 0, stb::interpolation_method::nearest));
    EXPECT_EQ(0, largest_difference(want, got));
    const mat8u smooth = stb::warp_affine(src, stb::matrix::rotation(0.2f), 0, 0, stb::interpolation_method::bilinear);
    const mat8u smooth16 = narrow(stb::warp_affine(widen<std::uint16_t>(src), stb::matrix::rotation(0.2f), 0, 0, stb::interpolation_method::bilinear));
    EXPECT_LE(largest_difference(smooth, smooth16), 1);
}

UTEST(libstb_wide_tests, test_the_filters_of_a_wide_image_agree_with_the_8_bit_ones_to_a_level) {
    static_assert(std::is_same_v<decltype(stb::gaussian_blur(std::declval<const stb::mat<std::uint16_t>&>(), 1.0f)), stb::mat<std::uint16_t>>);
    static_assert(std::is_same_v<decltype(stb::median_filter(std::declval<const stb::mat<std::uint32_t>&>(), 1)), stb::mat<std::uint32_t>>);
    static_assert(std::is_same_v<decltype(stb::sobel(std::declval<const stb::mat<std::uint16_t>&>())), stb::gradients>);
    for (const int channels : {1, 3}) {
        const mat8u src = make_picture(33, 27, channels);
        EXPECT_LE(worst_filter_difference<std::uint16_t>(src), 1);
        EXPECT_LE(worst_filter_difference<std::uint32_t>(src), 1);
    }
}

UTEST(libstb_wide_tests, test_sobel_and_scharr_of_a_wide_image_are_the_float_gradients) {
    const mat8u src = make_picture(33, 27, 3);
    EXPECT_LT(largest_gradient_difference(stb::sobel(src), stb::sobel(widen<std::uint16_t>(src))), 1e-3f);
    EXPECT_LT(largest_gradient_difference(stb::sobel(src), stb::sobel(widen<std::uint32_t>(src))), 1e-3f);
    EXPECT_LT(largest_gradient_difference(stb::scharr(src), stb::scharr(widen<std::uint16_t>(src))), 1e-3f);
    EXPECT_LT(largest_gradient_difference(stb::scharr(src), stb::scharr(widen<std::uint32_t>(src))), 1e-3f);
    // a step of one whole range gives the same number as on floats (4 for sobel, 16 for scharr)
    stb::mat<std::uint16_t> step(6, 3, 1);
    for (int y = 0; y < 3; ++y)
        for (int x = 0; x < 6; ++x) step.row(y)[x] = x < 3 ? std::uint16_t(0) : std::numeric_limits<std::uint16_t>::max();
    EXPECT_NEAR(stb::sobel(step).dx.row(1)[3], 4.0f, 1e-4f);
    EXPECT_NEAR(stb::scharr(step).dx.row(1)[3], 16.0f, 1e-4f);
}

UTEST(libstb_wide_tests, test_the_histogram_of_a_wide_image_has_equal_bins_over_the_range_of_the_type) {
    constexpr int w = 8, h = 4;
    stb::mat<std::uint16_t> m(w, h, 1);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) m.row(y)[x] = std::uint16_t(x < 2 ? 0 : x < 4 ? 32767 : x < 6 ? 32768 : 65535);
    const stb::mat32i two = stb::histogram(m, 2);
    EXPECT_EQ(two.width(), 2);
    EXPECT_EQ(two.row(0)[0], 4 * h);  // 0 and 32767 (just below the middle)
    EXPECT_EQ(two.row(0)[1], 4 * h);  // 32768 and 65535 (the last bin holds the maximum)
    const stb::mat32i all = stb::histogram(m, 256);
    EXPECT_EQ(all.width(), 256);
    EXPECT_EQ(stb::histogram(m).width(), 65536);  // the default: a bin for every level
    EXPECT_EQ(all.row(0)[0], 2 * h);
    EXPECT_EQ(all.row(0)[255], 2 * h);
    // a bin for every level of 16 bits
    stb::mat<std::uint16_t> one(3, 2, 1);
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 3; ++x) one.row(y)[x] = 1234;
    const stb::mat32i exact = stb::histogram(one, 65536);
    EXPECT_EQ(exact.row(0)[1234], 6);
    EXPECT_EQ(exact.row(0)[1233], 0);
    // the same number of values as the picture has, per channel
    const stb::mat32i rgb = stb::histogram(widen<std::uint32_t>(make_picture(21, 13, 3)), 256);
    EXPECT_EQ(rgb.channels(), 3);
    for (int c = 0; c < 3; ++c) {
        int total = 0;
        for (int i = 0; i < rgb.width(); ++i) total += rgb.row(0)[i * 3 + c];
        EXPECT_EQ(total, 21 * 13);
    }
}

UTEST(libstb_wide_tests, test_the_metrics_of_wide_images_are_those_of_the_8_bit_ones_in_levels_of_their_type) {
    const mat8u a = make_picture(32, 32, 3);
    const mat8u b = mat8u(stb::gaussian_blur(a, 1.0f));
    const stb::mat<std::uint16_t> a16 = widen<std::uint16_t>(a), b16 = widen<std::uint16_t>(b);
    const stb::mat<std::uint32_t> a32 = widen<std::uint32_t>(a), b32 = widen<std::uint32_t>(b);
    EXPECT_NEAR(stb::mae(a16, b16) / 65535.0 * 255.0, stb::mae(a, b), 1e-3);  // mae and mse are in levels of the type
    EXPECT_NEAR(stb::mae(a32, b32) / 4294967295.0 * 255.0, stb::mae(a, b), 1e-3);
    EXPECT_NEAR(stb::mse(a16, b16) / (65535.0 * 65535.0) * 255.0 * 255.0, stb::mse(a, b), 1e-2);
    EXPECT_NEAR(stb::psnr(a16, b16), stb::psnr(a, b), 1e-2);
    EXPECT_NEAR(stb::psnr(a32, b32), stb::psnr(a, b), 1e-2);
    EXPECT_NEAR(stb::ssim(a16, b16), stb::ssim(a, b), 1e-3);
    EXPECT_NEAR(stb::ssim(a32, b32), stb::ssim(a, b), 1e-3);
    const stb::mat32f map = stb::ssim_map(a16, b16);
    EXPECT_EQ(map.width(), 22);
    EXPECT_EQ(map.height(), 22);
    EXPECT_TRUE(std::isinf(stb::psnr(a16, a16)));
    ASSERT_THROWS(stb::mae(a16, widen<std::uint16_t>(make_picture(31, 32, 3))), std::invalid_argument);
    ASSERT_THROWS(stb::ssim(widen<std::uint16_t>(make_picture(8, 8, 1)), widen<std::uint16_t>(make_picture(8, 8, 1))), std::invalid_argument);
}

UTEST(libstb_wide_tests, test_a_16_bit_image_is_equalized_with_a_table_of_its_own_levels) {
    // three levels of 16 bits, each used as often: the cumulative histogram scaled to the whole range gives exactly 0, 32768 and 65535
    // ((cum - cdf_min) * 65535 + span / 2) / span: the same formula as for 8 bits with the max of the type, not a 256-bin float map
    stb::mat<std::uint16_t> m(6, 1, 1);
    const std::uint16_t levels[6] = {1000, 1000, 2000, 2000, 3000, 3000};
    for (int x = 0; x < 6; ++x) m.row(0)[x] = levels[x];
    const stb::mat<std::uint16_t> e = stb::equalize(m);
    EXPECT_EQ(e.row(0)[0], 0);
    EXPECT_EQ(e.row(0)[2], 32768);
    EXPECT_EQ(e.row(0)[4], 65535);
    // and a flat picture is left as it is
    stb::mat<std::uint16_t> flat(4, 2, 1);
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 4; ++x) flat.row(y)[x] = 777;
    EXPECT_EQ(stb::equalize(flat).row(1)[3], 777);
}

UTEST(libstb_wide_tests, test_the_tables_of_a_16_bit_type_have_65536_entries) {
    const stb::mat<std::uint16_t> id = stb::gamma_lut<std::uint16_t>(1.0f);
    EXPECT_EQ(id.width(), 65536);
    EXPECT_EQ(id.row(0)[0], 0);
    EXPECT_EQ(id.row(0)[40000], 40000);
    EXPECT_EQ(id.row(0)[65535], 65535);
    const stb::mat<std::uint16_t> bright = stb::gamma_lut<std::uint16_t>(2.0f);  // 65535 * sqrt(i / 65535)
    EXPECT_EQ(bright.row(0)[16384], 32768);
    EXPECT_EQ(stb::gamma_lut(2.0f).width(), 256);  // the 8-bit one is what a call without a type gives
    // a table applied to a picture
    stb::mat<std::uint16_t> m(3, 1, 1);
    m.row(0)[0] = 0;
    m.row(0)[1] = 16384;
    m.row(0)[2] = 65535;
    const stb::mat<std::uint16_t> out = stb::apply_lut(m, bright);
    EXPECT_EQ(out.row(0)[1], 32768);
    EXPECT_EQ(out.row(0)[2], 65535);
    ASSERT_THROWS(stb::apply_lut(m, stb::mat<std::uint16_t>(256, 1, 1)), std::invalid_argument);
}

UTEST(libstb_wide_tests, test_clahe_of_a_16_bit_image_is_the_8_bit_one_whatever_the_depth) {
    // 256 bins on every depth: clip_limit means the same, so a widened picture gives the 8-bit answer. They differ by a few levels
    // only: the 8-bit table has an entry for each level, the others interpolate between the bin edges (as floats do)
    for (const int channels : {1, 3}) {
        const mat8u src = make_picture(48, 40, channels);
        const mat8u expected = stb::clahe(src, 3.0f, 4, 4);
        EXPECT_LE(largest_difference(expected, narrow(stb::clahe(widen<std::uint16_t>(src), 3.0f, 4, 4))), 8);
        EXPECT_LE(largest_difference(expected, narrow(stb::clahe(widen<std::uint32_t>(src), 3.0f, 4, 4))), 8);
        EXPECT_GT(largest_difference(src, expected), 20);  // and the picture does change
    }
}

UTEST(libstb_wide_tests, test_the_median_of_a_32_bit_image_is_exact_where_a_float_could_not_tell_the_values_apart) {
    // values 4e9 + 0 .. 24: a float (24 bits of mantissa) cannot hold them apart, the median taken on the integers is exactly the middle one
    stb::mat<std::uint32_t> m(5, 5, 1);
    for (int y = 0; y < 5; ++y)
        for (int x = 0; x < 5; ++x) m.row(y)[x] = 4000000000u + std::uint32_t(x + 5 * y);
    const stb::mat<std::uint32_t> out = stb::median_filter(m, 1);
    EXPECT_EQ(out.row(2)[2], 4000000012u);
    EXPECT_EQ(out.row(1)[3], 4000000008u);
    // 16 bits: a salt-and-pepper pixel is removed and the other levels stay exact
    stb::mat<std::uint16_t> n(5, 5, 1);
    for (int y = 0; y < 5; ++y)
        for (int x = 0; x < 5; ++x) n.row(y)[x] = std::uint16_t(30001);
    n.row(2)[2] = 65535;
    EXPECT_EQ(stb::median_filter(n, 1).row(2)[2], 30001);
}

UTEST(libstb_wide_tests, test_a_32_bit_image_is_filtered_in_double_so_no_value_is_lost) {
    // an identity kernel must give the picture back to the last bit; through float (24 bits) the values 4e9 + i would be merged
    stb::mat<std::uint32_t> m(7, 5, 1);
    for (int y = 0; y < 5; ++y)
        for (int x = 0; x < 7; ++x) m.row(y)[x] = 4000000000u + std::uint32_t(x + 7 * y);
    stb::mat32f identity(3, 3, 1);
    identity.row(1)[1] = 1.0f;
    const stb::mat<std::uint32_t> same = stb::convolve(m, identity);
    for (int y = 0; y < 5; ++y)
        for (int x = 0; x < 7; ++x) EXPECT_EQ(same.row(y)[x], m.row(y)[x]);
    // the separable form and a box blur of a flat picture too
    stb::mat32f one(1, 1, 1);
    one.row(0)[0] = 1.0f;
    const stb::mat<std::uint32_t> sep = stb::convolve(m, one, one);
    EXPECT_EQ(sep.row(3)[4], m.row(3)[4]);
    stb::mat<std::uint32_t> flat(9, 6, 1);
    for (int y = 0; y < 6; ++y)
        for (int x = 0; x < 9; ++x) flat.row(y)[x] = 4294967295u - 1u;
    EXPECT_EQ(stb::box_blur(flat, 2).row(2)[3], 4294967294u);
    EXPECT_EQ(stb::gaussian_blur(flat, 1.0f).row(2)[3], 4294967294u);
}

UTEST(libstb_wide_tests, test_a_double_image_is_filtered_in_double) {
    const stb::mat32f f = stb::cast<float>(make_picture(21, 17, 3));
    stb::mat<double> d(f.width(), f.height(), f.channels());
    for (std::size_t i = 0; i < f.size(); ++i) d.data()[i] = double(f.data()[i]);
    // the same filters as for floats, to the precision of a float
    const stb::mat32f blur_f = stb::gaussian_blur(f, 1.3f);
    const stb::mat<double> blur_d = stb::gaussian_blur(d, 1.3f);
    ASSERT_EQ(blur_d.size(), blur_f.size());
    double worst = 0.0;
    for (std::size_t i = 0; i < blur_f.size(); ++i) worst = std::max(worst, std::fabs(double(blur_f.data()[i]) - blur_d.data()[i]));
    EXPECT_LT(worst, 1e-5);
    // an identity kernel is exact on doubles, not only to a float
    stb::mat<double> v(5, 5, 1);
    for (int y = 0; y < 5; ++y)
        for (int x = 0; x < 5; ++x) v.row(y)[x] = 1.0 / 3.0 + double(x + 5 * y) * 1e-12;
    stb::mat32f identity(3, 3, 1);
    identity.row(1)[1] = 1.0f;
    const stb::mat<double> same = stb::convolve(v, identity);
    for (int y = 0; y < 5; ++y)
        for (int x = 0; x < 5; ++x) EXPECT_EQ(same.row(y)[x], v.row(y)[x]);
    // a step of height 1 gives 4 for sobel and 16 for scharr, as it does for floats
    stb::mat<double> step(6, 3, 1);
    for (int y = 0; y < 3; ++y)
        for (int x = 0; x < 6; ++x) step.row(y)[x] = x < 3 ? 0.0 : 1.0;
    EXPECT_NEAR(stb::sobel(step).dx.row(1)[3], 4.0f, 1e-5f);
    EXPECT_NEAR(stb::scharr(step).dx.row(1)[3], 16.0f, 1e-5f);
}

UTEST(libstb_wide_tests, test_the_bilateral_filter_of_a_32_bit_image_keeps_every_value_and_does_not_overflow) {
    // a flat picture stays as it is: with a squared distance of (2^32)^2 an int64 would overflow, and through float 4e9 + i is lost
    stb::mat<std::uint32_t> flat(9, 7, 1);
    for (int y = 0; y < 7; ++y)
        for (int x = 0; x < 9; ++x) flat.row(y)[x] = 4000000001u;
    EXPECT_EQ(stb::bilateral_filter(flat, 2, 1.5f, 0.2f).row(3)[4], 4000000001u);
    // two plateaus the whole range apart (a squared distance of 1.8e19, more than an int64 holds): each stays exactly its own level
    stb::mat<std::uint32_t> edge(10, 5, 1);
    for (int y = 0; y < 5; ++y)
        for (int x = 0; x < 10; ++x) edge.row(y)[x] = x < 5 ? 7u : 4294967290u;
    const stb::mat<std::uint32_t> out = stb::bilateral_filter(edge, 2, 2.0f, 0.05f);
    EXPECT_EQ(out.row(2)[1], 7u);
    EXPECT_EQ(out.row(2)[8], 4294967290u);
    // 16 bits and 8 bits agree on the same picture (to a level)
    const mat8u src = make_picture(25, 19, 3);
    EXPECT_LE(largest_difference(stb::bilateral_filter(src, 2, 1.5f, 0.2f), narrow(stb::bilateral_filter(widen<std::uint16_t>(src), 2, 1.5f, 0.2f))), 1);
}

UTEST(libstb_wide_tests, test_the_bilateral_filter_takes_a_double_image_and_keeps_its_precision) {
    stb::mat<double> d(8, 6, 1);
    for (int y = 0; y < 6; ++y)
        for (int x = 0; x < 8; ++x) d.row(y)[x] = 0.25 + 1e-13 * double(x + 8 * y);
    const stb::mat<double> out = stb::bilateral_filter(d, 1, 1.0f, 0.5f);
    // every value is a weighted mean of values between 0.25 and 0.25 + 4.7e-12: it stays inside, to the last digits (a float could not tell)
    double lo = 1.0, hi = 0.0;
    for (std::size_t i = 0; i < out.size(); ++i) {
        lo = std::min(lo, out.data()[i]);
        hi = std::max(hi, out.data()[i]);
    }
    EXPECT_GE(lo, 0.25);
    EXPECT_LE(hi, 0.25 + 1e-13 * 47.0);
    EXPECT_GT(hi - lo, 1e-12);  // and the differences are still there
}

UTEST(libstb_wide_tests, test_the_guided_filter_of_a_32_bit_image_keeps_every_value) {
    // the guided filter of a flat picture is that picture: the output is a . I + b with a = 0 and b = the mean (the level 4e9 + 1
    // would be lost through a float)
    stb::mat<std::uint32_t> flat(12, 9, 1);
    for (int y = 0; y < 9; ++y)
        for (int x = 0; x < 12; ++x) flat.row(y)[x] = 4000000001u;
    EXPECT_EQ(stb::guided_filter(flat, 2, 1e-3f).row(4)[5], 4000000001u);
    // with a guide: the same, and the output follows the guide's edge (a = 1 where the guide varies and the picture is the guide)
    stb::mat<std::uint32_t> g(12, 9, 1);
    for (int y = 0; y < 9; ++y)
        for (int x = 0; x < 12; ++x) g.row(y)[x] = x < 6 ? 0u : 4294967295u;
    const stb::mat<std::uint32_t> q = stb::guided_filter(g, g, 2, 1e-6f);
    EXPECT_EQ(q.row(4)[1], 0u);
    EXPECT_EQ(q.row(4)[10], 4294967295u);
    // 16 bits and 8 bits agree on the same picture (to a level), with and without a guide
    const mat8u src = make_picture(25, 19, 3);
    EXPECT_LE(largest_difference(stb::guided_filter(src, 2, 1e-3f), narrow(stb::guided_filter(widen<std::uint16_t>(src), 2, 1e-3f))), 1);
    EXPECT_LE(largest_difference(stb::guided_filter(src, src, 2, 1e-3f), narrow(stb::guided_filter(widen<std::uint16_t>(src), widen<std::uint16_t>(src), 2, 1e-3f))), 1);
    // the errors are those of the other types
    ASSERT_THROWS(stb::guided_filter(flat, stb::mat<std::uint32_t>(3, 3, 1), 2, 1e-3f), std::invalid_argument);
    ASSERT_THROWS(stb::guided_filter(flat, 2, 0.0f), std::invalid_argument);
}

UTEST(libstb_wide_tests, test_the_guided_filter_takes_a_double_image) {
    stb::mat<double> d(10, 8, 1);
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 10; ++x) d.row(y)[x] = 0.5 + 1e-13 * double(x * y);
    const stb::mat<double> out = stb::guided_filter(d, 2, 1e-3f);
    ASSERT_EQ(out.size(), d.size());
    double lo = 1.0, hi = 0.0;
    for (std::size_t i = 0; i < out.size(); ++i) {
        lo = std::min(lo, out.data()[i]);
        hi = std::max(hi, out.data()[i]);
    }
    EXPECT_GE(lo, 0.5 - 1e-12);
    EXPECT_LE(hi, 0.5 + 1e-13 * 63.0 + 1e-12);
}

UTEST(libstb_wide_tests, test_the_guided_filter_uses_the_guide_it_is_given) {
    // a picture with an edge and a flat guide: a flat guide has no variance, so the output is the box mean of the picture and the edge is
    // smoothed; with the picture as its own guide the edge is kept. A filter that ignored its guide would keep the edge in both.
    stb::mat<std::uint16_t> p(12, 5, 1), flat_guide(12, 5, 1);
    for (int y = 0; y < 5; ++y)
        for (int x = 0; x < 12; ++x) {
            p.row(y)[x] = x < 6 ? 0 : 60000;
            flat_guide.row(y)[x] = 20000;
        }
    const int smoothed = stb::guided_filter(p, flat_guide, 2, 1e-3f).row(2)[5];
    EXPECT_GT(smoothed, 10000);
    EXPECT_LT(smoothed, 50000);
    EXPECT_LT(stb::guided_filter(p, p, 2, 1e-3f).row(2)[5], 5000);
}

UTEST(libstb_wide_tests, test_unsharp_mask_of_a_32_bit_image_keeps_every_value) {
    // a flat picture is left as it is: through float the level 4e9 + 1 would be lost on the way in and out
    stb::mat<std::uint32_t> flat(9, 7, 1);
    for (int y = 0; y < 7; ++y)
        for (int x = 0; x < 9; ++x) flat.row(y)[x] = 4000000001u;
    EXPECT_EQ(stb::unsharp_mask(flat, 1.2f, 1.5f).row(3)[4], 4000000001u);
    // an edge is sharpened (overshoot is clamped to the range) and a 16-bit picture agrees with the 8-bit one to a level
    stb::mat<std::uint32_t> edge(12, 5, 1);
    for (int y = 0; y < 5; ++y)
        for (int x = 0; x < 12; ++x) edge.row(y)[x] = x < 6 ? 1000000000u : 3000000000u;
    const stb::mat<std::uint32_t> sharp = stb::unsharp_mask(edge, 1.0f, 2.0f);
    EXPECT_LT(sharp.row(2)[5], 1000000000u);  // the dark side gets darker next to the edge
    EXPECT_GT(sharp.row(2)[6], 3000000000u);  // and the bright side brighter
    const mat8u src = make_picture(31, 23, 3);
    EXPECT_LE(largest_difference(stb::unsharp_mask(src, 1.5f, 1.0f, 0.02f), narrow(stb::unsharp_mask(widen<std::uint16_t>(src), 1.5f, 1.0f, 0.02f))), 1);
    // the alpha channel keeps its value
    stb::mat<std::uint16_t> rgba(6, 4, 4);
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 6; ++x)
            for (int k = 0; k < 4; ++k) rgba.row(y)[x * 4 + k] = std::uint16_t(k == 3 ? 12345 : 1000 * (x + 1));
    EXPECT_EQ(stb::unsharp_mask(rgba, 1.0f, 3.0f).row(2)[3 * 4 + 3], 12345);
    ASSERT_THROWS(stb::unsharp_mask(flat, 0.0f), std::invalid_argument);
}

UTEST(libstb_wide_tests, test_unsharp_mask_and_pixelize_take_a_double_image) {
    stb::mat<double> d(8, 6, 1);
    for (int y = 0; y < 6; ++y)
        for (int x = 0; x < 8; ++x) d.row(y)[x] = 0.5 + 1e-13 * double(x);
    // a flat enough picture: nothing is sharpened beyond the clamp, and the values stay in [0, 1]
    const stb::mat<double> out = stb::unsharp_mask(d, 1.0f, 1.0f);
    for (std::size_t i = 0; i < out.size(); ++i) {
        EXPECT_GE(out.data()[i], 0.0);
        EXPECT_LE(out.data()[i], 1.0);
    }
    // pixelize is the mean of each block, to the last digit of a double
    stb::mat<double> m(4, 2, 1);
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 4; ++x) m.row(y)[x] = 0.1 + 1e-14 * double(x + 4 * y);
    const stb::mat<double> p = stb::pixelize(m, 2, 2);
    EXPECT_NEAR(p.row(0)[0], 0.1 + 1e-14 * (0 + 1 + 4 + 5) / 4.0, 1e-17);
    EXPECT_EQ(p.row(1)[1], p.row(0)[0]);  // a block is one value
}

UTEST(libstb_wide_tests, test_pixelize_of_a_32_bit_image_does_not_overflow_with_an_alpha_channel) {
    // a block of 4 RGBA pixels, colour 4294967290 and alpha 4294967295: the alpha-weighted sum of a colour is 4 * 4294967290 * 4294967295 =
    // 7.4e19, more than a uint64 holds (1.8e19), so the sums of a 32-bit type are made in double
    stb::mat<std::uint32_t> m(2, 2, 4);
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 2; ++x) {
            std::uint32_t* px = m.row(y) + x * 4;
            px[0] = 4294967290u;
            px[1] = 4294967290u;
            px[2] = 4294967290u;
            px[3] = 4294967295u;
        }
    const stb::mat<std::uint32_t> p = stb::pixelize(m, 2, 2);
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 2; ++x) {
            EXPECT_EQ(p.row(y)[x * 4 + 0], 4294967290u);
            EXPECT_EQ(p.row(y)[x * 4 + 3], 4294967295u);
        }
    // 16 bits stays exact in integers: the mean of 1, 2 is 1.5, which rounds up to 2
    stb::mat<std::uint16_t> h(2, 1, 1);
    h.row(0)[0] = 1;
    h.row(0)[1] = 2;
    EXPECT_EQ(stb::pixelize(h, 2, 1).row(0)[0], 2);
    stb::mat<std::uint32_t> half(2, 1, 1);
    half.row(0)[0] = 1;
    half.row(0)[1] = 2;
    EXPECT_EQ(stb::pixelize(half, 2, 1).row(0)[0], 2u);  // the same half-goes-up rule for 32 bits
}

UTEST(libstb_wide_tests, test_morphology_of_a_32_bit_image_is_exact_where_a_float_could_not_tell_the_values_apart) {
    // 4e9 + 0..24: a float (24 bits of mantissa) merges neighbours; a minimum and a maximum on the values themselves do not
    stb::mat<std::uint32_t> m(5, 5, 1);
    for (int y = 0; y < 5; ++y)
        for (int x = 0; x < 5; ++x) m.row(y)[x] = 4000000000u + std::uint32_t(x + 5 * y);
    const stb::mat8u se = stb::structuring_element(stb::morph_shape::rect, 3);
    const stb::mat<std::uint32_t> er = stb::erode(m, se), di = stb::dilate(m, se);
    EXPECT_EQ(er.row(2)[2], 4000000000u + 6u);   // the smallest of the 3 x 3 window around (2, 2): (1, 1) = 1 + 5
    EXPECT_EQ(di.row(2)[2], 4000000000u + 18u);  // the largest: (3, 3) = 3 + 15
    // the gradient is their difference, exact too (12 where a float would give 0 or 16)
    EXPECT_EQ(stb::morph_gradient(m, se).row(2)[2], 12u);
    // top hat and black hat of a flat picture are 0; unsigned differences never wrap
    stb::mat<std::uint32_t> flat(6, 6, 1);
    for (int y = 0; y < 6; ++y)
        for (int x = 0; x < 6; ++x) flat.row(y)[x] = 4294967295u;
    EXPECT_EQ(stb::top_hat(flat, se).row(3)[3], 0u);
    EXPECT_EQ(stb::black_hat(flat, se).row(3)[3], 0u);
    EXPECT_EQ(stb::erode(flat, se).row(3)[3], 4294967295u);
}

UTEST(libstb_wide_tests, test_morphology_of_a_16_bit_and_a_double_image) {
    // a 16-bit picture gives the 8-bit answer, level for level (the operations are comparisons: nothing is rounded)
    const mat8u src = make_picture(27, 21, 3);
    const stb::mat8u se = stb::structuring_element(stb::morph_shape::ellipse, 5);
    EXPECT_EQ(largest_difference(stb::morph_open(src, se), narrow(stb::morph_open(widen<std::uint16_t>(src), se))), 0);
    EXPECT_EQ(largest_difference(stb::morph_gradient(src, se), narrow(stb::morph_gradient(widen<std::uint16_t>(src), se))), 0);
    EXPECT_EQ(largest_difference(stb::top_hat(src, se), narrow(stb::top_hat(widen<std::uint16_t>(src), se))), 0);
    // doubles: an erosion is a minimum, to the last digit
    stb::mat<double> d(5, 1, 1);
    const double v[5] = {0.5, 0.5 + 1e-15, 0.5 - 1e-15, 0.7, 0.9};
    for (int x = 0; x < 5; ++x) d.row(0)[x] = v[x];
    const stb::mat<double> er = stb::erode(d, stb::structuring_element(stb::morph_shape::rect, 3, 1));
    EXPECT_EQ(er.row(0)[1], 0.5 - 1e-15);  // the window of x = 1 is 0.5, 0.5 + 1e-15, 0.5 - 1e-15
    EXPECT_EQ(er.row(0)[3], 0.5 - 1e-15);  // the window of x = 3 is 0.5 - 1e-15, 0.7, 0.9
}
