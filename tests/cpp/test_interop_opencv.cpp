// stb/interop/opencv.hpp (ADR-0007). Built only when CMake finds OpenCV.
#include <stdexcept>

#include "conftest.hpp"
#include "stb/interop/opencv.hpp"

using stb::image;
using stb::pixel_format;
namespace io = stb::interop;

UTEST(libstb_opencv_tests, test_from_mat_and_to_mat_swap_red_and_blue_and_copy) {
    cv::Mat bgr(3, 4, CV_8UC3, cv::Scalar(10, 20, 30));
    image img = io::from_mat(bgr);
    ASSERT_EQ(4, img.width());
    ASSERT_EQ(3, img.height());
    ASSERT_EQ(30, int(img.data()[0]));
    ASSERT_EQ(10, int(img.data()[2]));
    cv::Mat back = io::to_mat(img);
    ASSERT_EQ(0.0, cv::norm(back, bgr, cv::NORM_INF));
    ASSERT_TRUE(back.data != bgr.data);
}

UTEST(libstb_opencv_tests, test_from_mat_reads_a_padded_roi_and_keeps_alpha_and_gray) {
    cv::Mat big(5, 5, CV_8UC4, cv::Scalar(1, 2, 3, 4));
    image img = io::from_mat(big(cv::Rect(1, 1, 2, 3)));
    ASSERT_EQ(2, img.width());
    ASSERT_EQ(3, int(img.data()[0]));
    ASSERT_EQ(4, int(img.data()[3]));
    cv::Mat gray(2, 2, CV_8UC1, cv::Scalar(7));
    ASSERT_EQ(7, int(io::from_mat(gray).data()[3]));
}

UTEST(libstb_opencv_tests, test_wrap_mat_shares_the_pixels_and_keeps_them_alive) {
    image img;
    {
        cv::Mat m(2, 2, CV_8UC3, cv::Scalar(10, 20, 30));
        img = io::wrap_mat(m);
        ASSERT_TRUE(img.data() == m.data);
    }
    ASSERT_EQ(10, int(img.data()[0]));  // the order is left as it is
    cv::Mat v = io::view_mat(img);
    ASSERT_TRUE(v.data == img.data());
}

UTEST(libstb_opencv_tests, test_what_is_not_an_8_bit_picture_is_refused) {
    cv::Mat big(4, 4, CV_8UC1, cv::Scalar(0));
    image empty;
    ASSERT_THROWS(io::from_mat(cv::Mat()), std::invalid_argument);
    ASSERT_THROWS(io::from_mat(cv::Mat(2, 2, CV_16UC1)), std::invalid_argument);
    ASSERT_THROWS(io::wrap_mat(big(cv::Rect(0, 0, 2, 2))), std::invalid_argument);
    ASSERT_THROWS(io::to_mat(empty), std::invalid_argument);
    ASSERT_THROWS(io::view_mat(empty), std::invalid_argument);
}
