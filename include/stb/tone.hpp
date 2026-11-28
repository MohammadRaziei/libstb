#pragma once

// Tone: histograms and the adjustments of brightness and contrast built on them (equalize, auto_contrast,
// match_histogram, clahe), and gamma, levels and look-up tables. They work on 8-bit data (mat8u, so image8u too),
// on floats (mat32f, which is image32f) and on 16 and 32 bits (mat<std::uint16_t>, mat<std::uint32_t>): the integers up to 16
// bits are done with a table that has one entry for each level (the same code for 8 and 16 bits), a 32-bit one as floats.
//
// The functions that know what a channel means take an image: 1 to 4 channels, which are gray, gray + alpha,
// RGB and RGBA. The alpha channel is never changed. Whatever you pass in is what you get back: an image8u
// gives an image8u, a mat8u a mat8u, a mat32f a mat32f. Floats are read as 0 = black and 1 = full
// intensity: values outside [0, 1] are treated as the nearest end of the range (the result is always in
// [0, 1]) and a NaN passes through unchanged.
//
// Every function exists in three forms (shown for equalize):
//
//   equalize(img)              a new image; img is not touched
//   equalize(std::move(img))   the result is made in img's own memory and returned: no new buffer. A
//                              temporary is a rvalue too, so equalize(gamma(img, 1.2f)) allocates once
//   equalize_inplace(img)      img itself is changed (also an image that views memory of someone else's,
//                              such as a numpy array: that memory changes)
//
// All three give the same bytes. A call that throws (a mat of 5 or more channels, a bad argument) leaves
// the image as it was. An empty image is returned as it is.
//
//   image8u img = image8u::decode(bytes, size);
//   image8u better = stb::equalize(img);                         // luma only: the colours do not shift
//   stb::auto_contrast_inplace(img, 1.0f);                       // drop the darkest and brightest 1 %
//   mat32f f = stb::equalize(stb::cast<float>(img));                  // the same on floats
//   mat32i h = stb::histogram(img);                              // 256 x 1 x channels counts (one bin for each level)
//
// On integer data up to 16 bits the result is exact integer arithmetic; on floats the order of the operations is fixed, so
// the same call gives the same bits on every number of threads (stb::set_threads).

#include <cstdint>
#include <limits>
#include <type_traits>

#include "stb/export.hpp"
#include "stb/image.hpp"
#include "stb/mat.hpp"

namespace stb {

// What a function that adjusts the tones of a colour image looks at.
enum class tone_mode {
    luma,         // only the brightness (BT.601 Y of RGB) is changed and the colour is kept: the same amount
                  // is added to red, green and blue. For gray and gray + alpha it is the gray value.
    per_channel,  // every colour channel (not alpha) on its own, which can shift the colours
};

// The name of a tone mode ("luma", "per_channel") and back. tone_mode_from_name throws std::invalid_argument for
// another name.
STB_API std::string_view tone_mode_name(tone_mode m) noexcept;
STB_API tone_mode tone_mode_from_name(std::string_view name);

// ------------------------------------------------------------------------------------------- histograms

namespace detail {
template <class T>
STB_API mat32i histogram_mat(const mat<T>& src, int bins);

// One bin for every level of an integer type, at most 65536 of them (256 on 8 bits, 65536 on 16 and 32 bits); 256 for floats.
template <class T>
constexpr int default_histogram_bins() {
    if constexpr (std::is_floating_point_v<T>) return 256;
    else return std::numeric_limits<T>::digits >= 16 ? 65536 : (1 << std::numeric_limits<T>::digits);
}
}  // namespace detail

// How many values of each bin there are, one channel of the result for each channel of src (alpha included): a bins x 1 x channels
// mat32i, (bin, 0, channel). A pixel is read as value / max (0 to 1, the same for every type), and `bins` equal bins cover that
// range: the last one includes the maximum. An integer level goes to bin floor(level * bins / 2^digits) in integer arithmetic, so
// with the default (one bin for each level, up to 65536 bins) bin i holds level i, and a 32-bit value is counted by its top 16
// bits. Floats: values outside [0, 1] count in the first or last bin, NaNs are not counted. An empty src gives an empty mat32i.
// Throws invalid_argument for bins below 1 or above 65536, and for more than 2^31 - 1 values.
template <class M>
traits::if_pixel_t<M, mat32i> histogram(const M& src, int bins = detail::default_histogram_bins<traits::mat_value_t<M>>()) {
    return detail::histogram_mat<traits::mat_value_t<M>>(src, bins);
}

// ----------------------------------------------------------------------------------------------- look-up tables

// The tables have one entry for each level of the type T (256 for std::uint8_t, 65536 for std::uint16_t): a width x 1 x 1 mat<T>.

// A table of max * (i / max) ^ (1 / g), rounded: g above 1 brightens, below 1 darkens.
// Throws invalid_argument unless g is a positive finite number.
template <class T = std::uint8_t>
STB_API std::enable_if_t<traits::is_tabled_pixel_v<T>, mat<T>> gamma_lut(float g);

// A table of the levels adjustment of an image editor: the input range [in_black, in_white] is
// stretched to [0, 1] (and clamped), raised to 1 / g, then mapped to [out_black, out_white]. All
// levels are fractions of the full range (0.1 is 25.5 of 255). Throws invalid_argument unless
// 0 <= in_black < in_white <= 1, 0 <= out_black, out_white <= 1 and g is a positive finite number.
template <class T = std::uint8_t>
STB_API std::enable_if_t<traits::is_tabled_pixel_v<T>, mat<T>> levels_lut(float in_black, float in_white, float g = 1.0f,
                                                                          float out_black = 0.0f, float out_white = 1.0f);

// src with every value v replaced by the table's entry v. A lut with one channel is used for all channels of
// src (alpha too: this is plain arithmetic on the numbers, nothing here knows what a channel is), a lut with
// as many channels as src has one table for each. The lut is `levels` x 1 (256 for 8 bits, 65536 for 16 bits). Throws
// invalid_argument for another shape.
STB_API image8u apply_lut(const mat8u& src, const mat8u& lut);
STB_API mat<std::uint16_t> apply_lut(const mat<std::uint16_t>& src, const mat<std::uint16_t>& lut);

// ------------------------------------------------------------------------------------------- adjustments
//
// The work is done by the *_inplace functions, which are templates on the element type that libstb has built for
// std::uint8_t, std::uint16_t and float (an image8u is a mat<std::uint8_t>, so it goes to the first); a 32-bit mat goes through
// float (below) and a mat of any other element type does not compile. The forms that return an image are thin wrappers over them.

namespace detail {
// The element types the tone functions are compiled for: the tabled integers (8 and 16 bits) and float.
template <class T>
using tone_t = std::enable_if_t<traits::is_tabled_pixel_v<T> || std::is_same_v<T, float>, void>;
}  // namespace detail

namespace detail {
template <class T>
STB_API tone_t<T> equalize_inplace_mat(mat<T>& img, tone_mode mode);
template <class T, class = std::enable_if_t<traits::is_continuous_pixel_v<T>>>
void equalize_inplace_mat(mat<T>& img, tone_mode mode) {
    via_float_inplace(img, [&](mat32f& f) { equalize_inplace_mat<float>(f, mode); });
}
}  // namespace detail

// ---- equalize: the levels are spread so that each one is used about as often (the cumulative histogram becomes
// a straight line). A picture whose values are all equal is returned unchanged. On floats the histogram has 256
// bins and the mapping is the cumulative histogram, interpolated between the bin edges.
template <class M>
traits::if_pixel_mutable_t<M> equalize_inplace(M& img, tone_mode mode = tone_mode::luma) {
    detail::equalize_inplace_mat<traits::mat_value_t<M>>(img, mode);
    return img;
}

template <class M>
traits::if_pixel_rvalue_t<M> equalize(M&& img, tone_mode mode = tone_mode::luma) {
    equalize_inplace(img, mode);
    return std::move(img);
}
template <class M>
traits::if_pixel_t<M> equalize(const M& src, tone_mode mode = tone_mode::luma) {
    return equalize(src.copy(), mode);
}

namespace detail {
template <class T>
STB_API tone_t<T> auto_contrast_inplace_mat(mat<T>& img, float cutoff_percent, tone_mode mode);
template <class T, class = std::enable_if_t<traits::is_continuous_pixel_v<T>>>
void auto_contrast_inplace_mat(mat<T>& img, float cutoff_percent, tone_mode mode) {
    via_float_inplace(img, [&](mat32f& f) { auto_contrast_inplace_mat<float>(f, cutoff_percent, mode); });
}
}  // namespace detail

// ---- auto_contrast: the darkest and the brightest `cutoff_percent` percent of the values are dropped (they
// become 0 and full intensity), and what is left is stretched linearly over the whole range, as Pillow's
// ImageOps.autocontrast does (within one level on 8 bits). 0 stretches from the smallest to the largest value.
// Throws invalid_argument unless 0 <= cutoff_percent < 50. A picture that has a single value left is returned
// unchanged.
template <class M>
traits::if_pixel_mutable_t<M> auto_contrast_inplace(M& img, float cutoff_percent = 0.0f, tone_mode mode = tone_mode::luma) {
    detail::auto_contrast_inplace_mat<traits::mat_value_t<M>>(img, cutoff_percent, mode);
    return img;
}

template <class M>
traits::if_pixel_rvalue_t<M> auto_contrast(M&& img, float cutoff_percent = 0.0f, tone_mode mode = tone_mode::luma) {
    auto_contrast_inplace(img, cutoff_percent, mode);
    return std::move(img);
}
template <class M>
traits::if_pixel_t<M> auto_contrast(const M& src, float cutoff_percent = 0.0f, tone_mode mode = tone_mode::luma) {
    return auto_contrast(src.copy(), cutoff_percent, mode);
}

namespace detail {
template <class T>
STB_API tone_t<T> match_histogram_inplace_mat(mat<T>& img, const mat<T>& reference,
                                                                     tone_mode mode);
template <class T, class = std::enable_if_t<traits::is_continuous_pixel_v<T>>>
void match_histogram_inplace_mat(mat<T>& img, const mat<T>& reference, tone_mode mode) {
    via_float_inplace(img, [&](mat32f& f) { match_histogram_inplace_mat<float>(f, cast<float>(reference), mode); });
}
}  // namespace detail

// ---- match_histogram: the levels are moved so that the histogram of the result follows the one of `reference`
// (its size does not matter, its element type and number of channels must be those of the image). The
// reference is not changed. Throws invalid_argument for an empty reference or another number of channels.
template <class M>
traits::if_pixel_mutable_t<M> match_histogram_inplace(M& img, const mat<traits::mat_value_t<M>>& reference,
                                                  tone_mode mode = tone_mode::luma) {
    detail::match_histogram_inplace_mat<traits::mat_value_t<M>>(img, reference, mode);
    return img;
}

template <class M>
traits::if_pixel_rvalue_t<M> match_histogram(M&& img, const mat<traits::mat_value_t<M>>& reference,
                                             tone_mode mode = tone_mode::luma) {
    match_histogram_inplace(img, reference, mode);
    return std::move(img);
}
template <class M>
traits::if_pixel_t<M> match_histogram(const M& src, const mat<traits::mat_value_t<M>>& reference,
                                      tone_mode mode = tone_mode::luma) {
    return match_histogram(src.copy(), reference, mode);
}

namespace detail {
template <class T>
STB_API tone_t<T> clahe_inplace_mat(mat<T>& img, float clip_limit, int tiles_x, int tiles_y,
                                                           tone_mode mode);
template <class T, class = std::enable_if_t<traits::is_continuous_pixel_v<T>>>
void clahe_inplace_mat(mat<T>& img, float clip_limit, int tiles_x, int tiles_y, tone_mode mode) {
    via_float_inplace(img, [&](mat32f& f) { clahe_inplace_mat<float>(f, clip_limit, tiles_x, tiles_y, mode); });
}
}  // namespace detail

// ---- clahe: contrast-limited adaptive histogram equalisation. The picture is cut into tiles_x x tiles_y tiles (tiles_y 0
// means the same as tiles_x); each tile gets its own equalisation whose histogram is cut at `clip_limit` times the mean
// count of a bin (the excess is shared out again), and every pixel is mapped by the mappings of its four nearest tiles,
// mixed bilinearly, so no tile edge shows. clip_limit 1 spreads nothing, 2 to 4 is usual; a bigger one is closer to
// equalize. A tile that has a single value is left as it is, so a picture of one value is returned unchanged. Throws
// invalid_argument for a clip_limit that is not finite and >= 1, tiles_x < 1, tiles_y < 0, or more tiles than pixels
// along an axis. On floats the mapping is interpolated between 256 bins, as in equalize.
template <class M>
traits::if_pixel_mutable_t<M> clahe_inplace(M& img, float clip_limit = 2.0f, int tiles_x = 8, int tiles_y = 0,
                                        tone_mode mode = tone_mode::luma) {
    detail::clahe_inplace_mat<traits::mat_value_t<M>>(img, clip_limit, tiles_x, tiles_y, mode);
    return img;
}

template <class M>
traits::if_pixel_rvalue_t<M> clahe(M&& img, float clip_limit = 2.0f, int tiles_x = 8, int tiles_y = 0,
                                   tone_mode mode = tone_mode::luma) {
    clahe_inplace(img, clip_limit, tiles_x, tiles_y, mode);
    return std::move(img);
}
template <class M>
traits::if_pixel_t<M> clahe(const M& src, float clip_limit = 2.0f, int tiles_x = 8, int tiles_y = 0,
                            tone_mode mode = tone_mode::luma) {
    return clahe(src.copy(), clip_limit, tiles_x, tiles_y, mode);
}

namespace detail {
template <class T>
STB_API tone_t<T> gamma_inplace_mat(mat<T>& img, float g);
template <class T, class = std::enable_if_t<traits::is_continuous_pixel_v<T>>>
void gamma_inplace_mat(mat<T>& img, float g) {
    via_float_inplace(img, [&](mat32f& f) { gamma_inplace_mat<float>(f, g); });
}
}  // namespace detail

// ---- gamma: every colour channel c becomes c ^ (1 / g) (0 to 1): g above 1 brightens, below 1 darkens. Alpha is
// kept. Throws invalid_argument unless g is a positive finite number.
template <class M>
traits::if_pixel_mutable_t<M> gamma_inplace(M& img, float g) {
    detail::gamma_inplace_mat<traits::mat_value_t<M>>(img, g);
    return img;
}

template <class M>
traits::if_pixel_rvalue_t<M> gamma(M&& img, float g) {
    gamma_inplace(img, g);
    return std::move(img);
}
template <class M>
traits::if_pixel_t<M> gamma(const M& src, float g) {
    return gamma(src.copy(), g);
}

namespace detail {
template <class T>
STB_API tone_t<T> levels_inplace_mat(mat<T>& img, float in_black, float in_white, float g,
                                                            float out_black, float out_white);
template <class T, class = std::enable_if_t<traits::is_continuous_pixel_v<T>>>
void levels_inplace_mat(mat<T>& img, float in_black, float in_white, float g, float out_black, float out_white) {
    via_float_inplace(img, [&](mat32f& f) { levels_inplace_mat<float>(f, in_black, in_white, g, out_black, out_white); });
}
}  // namespace detail

// ---- levels: the input range [in_black, in_white] of every colour channel is stretched to [0, 1], raised to
// 1 / g and mapped to [out_black, out_white] (see levels_lut for the rules). Alpha is kept.
template <class M>
traits::if_pixel_mutable_t<M> levels_inplace(M& img, float in_black, float in_white, float g = 1.0f, float out_black = 0.0f,
                                         float out_white = 1.0f) {
    detail::levels_inplace_mat<traits::mat_value_t<M>>(img, in_black, in_white, g, out_black, out_white);
    return img;
}

template <class M>
traits::if_pixel_rvalue_t<M> levels(M&& img, float in_black, float in_white, float g = 1.0f, float out_black = 0.0f,
                                    float out_white = 1.0f) {
    levels_inplace(img, in_black, in_white, g, out_black, out_white);
    return std::move(img);
}
template <class M>
traits::if_pixel_t<M> levels(const M& src, float in_black, float in_white, float g = 1.0f, float out_black = 0.0f,
                             float out_white = 1.0f) {
    return levels(src.copy(), in_black, in_white, g, out_black, out_white);
}

}  // namespace stb
