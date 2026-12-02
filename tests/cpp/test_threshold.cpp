#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <vector>

#include "stb.h"
#include "conftest.hpp"

// Thresholds: threshold, otsu_threshold and adaptive_threshold. The small cases are worked out by hand.

namespace {

using stb::image8u;
using stb::mat32f;
using stb::mat8u;

image8u gray_row(const std::vector<std::uint8_t>& v) { return image8u(int(v.size()), 1, stb::pixel_format::gray, v); }

image8u patterned8(int w, int h, stb::pixel_format f, std::uint32_t seed) {
    image8u m(w, h, f);
    std::uint32_t s = seed;
    for (std::uint8_t& v : m) {
        s = s * 1664525u + 1013904223u;
        v = std::uint8_t(s >> 24);
    }
    return m;
}

bool same_bytes(const mat8u& a, const mat8u& b) {
    return a.width() == b.width() && a.height() == b.height() && a.channels() == b.channels() &&
           std::memcmp(a.data(), b.data(), a.size_bytes()) == 0;
}

std::vector<int> row_of(const mat8u& m) {
    std::vector<int> v;
    for (int x = 0; x < m.width(); ++x) v.push_back(int(m(x, 0, 0)));
    return v;
}

// otsu by the definition, in double (one bin per level between the smallest and the largest)
int reference_otsu(const mat8u& m) {
    double hist[256] = {0};
    for (std::uint8_t v : m) hist[v] += 1.0;
    int lo = 255, hi = 0;
    for (int i = 0; i < 256; ++i)
        if (hist[i] > 0) {
            lo = std::min(lo, i);
            hi = i;
        }
    if (lo == hi) return lo;
    int best = lo;
    double best_var = -1.0;
    for (int t = lo; t < hi; ++t) {
        double w1 = 0, s1 = 0, w2 = 0, s2 = 0;
        for (int i = lo; i <= hi; ++i) (i <= t ? w1 : w2) += hist[i], (i <= t ? s1 : s2) += hist[i] * i;
        if (w1 == 0 || w2 == 0) continue;
        const double var = w1 * w2 * (s1 / w1 - s2 / w2) * (s1 / w1 - s2 / w2);
        if (var > best_var) {
            best_var = var;
            best = t;
        }
    }
    return best;
}

}  // namespace

// ---------------------------------------------------------------------------------------------------- threshold

UTEST(libstb_threshold_tests, test_threshold_is_255_above_the_level_and_0_at_or_below_it) {
    const image8u a = gray_row({0, 100, 128, 129, 255});
    const mat8u m = stb::threshold(a, 128);
    EXPECT_TRUE((row_of(m) == std::vector<int>{0, 0, 0, 255, 255}));
    EXPECT_TRUE((row_of(stb::threshold(a, 128, true)) == std::vector<int>{255, 255, 255, 0, 0}));
    const mat32f f(4, 1, 1, std::vector<float>{0.0f, 0.5f, 0.51f, 1.0f});
    EXPECT_TRUE((row_of(stb::threshold(f, 0.5f)) == std::vector<int>{0, 0, 255, 255}));
}

UTEST(libstb_threshold_tests, test_a_nan_is_never_above_the_level_so_the_inverted_mask_has_it_at_255) {
    const mat32f f(2, 1, 1, std::vector<float>{std::numeric_limits<float>::quiet_NaN(), 0.9f});
    EXPECT_TRUE((row_of(stb::threshold(f, 0.5f)) == std::vector<int>{0, 255}));
    EXPECT_TRUE((row_of(stb::threshold(f, 0.5f, true)) == std::vector<int>{255, 0}));
}

UTEST(libstb_threshold_tests, test_threshold_takes_one_channel_and_an_empty_picture_gives_an_empty_mask) {
    ASSERT_THROWS(stb::threshold(patterned8(4, 4, stb::pixel_format::rgb, 1u), 10), std::invalid_argument);
    ASSERT_THROWS(stb::threshold(mat32f(4, 4, 2), 0.5f), std::invalid_argument);
    EXPECT_TRUE(stb::threshold(image8u(), 10).empty());
    const mat8u m = stb::threshold(patterned8(5, 3, stb::pixel_format::gray, 2u), 100);
    EXPECT_EQ(m.channels(), 1);
    EXPECT_EQ(m.width(), 5);
    EXPECT_EQ(m.height(), 3);
}

// ------------------------------------------------------------------------------------------------------- otsu

UTEST(libstb_threshold_tests, test_otsu_splits_two_clusters_at_the_first_best_level) {
    std::vector<std::uint8_t> v(20, 50);
    for (int i = 10; i < 20; ++i) v[std::size_t(i)] = 200;
    // every level from 50 to 199 splits the clusters equally well: the first of them wins, as in scikit-image
    EXPECT_EQ(int(stb::otsu_threshold(gray_row(v))), 50);
}

UTEST(libstb_threshold_tests, test_otsu_of_a_flat_picture_is_its_value_and_matches_the_definition_on_noise) {
    EXPECT_EQ(int(stb::otsu_threshold(gray_row({7, 7, 7}))), 7);
    EXPECT_EQ(int(stb::otsu_threshold(gray_row({255}))), 255);
    for (std::uint32_t seed : {3u, 4u, 5u}) {
        const image8u a = patterned8(40, 30, stb::pixel_format::gray, seed);
        EXPECT_EQ(int(stb::otsu_threshold(a)), reference_otsu(a));
    }
}

UTEST(libstb_threshold_tests, test_float_otsu_lies_between_two_clusters_and_ignores_what_is_not_finite) {
    std::vector<float> v;
    for (int i = 0; i < 50; ++i) v.push_back(0.2f + 0.001f * float(i % 5));
    for (int i = 0; i < 50; ++i) v.push_back(0.8f + 0.001f * float(i % 5));
    v.push_back(std::numeric_limits<float>::infinity());
    v.push_back(std::numeric_limits<float>::quiet_NaN());
    const float t = stb::otsu_threshold(mat32f(int(v.size()), 1, 1, v));
    EXPECT_GT(t, 0.2f);
    EXPECT_LT(t, 0.8f);
    EXPECT_EQ(stb::otsu_threshold(mat32f(3, 1, 1, std::vector<float>{0.25f, 0.25f, 0.25f})), 0.25f);
}

UTEST(libstb_threshold_tests, test_otsu_refuses_an_empty_picture_and_one_without_a_finite_value) {
    ASSERT_THROWS(stb::otsu_threshold(image8u()), std::invalid_argument);
    ASSERT_THROWS(stb::otsu_threshold(mat32f(2, 1, 1, std::vector<float>{std::numeric_limits<float>::quiet_NaN(),
                                                                         std::numeric_limits<float>::infinity()})),
                  std::invalid_argument);
    ASSERT_THROWS(stb::otsu_threshold(patterned8(4, 4, stb::pixel_format::rgb, 1u)), std::invalid_argument);
}

// ---------------------------------------------------------------------------------------------- adaptive

namespace {

// a bright background that grows from 100 to 200 from left to right, with a dark vertical line in the middle column
image8u uneven_page() {
    image8u m(41, 40, stb::pixel_format::gray);
    for (int y = 0; y < 40; ++y)
        for (int x = 0; x < 41; ++x) m(x, y, 0) = std::uint8_t(100 + (100 * x) / 40 - (x == 20 ? 60 : 0));
    return m;
}

}  // namespace

UTEST(libstb_threshold_tests, test_adaptive_threshold_finds_a_dark_line_on_an_uneven_background) {
    const image8u page = uneven_page();
    for (stb::adaptive_method method : {stb::adaptive_method::mean, stb::adaptive_method::gaussian}) {
        const mat8u mask = stb::adaptive_threshold(page, 5, 10.0f, method, true);
        for (int y = 0; y < 40; ++y)
            for (int x = 0; x < 41; ++x) ASSERT_EQ(int(mask(x, y, 0)), x == 20 ? 255 : 0);
        // a plain threshold cannot do this: any level cuts the page itself
        const mat8u plain = stb::threshold(page, 150, true);
        EXPECT_NE(int(plain(2, 5, 0)), int(plain(38, 5, 0)));
    }
}

UTEST(libstb_threshold_tests, test_a_flat_picture_is_background_for_offset_0_and_inversion_swaps_the_mask) {
    const image8u flat(30, 20, stb::pixel_format::gray, std::vector<std::uint8_t>(600, 123));
    const mat32f flat_f(30, 20, 1, std::vector<float>(600, 0.37f));
    for (stb::adaptive_method method : {stb::adaptive_method::mean, stb::adaptive_method::gaussian}) {
        for (std::uint8_t v : stb::adaptive_threshold(flat, 4, 0.0f, method)) ASSERT_EQ(int(v), 0);
        for (std::uint8_t v : stb::adaptive_threshold(flat_f, 4, 0.0f, method)) ASSERT_EQ(int(v), 0);
        for (std::uint8_t v : stb::adaptive_threshold(flat, 4, 0.0f, method, true)) ASSERT_EQ(int(v), 255);
        // a positive offset lowers the level: the flat picture is then above it
        for (std::uint8_t v : stb::adaptive_threshold(flat, 4, 5.0f, method)) ASSERT_EQ(int(v), 255);
    }
}

UTEST(libstb_threshold_tests, test_adaptive_threshold_reads_floats_like_8_bits_and_refuses_bad_arguments) {
    const image8u a = patterned8(25, 20, stb::pixel_format::gray, 9u);
    // the same picture and the offset in values instead of levels
    EXPECT_TRUE(same_bytes(stb::adaptive_threshold(a, 3, 8.0f), stb::adaptive_threshold(stb::cast<float>(a), 3, 8.0f / 255.0f)));
    ASSERT_THROWS(stb::adaptive_threshold(a, 0), std::invalid_argument);
    ASSERT_THROWS(stb::adaptive_threshold(a, 1001), std::invalid_argument);
    ASSERT_THROWS(stb::adaptive_threshold(a, 3, std::numeric_limits<float>::quiet_NaN()), std::invalid_argument);
    ASSERT_THROWS(stb::adaptive_threshold(patterned8(8, 8, stb::pixel_format::rgb, 1u), 3), std::invalid_argument);
    EXPECT_TRUE(stb::adaptive_threshold(image8u(), 3).empty());
}

// ------------------------------------------------------------------------------------------ every pixel type

namespace {

// the 8-bit picture as one of an unsigned type U: a level times max(U) / 255, so that 255 is the maximum of U
template <class U>
stb::mat<U> widened(const image8u& a) {
    stb::mat<U> m(a.width(), a.height(), 1);
    const U factor = U(std::numeric_limits<U>::max() / 255);
    for (int y = 0; y < a.height(); ++y)
        for (int x = 0; x < a.width(); ++x) m(x, y, 0) = U(U(a(x, y, 0)) * factor);
    return m;
}

// otsu by the definition, in double, for a picture of 16 bits: the prefix sums of the histogram of every level
int reference_otsu16(const stb::mat<std::uint16_t>& m) {
    std::vector<double> hist(65536, 0.0);
    for (std::uint16_t v : m) hist[v] += 1.0;
    std::size_t lo = 65535, hi = 0;
    for (std::size_t i = 0; i < hist.size(); ++i)
        if (hist[i] > 0.0) {
            lo = lo < i ? lo : i;
            hi = i;
        }
    if (lo == hi) return int(lo);
    double total = 0.0, total_sum = 0.0;
    for (std::size_t i = lo; i <= hi; ++i) total += hist[i], total_sum += hist[i] * double(i);
    double w1 = 0.0, s1 = 0.0, best_var = -1.0;
    std::size_t best = lo;
    for (std::size_t t = lo; t < hi; ++t) {
        w1 += hist[t];
        s1 += hist[t] * double(t);
        const double w2 = total - w1;
        if (w1 == 0.0 || w2 == 0.0) continue;
        const double d = s1 / w1 - (total_sum - s1) / w2;
        const double var = w1 * w2 * d * d;
        if (var > best_var) {
            best_var = var;
            best = t;
        }
    }
    return int(best);
}

}  // namespace

UTEST(libstb_threshold_tests, test_threshold_compares_the_values_themselves_in_every_pixel_type) {
    // a value equal to t is 0, one above it is 255; the 32-bit pair below differs by one level, which a float could not tell
    const stb::mat<std::uint16_t> a16(4, 1, 1, std::vector<std::uint16_t>{0, 1000, 1001, 65535});
    EXPECT_TRUE(row_of(stb::threshold(a16, std::uint16_t(1000))) == (std::vector<int>{0, 0, 255, 255}));
    EXPECT_TRUE(row_of(stb::threshold(a16, std::uint16_t(1000), true)) == (std::vector<int>{255, 255, 0, 0}));
    const stb::mat<std::uint32_t> a32(3, 1, 1, std::vector<std::uint32_t>{0u, 4294967294u, 4294967295u});
    EXPECT_TRUE(row_of(stb::threshold(a32, 4294967294u)) == (std::vector<int>{0, 0, 255}));
    const double above = std::nextafter(0.5, 1.0);  // the double just above 0.5
    const stb::mat<double> ad(4, 1, 1, std::vector<double>{0.25, 0.5, above, std::numeric_limits<double>::quiet_NaN()});
    EXPECT_TRUE(row_of(stb::threshold(ad, 0.5)) == (std::vector<int>{0, 0, 255, 0}));
    EXPECT_TRUE(row_of(stb::threshold(ad, 0.5, true)) == (std::vector<int>{255, 255, 0, 255}));
    ASSERT_THROWS(stb::threshold(stb::mat<std::uint16_t>(2, 2, 3), std::uint16_t(1)), std::invalid_argument);
    EXPECT_TRUE(stb::threshold(stb::mat<double>(), 0.5).empty());
}

UTEST(libstb_threshold_tests, test_otsu_of_16_bits_has_one_bin_per_level_and_matches_the_definition) {
    // the first of the best levels between two clusters wins, as for 8 bits
    std::vector<std::uint16_t> v(20, std::uint16_t(50 * 257));
    for (int i = 10; i < 20; ++i) v[std::size_t(i)] = std::uint16_t(200 * 257);
    EXPECT_EQ(int(stb::otsu_threshold(stb::mat<std::uint16_t>(20, 1, 1, v))), 50 * 257);
    EXPECT_EQ(int(stb::otsu_threshold(stb::mat<std::uint16_t>(3, 1, 1, std::vector<std::uint16_t>{7, 7, 7}))), 7);
    EXPECT_EQ(int(stb::otsu_threshold(stb::mat<std::uint16_t>(1, 1, 1, std::vector<std::uint16_t>{65535}))), 65535);
    for (std::uint32_t seed : {3u, 4u, 5u}) {
        stb::mat<std::uint16_t> m(40, 30, 1);
        std::uint32_t s = seed;
        for (std::uint16_t& x : m) {
            s = s * 1664525u + 1013904223u;
            x = std::uint16_t(s >> 16);
        }
        EXPECT_EQ(int(stb::otsu_threshold(m)), reference_otsu16(m));
    }
    // a widened 8-bit picture has the same split, at the same level times 257
    const image8u a = patterned8(40, 30, stb::pixel_format::gray, 6u);
    EXPECT_EQ(int(stb::otsu_threshold(widened<std::uint16_t>(a))), int(stb::otsu_threshold(a)) * 257);
}

UTEST(libstb_threshold_tests, test_otsu_of_32_bits_and_doubles_uses_256_bins_between_the_smallest_and_the_largest_value) {
    std::vector<std::uint32_t> v;
    for (std::uint32_t i = 0; i < 50; ++i) v.push_back(1000000000u + 1000u * (i % 5));
    for (std::uint32_t i = 0; i < 50; ++i) v.push_back(3000000000u + 1000u * (i % 5));
    const std::uint32_t t32 = stb::otsu_threshold(stb::mat<std::uint32_t>(int(v.size()), 1, 1, v));
    EXPECT_GT(t32, 1000004000u);
    EXPECT_LT(t32, 3000000000u);
    // all equal: that value, and the largest level stays the largest level
    EXPECT_EQ(stb::otsu_threshold(stb::mat<std::uint32_t>(3, 1, 1, std::vector<std::uint32_t>{123456789u, 123456789u, 123456789u})), 123456789u);
    EXPECT_EQ(stb::otsu_threshold(stb::mat<std::uint32_t>(2, 1, 1, std::vector<std::uint32_t>{4294967295u, 4294967295u})), 4294967295u);

    std::vector<double> d;
    for (int i = 0; i < 50; ++i) d.push_back(0.2 + 0.001 * double(i % 5));
    for (int i = 0; i < 50; ++i) d.push_back(0.8 + 0.001 * double(i % 5));
    d.push_back(std::numeric_limits<double>::infinity());
    d.push_back(std::numeric_limits<double>::quiet_NaN());
    const double td = stb::otsu_threshold(stb::mat<double>(int(d.size()), 1, 1, d));
    EXPECT_GT(td, 0.2);
    EXPECT_LT(td, 0.8);
    // the same values as floats give the same split to the precision of a float
    std::vector<float> f(d.begin(), d.end());
    EXPECT_NEAR(double(stb::otsu_threshold(mat32f(int(f.size()), 1, 1, f))), td, 1e-6);
    EXPECT_EQ(stb::otsu_threshold(stb::mat<double>(3, 1, 1, std::vector<double>{0.25, 0.25, 0.25})), 0.25);
    ASSERT_THROWS(stb::otsu_threshold(stb::mat<double>(1, 1, 1, std::vector<double>{std::numeric_limits<double>::infinity()})), std::invalid_argument);
    ASSERT_THROWS(stb::otsu_threshold(stb::mat<std::uint32_t>()), std::invalid_argument);
    ASSERT_THROWS(stb::otsu_threshold(stb::mat<std::uint16_t>()), std::invalid_argument);
}

UTEST(libstb_threshold_tests, test_adaptive_threshold_finds_the_dark_line_in_every_pixel_type) {
    const image8u page = uneven_page();
    for (stb::adaptive_method method : {stb::adaptive_method::mean, stb::adaptive_method::gaussian}) {
        // the offset is 10 levels of the type: 10 * 257 of 16 bits, 10 * 16843009 of 32 bits, 10 / 255 of a double
        const mat8u m16 = stb::adaptive_threshold(widened<std::uint16_t>(page), 5, 10.0f * 257.0f, method, true);
        const mat8u m32 = stb::adaptive_threshold(widened<std::uint32_t>(page), 5, 10.0f * 16843009.0f, method, true);
        const mat8u md = stb::adaptive_threshold(stb::cast<double>(page), 5, 10.0f / 255.0f, method, true);
        for (int y = 0; y < 40; ++y)
            for (int x = 0; x < 41; ++x) {
                ASSERT_EQ(int(m16(x, y, 0)), x == 20 ? 255 : 0);
                ASSERT_EQ(int(m32(x, y, 0)), x == 20 ? 255 : 0);
                ASSERT_EQ(int(md(x, y, 0)), x == 20 ? 255 : 0);
            }
    }
    // a flat picture is background for offset 0 in every type
    for (std::uint8_t v : stb::adaptive_threshold(stb::mat<std::uint32_t>(30, 20, 1, std::vector<std::uint32_t>(600, 3000000000u)), 4)) ASSERT_EQ(int(v), 0);
    for (std::uint8_t v : stb::adaptive_threshold(stb::mat<double>(30, 20, 1, std::vector<double>(600, 0.37)), 4)) ASSERT_EQ(int(v), 0);
}

UTEST(libstb_threshold_tests, test_the_result_does_not_depend_on_the_number_of_threads) {
    const image8u a = patterned8(600, 400, stb::pixel_format::gray, 11u);
    mat8u t1, a1;
    {
        stb::thread_scope scope(1);
        t1 = stb::threshold(a, 100);
        a1 = stb::adaptive_threshold(a, 7, 3.0f);
    }
    stb::thread_scope scope(4);
    EXPECT_TRUE(same_bytes(stb::threshold(a, 100), t1));
    EXPECT_TRUE(same_bytes(stb::adaptive_threshold(a, 7, 3.0f), a1));
}
