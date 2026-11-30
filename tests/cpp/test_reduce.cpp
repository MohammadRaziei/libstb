#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

#include "conftest.hpp"

// The reductions, the matrix norms and the comparisons of a mat. The expected values are written out here (worked by hand or known
// to many digits), not taken from the library.

namespace {
template <class T>
stb::mat<T> make(int w, int h, int c, std::vector<T> v) {
    return stb::mat<T>(w, h, c, std::move(v));
}
}  // namespace

UTEST(libstb_reduce_tests, test_the_sum_is_exact_in_the_wide_type_of_its_element) {
    EXPECT_EQ(make<std::uint8_t>(3, 2, 1, {255, 255, 255, 255, 255, 1}).sum(), std::uint64_t(1276));
    // 3 values of 4e9 do not fit 32 bits
    EXPECT_EQ(make<std::uint32_t>(3, 1, 1, {4000000000u, 4000000000u, 4000000000u}).sum(), std::uint64_t(12000000000ull));
    EXPECT_EQ(make<std::int16_t>(4, 1, 1, {-32768, 32767, -5, 3}).sum(), std::int64_t(-3));
    EXPECT_EQ(make<std::int32_t>(2, 1, 1, {-2000000000, -2000000000}).sum(), std::int64_t(-4000000000ll));
    EXPECT_NEAR(make<float>(3, 1, 1, {0.5f, 0.25f, 0.125f}).sum(), 0.875, 1e-15);
    // a float is added in double: 1e8 + 1 stays visible where a float would lose it
    EXPECT_NEAR(make<float>(2, 1, 1, {100000000.0f, 1.0f}).sum(), 100000001.0, 1e-9);
    EXPECT_EQ(stb::mat<std::uint8_t>().sum(), std::uint64_t(0));
}

UTEST(libstb_reduce_tests, test_mean_min_max_and_the_absolute_values) {
    const stb::mat<std::uint8_t> a = make<std::uint8_t>(2, 2, 2, {1, 2, 3, 4, 5, 6, 7, 10});  // 2 x 2 pixels, 2 channels
    EXPECT_NEAR(a.mean(), 38.0 / 8.0, 1e-15);
    EXPECT_EQ(a.min(), 1);
    EXPECT_EQ(a.max(), 10);
    const stb::mat<std::int16_t> s = make<std::int16_t>(3, 1, 1, {-32768, 5, -7});
    EXPECT_EQ(s.min(), -32768);
    EXPECT_EQ(s.max(), 5);
    EXPECT_EQ(s.abs_sum(), std::uint64_t(32780));  // the smallest value does not overflow
    EXPECT_NEAR(s.abs_max(), 32768.0, 0.0);
    EXPECT_NEAR(make<float>(3, 1, 1, {3.0f, -4.0f, 0.0f}).norm_sq(), 25.0, 1e-15);
    // NaNs are ignored by min and max, and by abs_max
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const stb::mat<float> f = make<float>(4, 1, 1, {nan, 2.0f, -3.0f, nan});
    EXPECT_NEAR(f.min(), -3.0, 0.0);
    EXPECT_NEAR(f.max(), 2.0, 0.0);
    EXPECT_NEAR(f.abs_max(), 3.0, 0.0);
    EXPECT_TRUE(std::isnan(make<float>(2, 1, 1, {nan, nan}).max()));
    ASSERT_THROWS(stb::mat<std::uint8_t>().mean(), std::invalid_argument);
    ASSERT_THROWS(stb::mat<float>().min(), std::invalid_argument);
    ASSERT_THROWS(stb::mat<float>().max(), std::invalid_argument);
}

UTEST(libstb_reduce_tests, test_the_matrix_norms_of_a_2_by_2_matrix) {
    // [[1, 2], [3, 4]]: columns sum to 4 and 6, rows to 3 and 7, sqrt(30) for Frobenius, singular values 5.4649857042190427 and
    // 0.36596619062625746 (their sum is sqrt(30 + 2 * |det|) = sqrt(34))
    const stb::mat<double> m = make<double>(2, 2, 1, {1, 2, 3, 4});
    EXPECT_NEAR(m.norm1()[0], 6.0, 1e-12);
    EXPECT_NEAR(m.norm_inf()[0], 7.0, 1e-12);
    EXPECT_NEAR(m.norm_fro()[0], std::sqrt(30.0), 1e-12);
    EXPECT_NEAR(m.norm2()[0], 5.4649857042190427, 1e-12);
    EXPECT_NEAR(m.norm_nuc()[0], std::sqrt(34.0), 1e-12);
    const std::vector<double> sv = m.singular_values();
    ASSERT_EQ(sv.size(), std::size_t(2));
    EXPECT_NEAR(sv[0], 5.4649857042190427, 1e-12);
    EXPECT_NEAR(sv[1], 0.36596619062625746, 1e-12);
    // an integer matrix gives the same numbers
    EXPECT_NEAR(make<std::uint8_t>(2, 2, 1, {1, 2, 3, 4}).norm2()[0], 5.4649857042190427, 1e-12);
}

UTEST(libstb_reduce_tests, test_every_channel_has_its_own_norm_and_a_wide_matrix_is_handled_as_a_tall_one) {
    // 3 x 1 pixels of 2 channels: channel 0 is the row (3, 4, 0), channel 1 is the row (0, 0, 12): one row, so every norm is a vector norm
    const stb::mat<float> m = make<float>(3, 1, 2, {3, 0, 4, 0, 0, 12});
    const std::vector<double> fro = m.norm_fro();
    ASSERT_EQ(fro.size(), std::size_t(2));
    EXPECT_NEAR(fro[0], 5.0, 1e-6);
    EXPECT_NEAR(fro[1], 12.0, 1e-6);
    EXPECT_NEAR(m.norm1()[0], 4.0, 1e-6);    // the largest column sum: a column is one value
    EXPECT_NEAR(m.norm_inf()[0], 7.0, 1e-6); // the one row sums to 7
    EXPECT_NEAR(m.norm2()[0], 5.0, 1e-6);    // a row vector: its singular value is its length
    EXPECT_NEAR(m.norm_nuc()[1], 12.0, 1e-6);
    EXPECT_EQ(m.singular_values(1).size(), std::size_t(1));
    ASSERT_THROWS(m.singular_values(2), std::invalid_argument);
    EXPECT_TRUE(stb::mat<float>().norm2().empty());
}

UTEST(libstb_reduce_tests, test_the_power_iteration_of_a_big_matrix_agrees_with_the_jacobi_singular_values) {
    // 45 x 40 is over the size (32) below which norm2 is the exact one: it is the power iteration, checked here against the full SVD
    constexpr int w = 45, h = 40;
    std::vector<double> v(std::size_t(w) * h);
    std::uint32_t state = 12345u;
    for (double& x : v) {
        state = state * 1664525u + 1013904223u;
        x = double(state >> 8) / double(1u << 24) - 0.5;
    }
    const stb::mat<double> m = make<double>(w, h, 1, v);
    const std::vector<double> sv = m.singular_values();
    ASSERT_EQ(sv.size(), std::size_t(40));
    EXPECT_NEAR(m.norm2()[0] / sv[0], 1.0, 1e-9);
    double nuc = 0.0, fro2 = 0.0;
    for (double s : sv) {
        nuc += s;
        fro2 += s * s;
    }
    EXPECT_NEAR(m.norm_nuc()[0] / nuc, 1.0, 1e-12);
    // the sum of the squared singular values is the squared Frobenius norm
    EXPECT_NEAR(m.norm_sq() / fro2, 1.0, 1e-9);
    EXPECT_NEAR(m.norm_fro()[0] * m.norm_fro()[0] / fro2, 1.0, 1e-9);
    // sorted, the largest first
    for (std::size_t i = 1; i < sv.size(); ++i) EXPECT_GE(sv[i - 1], sv[i]);
}

UTEST(libstb_reduce_tests, test_equal_allclose_and_the_largest_difference) {
    const stb::mat<float> a = make<float>(3, 1, 1, {1.0f, 2.0f, 3.0f});
    EXPECT_TRUE(a.equal(make<float>(3, 1, 1, {1.0f, 2.0f, 3.0f})));
    EXPECT_FALSE(a.equal(make<float>(3, 1, 1, {1.0f, 2.0f, 3.5f})));
    EXPECT_FALSE(a.equal(make<float>(1, 3, 1, {1.0f, 2.0f, 3.0f})));  // the same values in another shape
    EXPECT_FALSE(a.equal(stb::mat<float>()));  // an empty mat is not equal to a full one
    EXPECT_TRUE(stb::mat<float>().equal(stb::mat<float>()));
    const float nan = std::numeric_limits<float>::quiet_NaN();
    EXPECT_FALSE(make<float>(1, 1, 1, {nan}).equal(make<float>(1, 1, 1, {nan})));  // a NaN is not equal to itself
    EXPECT_TRUE(a.allclose(make<float>(3, 1, 1, {1.0f + 1e-7f, 2.0f, 3.0f})));
    EXPECT_FALSE(a.allclose(make<float>(3, 1, 1, {1.1f, 2.0f, 3.0f})));
    EXPECT_TRUE(a.allclose(make<float>(3, 1, 1, {1.1f, 2.0f, 3.0f}), 0.2, 0.0));
    EXPECT_FALSE(a.allclose(make<float>(3, 1, 1, {nan, 2.0f, 3.0f})));
    EXPECT_NEAR(a.diff_inf(make<float>(3, 1, 1, {1.5f, 2.0f, 0.0f})), 3.0, 1e-12);
    EXPECT_NEAR(make<std::uint8_t>(2, 1, 1, {250, 3}).diff_inf(make<std::uint8_t>(2, 1, 1, {3, 250})), 247.0, 0.0);  // unsigned: no wrap-around
    EXPECT_TRUE(std::isnan(a.diff_inf(make<float>(3, 1, 1, {1.0f, nan, 3.0f}))));
    ASSERT_THROWS(a.diff_inf(make<float>(1, 3, 1, {1.0f, 2.0f, 3.0f})), std::invalid_argument);
}

UTEST(libstb_reduce_tests, test_the_result_does_not_depend_on_the_number_of_threads) {
    // a float picture big enough for many blocks: the sum and the norms are the same bits with one thread and with many
    stb::mat<float> m(311, 257, 3);
    std::uint32_t state = 7u;
    for (std::size_t i = 0; i < m.size(); ++i) {
        state = state * 1664525u + 1013904223u;
        m.data()[i] = float(state >> 8) / float(1u << 24) * 1000.0f - 400.0f;
    }
    stb::set_threads(1);
    const double s1 = m.sum(), q1 = m.norm_sq(), n1 = m.norm1()[1], f1 = m.norm_fro()[2];
    stb::set_threads(4);
    const double s4 = m.sum(), q4 = m.norm_sq(), n4 = m.norm1()[1], f4 = m.norm_fro()[2];
    stb::set_threads(0);
    EXPECT_EQ(s1, s4);
    EXPECT_EQ(q1, q4);
    EXPECT_EQ(n1, n4);
    EXPECT_EQ(f1, f4);
}
