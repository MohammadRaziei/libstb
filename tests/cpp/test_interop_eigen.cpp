// stb/interop/eigen.hpp (ADR-0007). Built only when CMake finds Eigen.
#include <cstdint>
#include <stdexcept>

#include "conftest.hpp"
#include "stb/interop/eigen.hpp"

using stb::image;
using stb::pixel_format;
namespace io = stb::interop;

UTEST(libstb_eigen_tests, test_from_eigen_keeps_rows_and_columns_of_a_column_major_matrix_and_a_block) {
    Eigen::Matrix<std::uint8_t, 2, 3> m;
    m << 1, 2, 3, 4, 5, 6;
    image img = io::from_eigen(m);
    ASSERT_EQ(3, img.width());
    ASSERT_EQ(2, img.height());
    for (int i = 0; i < 6; ++i) ASSERT_EQ(i + 1, int(img.data()[i]));
    image part = io::from_eigen(m.block(0, 1, 2, 2));
    ASSERT_EQ(5, int(part.data()[2]));
    ASSERT_TRUE(io::to_eigen(img) == m);
}

UTEST(libstb_eigen_tests, test_wrap_and_view_share_the_pixels) {
    io::eigen_gray m = io::eigen_gray::Zero(2, 3);
    image img = io::wrap_eigen(m);
    ASSERT_TRUE(img.data() == m.data());
    io::view_eigen(img)(1, 2) = 9;
    ASSERT_EQ(9, int(m(1, 2)));
}

UTEST(libstb_eigen_tests, test_empty_and_colour_are_refused) {
    io::eigen_gray none;
    image empty;
    image rgb(2, 2, pixel_format::rgb);
    ASSERT_THROWS(io::from_eigen(none), std::invalid_argument);
    ASSERT_THROWS(io::wrap_eigen(none), std::invalid_argument);
    ASSERT_THROWS(io::to_eigen(empty), std::invalid_argument);
    ASSERT_THROWS(io::to_eigen(rgb), std::invalid_argument);
    ASSERT_THROWS(io::view_eigen(rgb), std::invalid_argument);
}
