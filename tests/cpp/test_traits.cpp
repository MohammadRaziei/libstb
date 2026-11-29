// traits.hpp comes first and alone: it must compile without any other libstb header
#include "stb/traits.hpp"

#include <cstdint>
#include <type_traits>

#include "conftest.hpp"

// The type traits: what is a mat, what is a pixel type, what a function takes. The expected values are written out here.

namespace {
template <class T>
using mat_of = stb::mat<T>;
}

UTEST(libstb_traits_tests, test_a_mat_and_every_class_derived_from_one_is_a_mat) {
    using namespace stb::traits;
    static_assert(is_mat_v<stb::mat8u> && is_mat_v<const stb::mat32f&> && is_mat_v<stb::image8u> && is_mat_v<stb::image8u&&>);
    static_assert(!is_mat_v<int> && !is_mat_v<std::vector<std::uint8_t>>);
    static_assert(std::is_same_v<mat_value_t<stb::image8u>, std::uint8_t>);
    static_assert(std::is_same_v<mat_value_t<const stb::mat32f&>, float>);
    EXPECT_TRUE(is_mat_v<stb::mat32i>);
}

UTEST(libstb_traits_tests, test_every_unsigned_integer_up_to_32_bits_is_a_pixel_and_nothing_else_is) {
    using namespace stb::traits;
    static_assert(is_unsigned_pixel_v<std::uint8_t> && is_unsigned_pixel_v<std::uint16_t> && is_unsigned_pixel_v<std::uint32_t>);
    // 64 bits do not fit a double, a bool and the signed integers are not pictures, floats are not integers
    static_assert(!is_unsigned_pixel_v<std::uint64_t> && !is_unsigned_pixel_v<bool> && !is_unsigned_pixel_v<std::int16_t>);
    static_assert(!is_unsigned_pixel_v<std::int32_t> && !is_unsigned_pixel_v<float> && !is_unsigned_pixel_v<double>);
    EXPECT_FALSE(is_unsigned_pixel_v<std::uint64_t>);
}

UTEST(libstb_traits_tests, test_the_pixels_with_a_table_of_levels_are_those_of_at_most_16_bits) {
    using namespace stb::traits;
    static_assert(is_tabled_pixel_v<std::uint8_t> && is_tabled_pixel_v<std::uint16_t> && !is_tabled_pixel_v<std::uint32_t>);
    static_assert(!is_continuous_pixel_v<std::uint8_t> && !is_continuous_pixel_v<std::uint16_t> && is_continuous_pixel_v<std::uint32_t>);
    static_assert(!is_tabled_pixel_v<float> && !is_continuous_pixel_v<float>);
    static_assert(is_native_pixel_v<std::uint8_t> && is_native_pixel_v<float> && !is_native_pixel_v<std::uint16_t>);
    static_assert(is_emulated_pixel_v<std::uint16_t> && is_emulated_pixel_v<std::uint32_t> && !is_emulated_pixel_v<std::uint8_t>);
    EXPECT_TRUE(is_continuous_pixel_v<std::uint32_t>);
}

UTEST(libstb_traits_tests, test_what_a_function_takes_is_an_image_input_or_a_mat_of_an_unsigned_pixel) {
    using namespace stb::traits;
    static_assert(is_image_input_v<stb::mat8u> && is_image_input_v<stb::mat32f> && is_image_input_v<const stb::image8u&>);
    static_assert(!is_image_input_v<mat_of<std::uint16_t>> && !is_image_input_v<int>);
    static_assert(is_pixel_input_v<stb::mat8u> && is_pixel_input_v<stb::mat32f> && is_pixel_input_v<mat_of<std::uint16_t>> &&
                  is_pixel_input_v<const mat_of<std::uint32_t>&>);
    static_assert(!is_pixel_input_v<stb::mat32i> && !is_pixel_input_v<mat_of<std::uint64_t>> && !is_pixel_input_v<int>);
    // the drop-out types give R (M by default) for what they accept
    static_assert(std::is_same_v<if_pixel_t<stb::mat8u>, stb::mat8u>);
    static_assert(std::is_same_v<if_pixel_t<mat_of<std::uint16_t>, int>, int>);
    static_assert(std::is_same_v<if_pixel_mutable_t<stb::mat32f>, stb::mat32f&>);
    static_assert(std::is_same_v<if_image_mutable_t<stb::mat8u>, stb::mat8u&>);
    EXPECT_TRUE(is_pixel_input_v<mat_of<std::uint16_t>>);
    EXPECT_FALSE(is_image_input_v<mat_of<std::uint16_t>>);
}

UTEST(libstb_traits_tests, test_the_compute_type_holds_every_value_of_the_pixel_type_exactly) {
    using namespace stb::traits;
    static_assert(std::is_same_v<compute_t<std::uint8_t>, float> && std::is_same_v<compute_t<std::uint16_t>, float>);
    static_assert(std::is_same_v<compute_t<float>, float>);
    // a float has 24 bits of mantissa: 32 bits need a double
    static_assert(std::is_same_v<compute_t<std::uint32_t>, double> && std::is_same_v<compute_t<double>, double>);
    static_assert(is_float_pixel_v<float> && is_float_pixel_v<double> && !is_float_pixel_v<std::uint8_t> && !is_float_pixel_v<int>);
    static_assert(is_pixel_v<std::uint16_t> && is_pixel_v<double> && !is_pixel_v<std::int32_t> && !is_pixel_v<std::uint64_t>);
    static_assert(is_pixel_mat_v<stb::mat<double>> && is_pixel_mat_v<const stb::image8u&> && !is_pixel_mat_v<stb::mat32i> && !is_pixel_mat_v<int>);
    EXPECT_TRUE(is_pixel_mat_v<stb::mat<std::uint32_t>>);
}
