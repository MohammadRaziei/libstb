#include <algorithm>
#include <climits>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "image/kernels.hpp"
#include "image/pixels.hpp"
#include "image/simd.hpp"
#include "stb/image.hpp"

#ifdef STB_HAVE_AVX2_DISPATCH
#include <immintrin.h>
#endif

// Geometry, channel conversion and alpha compositing for stb::image. No stb header
// is needed here: these are plain loops over the pixel buffer.

namespace stb {
namespace {

using detail::allocate;
using detail::backend;
using detail::composite_row;
using detail::convert_row;
using detail::fill_run;
using detail::luma;
using detail::need_pixels;
using detail::pick_composite_scalar;
using detail::pick_convert_scalar;
using detail::row_fn;

// ------------------------------------------------------------ flips and turns
//
// Every flip / quarter turn / transpose is out(x', y') = in(sx, sy) with sx, sy
// affine in x', y'. In bytes: source offset = off0 + x' * step_x + y' * step_y.

enum class op { flip_h, flip_v, rot180, transpose, rot90, rot270, transverse };

template <int C>
void remap(const std::uint8_t* src, std::uint8_t* dst, int ow, int oh, std::int64_t off0, std::int64_t step_x,
           std::int64_t step_y, bool tiled) {
    if (step_x == C) {  // rows stay contiguous: one memcpy per row
        for (int y = 0; y < oh; ++y)
            std::memcpy(dst + std::size_t(y) * std::size_t(ow) * C, src + off0 + y * step_y,
                        std::size_t(ow) * C);
        return;
    }
    if (!tiled) {
        for (int y = 0; y < oh; ++y) {
            const std::uint8_t* p = src + off0 + y * step_y;
            for (int x = 0; x < ow; ++x, p += step_x, dst += C) std::memcpy(dst, p, C);
        }
        return;
    }
    // A turn or transpose reads the source down its columns: do it in small tiles so
    // both sides stay in cache.
    constexpr int tile = 32;
    for (int y0 = 0; y0 < oh; y0 += tile)
        for (int x0 = 0; x0 < ow; x0 += tile) {
            const int y1 = std::min(y0 + tile, oh), x1 = std::min(x0 + tile, ow);
            for (int y = y0; y < y1; ++y) {
                const std::uint8_t* p = src + off0 + y * step_y + x0 * step_x;
                std::uint8_t* d = dst + (std::size_t(y) * std::size_t(ow) + std::size_t(x0)) * C;
                for (int x = x0; x < x1; ++x, p += step_x, d += C) std::memcpy(d, p, C);
            }
        }
}

image apply(const image& in, op o) {
    need_pixels(in);
    const std::int64_t src_w = in.width(), src_h = in.height(), src_c = in.channels(), src_stride = std::int64_t(in.stride());
    // sx = a + bx*x' + by*y'     sy = c + dx*x' + dy*y'
    std::int64_t a = 0, bx = 1, by = 0, c = 0, dx = 0, dy = 1;
    std::int64_t ow = src_w, oh = src_h;
    switch (o) {
        case op::flip_h:    a = src_w - 1; bx = -1; break;
        case op::flip_v:    c = src_h - 1; dy = -1; break;
        case op::rot180:    a = src_w - 1; bx = -1; c = src_h - 1; dy = -1; break;
        case op::transpose: ow = src_h; oh = src_w; bx = 0; by = 1; dx = 1; dy = 0; break;
        case op::rot90:     ow = src_h; oh = src_w; bx = 0; by = 1; c = src_h - 1; dx = -1; dy = 0; break;
        case op::rot270:    ow = src_h; oh = src_w; a = src_w - 1; bx = 0; by = -1; dx = 1; dy = 0; break;
        case op::transverse:ow = src_h; oh = src_w; a = src_w - 1; bx = 0; by = -1; c = src_h - 1; dx = -1; dy = 0; break;
    }
    image out = allocate(ow, oh, int(src_c));
    const std::int64_t off0 = c * src_stride + a * src_c, step_x = dx * src_stride + bx * src_c, step_y = dy * src_stride + by * src_c;
    const bool tiled = bx == 0;  // x' moves down the source's columns
    switch (src_c) {
        case 1: remap<1>(in.data(), out.data(), int(ow), int(oh), off0, step_x, step_y, tiled); break;
        case 2: remap<2>(in.data(), out.data(), int(ow), int(oh), off0, step_x, step_y, tiled); break;
        case 3: remap<3>(in.data(), out.data(), int(ow), int(oh), off0, step_x, step_y, tiled); break;
        default: remap<4>(in.data(), out.data(), int(ow), int(oh), off0, step_x, step_y, tiled); break;
    }
    return out;
}

// ------------------------------------------------------------------- kernels
//
// The loops over whole rows of pixels that dominate run time (channel conversion and
// alpha blending) live in kernels.hpp as always-inline templates and are
// instantiated three times: here as plain code (vectorised by the compiler with the
// platform's baseline SIMD: SSE2 / NEON), here again with the AVX2 target attribute, and in
// kernels_scalar.cpp compiled with auto-vectorisation off. Which one runs is the
// backend chosen in simd.cpp. All three compute the same integers: results are identical.

template <int SC, int DC>
void convert_base(const std::uint8_t* s, std::uint8_t* d, std::size_t n) { convert_row<SC, DC>(s, d, n); }
template <int SC, int DC>
void composite_base(const std::uint8_t* s, std::uint8_t* d, std::size_t n) { composite_row<SC, DC>(s, d, n); }
template <detail::premultiply_kind K>
void premultiply_base(const std::uint8_t* s, std::uint8_t* d, std::size_t n) { detail::premultiply_row<K>(s, d, n); }

struct permute_base_kernels {
    static void p4(const std::uint8_t* s, std::uint8_t* d, std::size_t n, const detail::permute_spec& spec) { detail::permute4_row(s, d, n, spec); }
    template <int A, int B, int C>
    static void p3(const std::uint8_t* s, std::uint8_t* d, std::size_t n, const detail::permute_spec& spec) { detail::permute3_row<A, B, C>(s, d, n, spec); }
    static void p43(const std::uint8_t* s, std::uint8_t* d, std::size_t n, const detail::permute_spec& spec) { detail::permute4to3_row(s, d, n, spec); }
    template <int SC, int DC>
    static void any(const std::uint8_t* s, std::uint8_t* d, std::size_t n, const detail::permute_spec& spec) { detail::permute_any_row<SC, DC>(s, d, n, spec); }
};

#ifdef STB_HAVE_AVX2_DISPATCH
template <int SC, int DC>
STB_TARGET_AVX2 void convert_avx2(const std::uint8_t* s, std::uint8_t* d, std::size_t n) { convert_row<SC, DC>(s, d, n); }
template <int SC, int DC>
STB_TARGET_AVX2 void composite_avx2(const std::uint8_t* s, std::uint8_t* d, std::size_t n) { composite_row<SC, DC>(s, d, n); }
template <detail::premultiply_kind K>
STB_TARGET_AVX2 void premultiply_avx2(const std::uint8_t* s, std::uint8_t* d, std::size_t n) { detail::premultiply_row<K>(s, d, n); }
struct permute_avx2_kernels {
    STB_TARGET_AVX2 static void p4(const std::uint8_t* s, std::uint8_t* d, std::size_t n, const detail::permute_spec& spec) { detail::permute4_row(s, d, n, spec); }
    template <int A, int B, int C>
    STB_TARGET_AVX2 static void p3(const std::uint8_t* s, std::uint8_t* d, std::size_t n, const detail::permute_spec& spec) { detail::permute3_row<A, B, C>(s, d, n, spec); }
    // 4 -> 3 with one byte shuffle per 4 pixels: 16 bytes in, 12 used bytes out (a 16-byte store whose last 4 bytes
    // the next iteration overwrites), the pixels that do not fill such a step through the word kernel.
    STB_TARGET_AVX2 static void p43(const std::uint8_t* s, std::uint8_t* d, std::size_t n, const detail::permute_spec& spec) {
        alignas(16) std::uint8_t m[16];
        for (int j = 0; j < 4; ++j)
            for (int k = 0; k < 3; ++k) m[3 * j + k] = std::uint8_t(4 * j + spec.order[k]);
        for (int k = 12; k < 16; ++k) m[k] = 0x80;  // zero
        const __m128i mask = _mm_load_si128(reinterpret_cast<const __m128i*>(m));
        std::size_t i = 0;
        for (; i + 4 <= n && 3 * i + 16 <= 3 * n; i += 4) {
            const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(s + 4 * i));
            _mm_storeu_si128(reinterpret_cast<__m128i*>(d + 3 * i), _mm_shuffle_epi8(v, mask));
        }
        detail::permute4to3_row(s + 4 * i, d + 3 * i, n - i, spec);
    }
    template <int SC, int DC>
    STB_TARGET_AVX2 static void any(const std::uint8_t* s, std::uint8_t* d, std::size_t n, const detail::permute_spec& spec) { detail::permute_any_row<SC, DC>(s, d, n, spec); }
};
#define STB_PICK(FN, SC, DC) (avx ? &FN##_avx2<SC, DC> : &FN##_base<SC, DC>)
#else
#define STB_PICK(FN, SC, DC) (&FN##_base<SC, DC>)
#endif

row_fn pick_convert(int sc, int dc, backend be) {
    if (be == backend::scalar) return pick_convert_scalar(sc, dc);
    // The hand-written SSE2 kernels also beat the AVX2-compiled loops for these pairs (every x86-64
    // CPU that has AVX2 has SSE2), so the avx2 backend uses them too.
    if (const row_fn f = detail::pick_convert_sse2(sc, dc)) return f;
    const bool avx = be == backend::avx2;
    (void)avx;
    switch (sc * 10 + dc) {
        STB_CONVERT_CASES(STB_PICK)
        default: return nullptr;  // same channel count
    }
}

row_fn pick_composite(int sc, int dc, backend be) {  // sc is 2 or 4
    if (be == backend::scalar) return pick_composite_scalar(sc, dc);
    if (const row_fn f = detail::pick_composite_sse2(sc, dc)) return f;
    const bool avx = be == backend::avx2;
    (void)avx;
    switch (sc * 10 + dc) {
        STB_COMPOSITE_CASES(STB_PICK)
        default: return STB_PICK(composite, 4, 4);
    }
}

row_fn pick_premultiply(detail::premultiply_kind kind, backend be) {
    using kind_t = detail::premultiply_kind;
    if (be == backend::scalar) return detail::pick_premultiply_scalar(kind);
#ifdef STB_HAVE_AVX2_DISPATCH
    if (be == backend::avx2) {
        switch (kind) {
            case kind_t::to_argb: return &premultiply_avx2<kind_t::to_argb>;
            case kind_t::from_argb: return &premultiply_avx2<kind_t::from_argb>;
            case kind_t::to_rgba: return &premultiply_avx2<kind_t::to_rgba>;
            default: return &premultiply_avx2<kind_t::from_rgba>;
        }
    }
#endif
    switch (kind) {
        case kind_t::to_argb: return &premultiply_base<kind_t::to_argb>;
        case kind_t::from_argb: return &premultiply_base<kind_t::from_argb>;
        case kind_t::to_rgba: return &premultiply_base<kind_t::to_rgba>;
        default: return &premultiply_base<kind_t::from_rgba>;
    }
}

detail::permute_fn pick_permute(const detail::permute_spec& spec, backend be) {
    if (be == backend::scalar) return detail::pick_permute_scalar(spec);
#ifdef STB_HAVE_AVX2_DISPATCH
    if (be == backend::avx2) return detail::pick_permute_kernel<permute_avx2_kernels>(spec);
#endif
    return detail::pick_permute_kernel<permute_base_kernels>(spec);
}

// Runs one of the row kernels over a width x height block whose rows are `*_stride` bytes
// apart. Rows that are packed back to back (and equal strides) are one call.
void premultiply_rows(detail::premultiply_kind kind, std::uint8_t* dst, std::size_t dst_stride, const std::uint8_t* src,
                      std::size_t src_stride, int width, int height) noexcept {
    if (width <= 0 || height <= 0) return;
    const row_fn fn = pick_premultiply(kind, detail::current_backend());
    const std::size_t w = std::size_t(width), h = std::size_t(height);
    if (dst_stride == 4 * w && src_stride == 4 * w) {
        fn(src, dst, w * h);
        return;
    }
    for (std::size_t y = 0; y < h; ++y) fn(src + y * src_stride, dst + y * dst_stride, w);
}

// The size that fits inside (mw, mh) with the aspect ratio of (w, h); one side is
// exactly the limit.
void fit_size(int w, int h, int mw, int mh, int& nw, int& nh) {
    const std::int64_t by_width = std::int64_t(mw) * h, by_height = std::int64_t(mh) * w;
    if (by_width <= by_height) {  // the width is the limiting side
        nw = mw;
        nh = int(std::max<std::int64_t>(1, (std::int64_t(h) * mw + w / 2) / w));
    } else {
        nh = mh;
        nw = int(std::max<std::int64_t>(1, (std::int64_t(w) * mh + h / 2) / h));
    }
}

}  // namespace

// ------------------------------------------------------------------ geometry

image image::crop(int x, int y, int width, int height) const {
    need_pixels(*this);
    if (width < 1 || height < 1) throw std::invalid_argument("crop width and height must be >= 1");
    if (x < 0 || y < 0 || std::int64_t(x) + width > width_ || std::int64_t(y) + height > height_)
        throw std::invalid_argument("crop rectangle is not inside the image");
    image out = allocate(width, height, channels_);
    const std::size_t row = std::size_t(width) * std::size_t(channels_);
    for (int r = 0; r < height; ++r)
        std::memcpy(out.data() + std::size_t(r) * row,
                    data() + std::size_t(y + r) * stride() + std::size_t(x) * std::size_t(channels_), row);
    return out;
}

image image::flip_horizontal() const { return apply(*this, op::flip_h); }
image image::flip_vertical() const { return apply(*this, op::flip_v); }
image image::transpose() const { return apply(*this, op::transpose); }

image image::rotate90(int turns) const& {
    need_pixels(*this);
    switch (((turns % 4) + 4) % 4) {
        case 1: return apply(*this, op::rot270);  // counter-clockwise, like numpy.rot90 and Pillow
        case 2: return apply(*this, op::rot180);
        case 3: return apply(*this, op::rot90);   // op::rot90 turns clockwise
        default: return copy();
    }
}

image image::rotate90(int turns) && {
    need_pixels(*this);
    if (turns % 4 == 0) return std::move(*this);
    return std::as_const(*this).rotate90(turns);
}

image image::orient(int orientation) const& {
    need_pixels(*this);
    switch (orientation) {
        case 1: return copy();
        case 2: return apply(*this, op::flip_h);
        case 3: return apply(*this, op::rot180);
        case 4: return apply(*this, op::flip_v);
        case 5: return apply(*this, op::transpose);
        case 6: return apply(*this, op::rot90);
        case 7: return apply(*this, op::transverse);
        case 8: return apply(*this, op::rot270);
        default: throw std::invalid_argument("EXIF orientation must be in 1..8");
    }
}

image image::orient(int orientation) && {
    need_pixels(*this);
    if (orientation == 1) return std::move(*this);
    return std::as_const(*this).orient(orientation);
}

image image::pad(int left, int top, int right, int bottom, std::array<std::uint8_t, 4> fill) const& {
    need_pixels(*this);
    if (left < 0 || top < 0 || right < 0 || bottom < 0)
        throw std::invalid_argument("pad widths must be >= 0");
    if (left == 0 && top == 0 && right == 0 && bottom == 0) return copy();
    const std::int64_t ow = std::int64_t(width_) + left + right, oh = std::int64_t(height_) + top + bottom;
    image out = allocate(ow, oh, channels_);
    const std::size_t c = std::size_t(channels_);
    std::uint8_t* d = out.data();
    for (std::int64_t r = 0; r < oh; ++r, d += std::size_t(ow) * c) {
        if (r < top || r >= std::int64_t(top) + height_) {
            fill_run(d, std::size_t(ow), fill.data(), channels_);
            continue;
        }
        fill_run(d, std::size_t(left), fill.data(), channels_);
        std::memcpy(d + std::size_t(left) * c, data() + std::size_t(r - top) * stride(), stride());
        fill_run(d + (std::size_t(left) + std::size_t(width_)) * c, std::size_t(right), fill.data(), channels_);
    }
    return out;
}

namespace {

// Shrinks `src` to fit max_width x max_height (aspect ratio kept); `resize_to(w, h)` does the
// resizing, so all three thumbnail overloads share this. An image that already fits is copied.
template <class ResizeTo>
image fit_into(const image& src, int max_width, int max_height, ResizeTo&& resize_to) {
    need_pixels(src);
    if (max_width < 1 || max_height < 1) throw std::invalid_argument("thumbnail size must be >= 1");
    if (src.width() <= max_width && src.height() <= max_height) return src.copy();
    int nw = 0, nh = 0;
    fit_size(src.width(), src.height(), max_width, max_height, nw, nh);
    return resize_to(nw, nh);
}

}  // namespace

image image::thumbnail(int max_width, int max_height, const resizer* r) const {
    return fit_into(*this, max_width, max_height, [&](int w, int h) { return resize(w, h, r); });
}

image image::thumbnail(int max_width, int max_height, resize_filter filter) const {
    return fit_into(*this, max_width, max_height, [&](int w, int h) { return resize(w, h, filter); });
}

image image::thumbnail(int max_width, int max_height, std::string_view filter_name) const {
    return fit_into(*this, max_width, max_height, [&](int w, int h) { return resize(w, h, filter_name); });
}

// ------------------------------------------------------------------ channels

image image::pad(int left, int top, int right, int bottom, std::array<std::uint8_t, 4> fill) && {
    if (left == 0 && top == 0 && right == 0 && bottom == 0) {
        need_pixels(*this);
        return std::move(*this);
    }
    return std::as_const(*this).pad(left, top, right, bottom, fill);
}

image image::convert(pixel_format target) const& {
    need_pixels(*this);
    const int channels = channel_count(target);
    if (channels == channels_) return copy();
    image out = allocate(width_, height_, channels);
    pick_convert(channels_, channels, detail::current_backend())(data(), out.data(),
                                                         std::size_t(width_) * std::size_t(height_));
    return out;
}

image image::convert(pixel_format target) && {
    need_pixels(*this);
    if (channel_count(target) == channels_) return std::move(*this);
    return std::as_const(*this).convert(target);
}

std::vector<image> image::split() const {
    need_pixels(*this);
    const std::size_t n = std::size_t(width_) * std::size_t(height_), c = std::size_t(channels_);
    std::vector<image> out;
    out.reserve(c);
    for (std::size_t k = 0; k < c; ++k) {
        image plane = allocate(width_, height_, 1);
        const std::uint8_t* s = data() + k;
        std::uint8_t* d = plane.data();
        for (std::size_t i = 0; i < n; ++i, s += c) d[i] = *s;
        out.push_back(std::move(plane));
    }
    return out;
}

image image::merge(const std::vector<const image*>& channels) {
    const std::size_t c = channels.size();
    if (c < 1 || c > 4) throw std::invalid_argument("merge needs 1 to 4 channel images");
    for (const image* p : channels) {
        if (!p || p->empty()) throw std::invalid_argument("merge: empty image");
        if (p->channels() != 1) throw std::invalid_argument("merge needs single-channel images");
        if (p->width() != channels[0]->width() || p->height() != channels[0]->height())
            throw std::invalid_argument("merge needs images of the same size");
    }
    image out = allocate(channels[0]->width(), channels[0]->height(), int(c));
    const std::size_t n = std::size_t(out.width()) * std::size_t(out.height());
    for (std::size_t k = 0; k < c; ++k) {
        const std::uint8_t* s = channels[k]->data();
        std::uint8_t* d = out.data() + k;
        for (std::size_t i = 0; i < n; ++i, d += c) *d = s[i];
    }
    return out;
}

image image::merge(const std::vector<image>& channels) {
    std::vector<const image*> ptrs;
    ptrs.reserve(channels.size());
    for (const image& i : channels) ptrs.push_back(&i);
    return merge(ptrs);
}

// --------------------------------------------------------------------- alpha

image& image::blend(const image& overlay, int x, int y, blend_mode mode, float opacity, composite_op op) & {
    need_pixels(*this);
    need_pixels(overlay);
    if (!(opacity >= 0.0f && opacity <= 1.0f)) throw std::invalid_argument("opacity must be in 0..1");
    // The part of the overlay that lands inside this image.
    const std::int64_t x0 = std::max<std::int64_t>(0, x), y0 = std::max<std::int64_t>(0, y);
    const std::int64_t x1 = std::min<std::int64_t>(width_, std::int64_t(x) + overlay.width());
    const std::int64_t y1 = std::min<std::int64_t>(height_, std::int64_t(y) + overlay.height());
    if (x0 >= x1 || y0 >= y1) return *this;

    const int dc = channels_, sc = overlay.channels();
    const std::size_t n = std::size_t(x1 - x0);
    // The common case (the "over" operator at full opacity) has integer kernels; anything else
    // goes through the general floating-point row.
    const bool plain = mode == blend_mode::normal && opacity == 1.0f && op == composite_op::source_over;
    // An overlay without alpha is opaque: its rows replace the destination's (converted to
    // this image's channel count); one with alpha is blended.
    const bool mixes = sc == 2 || sc == 4;
    const row_fn fn = !plain ? nullptr
                      : mixes ? pick_composite(sc, dc, detail::current_backend())
                              : (sc == dc ? nullptr : pick_convert(sc, dc, detail::current_backend()));
    for (std::int64_t py = y0; py < y1; ++py) {
        std::uint8_t* d = data() + std::size_t(py) * stride() + std::size_t(x0) * std::size_t(dc);
        const std::uint8_t* s = overlay.data() + std::size_t(py - y) * overlay.stride() +
                                std::size_t(x0 - x) * std::size_t(sc);
        if (!plain)
            detail::blend_row(s, sc, d, dc, n, mode, opacity, op);
        else if (fn)
            fn(s, d, n);
        else
            std::memcpy(d, s, n * std::size_t(dc));
    }
    return *this;
}

image&& image::blend(const image& overlay, int x, int y, blend_mode mode, float opacity, composite_op op) && {
    blend(overlay, x, y, mode, opacity, op);
    return std::move(*this);
}

image image::flatten(std::array<std::uint8_t, 3> background) && {
    need_pixels(*this);
    if (channels_ == 1 || channels_ == 3) return std::move(*this);
    return std::as_const(*this).flatten(background);
}

image image::flatten(std::array<std::uint8_t, 3> background) const& {
    need_pixels(*this);
    if (channels_ == 1 || channels_ == 3) return copy();
    const int dc = channels_ - 1;
    image base = allocate(width_, height_, dc);
    const std::uint8_t px[3] = {dc == 1 ? luma(background[0], background[1], background[2]) : background[0],
                                background[1], background[2]};
    fill_run(base.data(), std::size_t(width_) * std::size_t(height_), px, dc);
    return std::move(base).blend(*this);
}

// gray + alpha: one colour channel per pixel, so the same channel arithmetic as the four-channel kernels
// (no packed-word trick and no backend dispatch: it is the less common format).
namespace {
template <bool Inverse>
image premultiply_gray_alpha(const image& in) {
    image out = allocate(in.width(), in.height(), 2);
    for (int y = 0; y < in.height(); ++y) {
        const std::uint8_t* s = in.data() + std::size_t(y) * in.stride();
        std::uint8_t* d = out.data() + std::size_t(y) * out.stride();
        for (int x = 0; x < in.width(); ++x, s += 2, d += 2) {
            d[0] = std::uint8_t(Inverse ? detail::unpremultiply_channel(s[0], s[1]) : detail::premultiply_channel(s[0], s[1]));
            d[1] = s[1];
        }
    }
    return out;
}
}  // namespace

image image::premultiplied() const {
    need_pixels(*this);
    if (channels_ == 2) return premultiply_gray_alpha<false>(*this);
    if (channels_ != 4) return copy();  // no alpha: nothing to multiply
    image out = allocate(width_, height_, 4);
    premultiply_rows(detail::premultiply_kind::to_rgba, out.data(), out.stride(), data(), stride(), width_, height_);
    return out;
}

image image::unpremultiplied() const {
    need_pixels(*this);
    if (channels_ == 2) return premultiply_gray_alpha<true>(*this);
    if (channels_ != 4) return copy();
    image out = allocate(width_, height_, 4);
    premultiply_rows(detail::premultiply_kind::from_rgba, out.data(), out.stride(), data(), stride(), width_, height_);
    return out;
}

void rgba_to_premultiplied_argb(std::uint8_t* dst, std::size_t dst_stride, const std::uint8_t* src,
                                std::size_t src_stride, int width, int height) noexcept {
    premultiply_rows(detail::premultiply_kind::to_argb, dst, dst_stride, src, src_stride, width, height);
}

void premultiplied_argb_to_rgba(std::uint8_t* dst, std::size_t dst_stride, const std::uint8_t* src,
                                std::size_t src_stride, int width, int height) noexcept {
    premultiply_rows(detail::premultiply_kind::from_argb, dst, dst_stride, src, src_stride, width, height);
}

// ------------------------------------------------------- channel order, and memory with a stride

void permute_channels(std::uint8_t* dst, std::size_t dst_stride, const std::uint8_t* src, std::size_t src_stride,
                      int width, int height, int src_channels, const int* order, int dst_channels) {
    if (src_channels < 1 || src_channels > 4 || dst_channels < 1 || dst_channels > 4)
        throw std::invalid_argument("permute_channels: the channel counts must be 1..4");
    if (!order) throw std::invalid_argument("permute_channels: order is null");
    detail::permute_spec spec;
    spec.sc = src_channels;
    spec.dc = dst_channels;
    for (int k = 0; k < dst_channels; ++k) {
        if (order[k] < 0 || order[k] >= src_channels)
            throw std::invalid_argument("permute_channels: an entry of order is outside 0..src_channels-1");
        spec.order[k] = std::uint8_t(order[k]);
    }
    if (width <= 0 || height <= 0) return;
    if (!dst || !src) throw std::invalid_argument("permute_channels: dst and src must not be null");
    const std::size_t w = std::size_t(width), h = std::size_t(height);
    const std::size_t src_row = w * std::size_t(src_channels), dst_row = w * std::size_t(dst_channels);
    if (src_stride < src_row || dst_stride < dst_row)
        throw std::invalid_argument("permute_channels: a stride is smaller than a row of pixels");
    const detail::permute_fn fn = pick_permute(spec, detail::current_backend());
    if (src_stride == src_row && dst_stride == dst_row) {
        fn(src, dst, w * h, spec);
        return;
    }
    for (std::size_t y = 0; y < h; ++y) fn(src + y * src_stride, dst + y * dst_stride, w, spec);
}

image image::permute(const int* order, int count) const {
    need_pixels(*this);
    if (!order || count < 1 || count > 4) throw std::invalid_argument("permute: order needs 1 to 4 entries");
    image out = allocate(width_, height_, count);
    permute_channels(out.data(), out.stride(), data(), stride(), width_, height_, channels_, order, count);
    return out;
}

image image::swap_red_blue() const {
    need_pixels(*this);
    switch (channels_) {
        case 3: return permute({2, 1, 0});
        case 4: return permute({2, 1, 0, 3});
        default: return copy();  // gray and gray_alpha have no red and no blue
    }
}

image image::from_pixels(int width, int height, pixel_format format, const std::uint8_t* data, std::size_t stride) {
    const int channels = channel_count(format);
    if (width < 1 || height < 1) throw std::invalid_argument("from_pixels: width and height must be >= 1");
    if (!data) throw std::invalid_argument("from_pixels: data must not be null");
    const std::size_t row = std::size_t(width) * std::size_t(channels);
    if (stride == 0) stride = row;
    if (stride < row) throw std::invalid_argument("from_pixels: stride is smaller than a row of pixels");
    image out = allocate(width, height, channels);
    if (stride == row) {
        std::memcpy(out.data(), data, row * std::size_t(height));
    } else {
        for (int y = 0; y < height; ++y) std::memcpy(out.row(y), data + std::size_t(y) * stride, row);
    }
    return out;
}

void image::copy_to(std::uint8_t* dst, std::size_t stride) const {
    need_pixels(*this);
    if (!dst) throw std::invalid_argument("copy_to: dst must not be null");
    const std::size_t row = this->stride();
    if (stride == 0) stride = row;
    if (stride < row) throw std::invalid_argument("copy_to: stride is smaller than a row of pixels");
    if (stride == row) {
        std::memcpy(dst, data(), row * std::size_t(height_));
        return;
    }
    for (int y = 0; y < height_; ++y) std::memcpy(dst + std::size_t(y) * stride, this->row(y), row);
}

// ------------------------------------------------------- premultiplied_image

namespace {

// The bytes of `height` rows `stride` apart that end with a row of `4 * width` bytes, or throws.
std::size_t premultiplied_bytes(int width, int height, std::size_t stride) {
    if (width < 1 || height < 1) throw std::invalid_argument("width and height must be >= 1");
    const std::uint64_t row = 4 * std::uint64_t(width);
    if (stride < row || stride % 4 != 0) throw std::invalid_argument("stride must be at least 4 * width and a multiple of 4");
    const std::uint64_t max = std::numeric_limits<std::size_t>::max();
    if (std::uint64_t(height) - 1 > (max - row) / stride) throw std::invalid_argument("image too large");
    return static_cast<std::size_t>((std::uint64_t(height) - 1) * stride + row);
}

}  // namespace

premultiplied_image::premultiplied_image(int width, int height) : detail::image_base(width, height) {
    const std::size_t stride = 4 * std::size_t(std::max(width, 0));
    const std::size_t n = premultiplied_bytes(width, height, stride);
    stride_ = stride;
    data_ = std::shared_ptr<std::uint8_t>(new std::uint8_t[n](), std::default_delete<std::uint8_t[]>());
}

premultiplied_image premultiplied_image::wrap(int width, int height, std::uint8_t* data, std::size_t stride,
                                              std::shared_ptr<void> keep_alive) {
    premultiplied_bytes(width, height, stride);  // validates the dimensions and the stride
    if (!data) throw std::invalid_argument("wrap needs a non-null pointer");
    if (reinterpret_cast<std::uintptr_t>(data) % 4 != 0) throw std::invalid_argument("wrap needs a pointer aligned to 4 bytes");
    premultiplied_image img;
    img.width_ = width;
    img.height_ = height;
    img.stride_ = stride;
    img.data_ = std::shared_ptr<std::uint8_t>(keep_alive, data);  // aliasing: keeps `keep_alive`
    return img;
}

premultiplied_image::premultiplied_image(premultiplied_image&& o) noexcept
    : detail::image_base(std::move(o)), stride_(std::exchange(o.stride_, 0)) {}

premultiplied_image& premultiplied_image::operator=(premultiplied_image&& o) noexcept {
    if (this != &o) {
        detail::image_base::operator=(std::move(o));
        stride_ = std::exchange(o.stride_, 0);
    }
    return *this;
}

premultiplied_image premultiplied_image::from_image(const image& straight) {
    if (straight.empty()) return premultiplied_image();
    // Anything but RGBA is taken as RGBA first (no alpha: opaque).
    std::optional<image> rgba;
    if (straight.format() != pixel_format::rgba) rgba = straight.convert(pixel_format::rgba);
    const image& src = rgba ? *rgba : straight;
    premultiplied_image out(src.width(), src.height());
    rgba_to_premultiplied_argb(out.data(), out.stride_, src.data(), src.stride(), src.width(), src.height());
    return out;
}

premultiplied_image premultiplied_image::copy() const {
    if (empty()) return premultiplied_image();
    premultiplied_image out(width_, height_);
    const std::size_t row = 4 * std::size_t(width_);
    for (int y = 0; y < height_; ++y)
        std::memcpy(out.data() + std::size_t(y) * out.stride_, data() + std::size_t(y) * stride_, row);
    return out;
}

image premultiplied_image::to_image() const {
    if (empty()) return image();
    image out(width_, height_, pixel_format::rgba);
    premultiplied_argb_to_rgba(out.data(), out.stride(), data(), stride_, width_, height_);
    return out;
}

void premultiplied_image::fill(const color& c) {
    if (empty()) return;
    const std::uint8_t rgba[4] = {c.r(), c.g(), c.b(), c.a()};
    std::uint32_t pixel = 0;
    rgba_to_premultiplied_argb(reinterpret_cast<std::uint8_t*>(&pixel), sizeof pixel, rgba, sizeof rgba, 1, 1);
    for (int y = 0; y < height_; ++y)
        std::fill_n(reinterpret_cast<std::uint32_t*>(data() + std::size_t(y) * stride_), std::size_t(width_), pixel);
}

image premultiplied_image::into_image() && {
    premultiplied_image self(std::move(*this));  // *this is empty from here on, whatever happens
    if (self.empty()) return image();
    // Ours to convert in place: allocated by the constructor (its deleter is the one that frees an array of bytes), not shared,
    // and packed. A wrap()ped buffer may be read through its owner's other handles, so that one is copied.
    const bool owned = self.data_.use_count() == 1 && std::get_deleter<std::default_delete<std::uint8_t[]>>(self.data_) != nullptr;
    if (!owned || self.stride_ != 4 * std::size_t(self.width_)) return self.to_image();
    premultiplied_argb_to_rgba(self.data(), self.stride_, self.data(), self.stride_, self.width_, self.height_);
    return image::wrap(self.width_, self.height_, pixel_format::rgba, self.data(), std::shared_ptr<void>(self.data_));
}

}  // namespace stb
