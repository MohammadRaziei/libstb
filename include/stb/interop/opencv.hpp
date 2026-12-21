#pragma once
// libstb <-> OpenCV (ADR-0007). Optional: stb.h does not include it, and it needs only opencv_core.
// libstb is RGB, a cv::Mat of 3 or 4 channels is BGR by OpenCV's convention: from_mat() and to_mat()
// copy and swap red and blue; wrap_mat() and view_mat() share the pixels and therefore cannot.
#include <cstdint>
#include <memory>
#include <stdexcept>

#include <opencv2/core.hpp>

#include "stb/image.hpp"

namespace stb::interop {

namespace detail {
inline void check_mat(const cv::Mat& m) {
    if (m.empty() || m.dims != 2 || m.depth() != CV_8U || m.channels() > 4)
        throw std::invalid_argument("expected a non-empty 2D 8-bit cv::Mat of 1 to 4 channels");
}
// Rows of `channels` values, red and blue swapped when there are both.
inline void copy_rgb_bgr(std::uint8_t* dst, std::size_t dst_stride, const std::uint8_t* src, std::size_t src_stride,
                         int width, int height, int channels) {
    const int order[4] = {channels > 2 ? 2 : 0, 1, channels > 2 ? 0 : 2, 3};
    permute_channels(dst, dst_stride, src, src_stride, width, height, channels, order, channels);
}
}  // namespace detail

// A copy of m in libstb's order (BGR -> RGB, BGRA -> RGBA).
inline image8u from_mat(const cv::Mat& m) {
    detail::check_mat(m);
    image8u out(m.cols, m.rows, pixel_format_from_channels(m.channels()));
    detail::copy_rgb_bgr(out.data(), out.stride(), m.data, m.step, m.cols, m.rows, m.channels());
    return out;
}

// A copy of img in OpenCV's order (RGB -> BGR, RGBA -> BGRA).
inline cv::Mat to_mat(const image8u& img) {
    if (img.empty()) throw std::invalid_argument("to_mat needs a non-empty image");
    cv::Mat out(img.height(), img.width(), CV_8UC(img.channels()));
    detail::copy_rgb_bgr(out.data, out.step, img.data(), img.stride(), img.width(), img.height(), img.channels());
    return out;
}

// A view of m: no copy, channels stay as they are (BGR stays BGR). The image keeps m's buffer alive
// (unless m itself views foreign memory). m must be continuous: use from_mat() for a padded or cropped one.
inline image8u wrap_mat(const cv::Mat& m) {
    detail::check_mat(m);
    if (!m.isContinuous()) throw std::invalid_argument("wrap_mat needs a continuous cv::Mat");
    auto keep = std::make_shared<cv::Mat>(m);  // shares the buffer and counts the reference
    return image8u::wrap(m.cols, m.rows, pixel_format_from_channels(m.channels()), keep->data, keep);
}

// A view of img: no copy, so OpenCV will read the RGB order as BGR. img must outlive the returned cv::Mat.
inline cv::Mat view_mat(image8u& img) {
    if (img.empty()) throw std::invalid_argument("view_mat needs a non-empty image");
    return cv::Mat(img.height(), img.width(), CV_8UC(img.channels()), img.data(), img.stride());
}

}  // namespace stb::interop
