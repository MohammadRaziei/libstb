#include "stb/denoise.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "stb/parallel.hpp"
#include "stb/pixel_range.hpp"

namespace stb {
namespace {

using utils::parallel_for;

constexpr int B = 8;                // side of a block
constexpr int BB = B * B;           // values of a block
constexpr int step = 4;             // distance between two reference blocks
constexpr int search = 12;          // a reference block looks at the blocks up to this many pixels away (25 x 25 positions)
constexpr int max_group = 16;       // blocks in a stack (a power of two)
constexpr float lambda_3d = 2.7f;   // the coefficients under lambda_3d * sigma are cleared
constexpr float match_sigma2 = 3.0f;  // a block joins a stack if its mean squared difference to the reference is under this * sigma^2
constexpr int band_refs = 16;       // rows of reference blocks in a band; fixed, so that the thread count never changes the result

// A floor of what one core does per reference block: a block matched against 625 positions, then stacks of up to 16 blocks
// transformed, cleared and put back, per colour channel (stb/parallel.hpp). Not measured on every machine: low on purpose.
constexpr double ref_ns = 20000.0;

struct tables {
    float dct[B][B];    // the orthonormal DCT-II
    float kaiser[BB];   // the window of the aggregation
    tables() {
        const double pi = 3.14159265358979323846;
        for (int u = 0; u < B; ++u)
            for (int x = 0; x < B; ++x)
                dct[u][x] = float(std::sqrt((u == 0 ? 1.0 : 2.0) / B) * std::cos((2 * x + 1) * u * pi / (2.0 * B)));
        const auto i0 = [](double v) {  // the modified Bessel function of the first kind, order 0
            double sum = 1, term = 1;
            for (int k = 1; k < 40; ++k) {
                term *= (v / (2.0 * k)) * (v / (2.0 * k));
                sum += term;
            }
            return sum;
        };
        double w1[B];
        for (int n = 0; n < B; ++n) {
            const double r = 2.0 * n / (B - 1) - 1.0;
            w1[n] = i0(2.0 * std::sqrt(1.0 - r * r)) / i0(2.0);
        }
        for (int j = 0; j < B; ++j)
            for (int i = 0; i < B; ++i) kaiser[j * B + i] = float(w1[j] * w1[i]);
    }
};
const tables& tab() {
    static const tables t;
    return t;
}

// out = C in C^T (the 2-D DCT of an 8 x 8 block), and its inverse C^T in C.
void dct8x8(const float* in, float* out) {
    const auto& C = tab().dct;
    float t[BB];
    for (int y = 0; y < B; ++y)
        for (int u = 0; u < B; ++u) {
            float s = 0;
            for (int x = 0; x < B; ++x) s += C[u][x] * in[y * B + x];
            t[y * B + u] = s;
        }
    for (int v = 0; v < B; ++v)
        for (int u = 0; u < B; ++u) {
            float s = 0;
            for (int y = 0; y < B; ++y) s += C[v][y] * t[y * B + u];
            out[v * B + u] = s;
        }
}
void idct8x8(const float* in, float* out) {
    const auto& C = tab().dct;
    float t[BB];
    for (int v = 0; v < B; ++v)
        for (int u = 0; u < B; ++u) {
            float s = 0;
            for (int y = 0; y < B; ++y) s += C[y][v] * in[y * B + u];
            t[v * B + u] = s;
        }
    for (int y = 0; y < B; ++y)
        for (int x = 0; x < B; ++x) {
            float s = 0;
            for (int u = 0; u < B; ++u) s += C[u][x] * t[y * B + u];
            out[y * B + x] = s;
        }
}

// The orthonormal Haar transform across the k blocks of a stack (k a power of two), for every one of the 64 coefficients.
constexpr float inv_sqrt2 = 0.70710678118654752f;
void haar_forward(float* g, int k) {
    float t[max_group * BB];
    for (int len = k; len > 1; len /= 2) {
        const int half = len / 2;
        for (int j = 0; j < half; ++j)
            for (int i = 0; i < BB; ++i) {
                const float a = g[2 * j * BB + i], b = g[(2 * j + 1) * BB + i];
                t[j * BB + i] = (a + b) * inv_sqrt2;
                t[(half + j) * BB + i] = (a - b) * inv_sqrt2;
            }
        std::copy(t, t + len * BB, g);
    }
}
void haar_inverse(float* g, int k) {
    float t[max_group * BB];
    for (int len = 2; len <= k; len *= 2) {
        const int half = len / 2;
        for (int j = 0; j < half; ++j)
            for (int i = 0; i < BB; ++i) {
                const float s = g[j * BB + i], d = g[(half + j) * BB + i];
                t[2 * j * BB + i] = (s + d) * inv_sqrt2;
                t[(2 * j + 1) * BB + i] = (s - d) * inv_sqrt2;
            }
        std::copy(t, t + len * BB, g);
    }
}

// The positions of the reference blocks along one axis of `n` pixels: every `step`, and the last block that fits.
std::vector<int> positions(int n) {
    std::vector<int> p;
    for (int v = 0; v + B <= n; v += step) p.push_back(v);
    if (p.back() != n - B) p.push_back(n - B);
    return p;
}

// What one band of reference rows adds up to, for the rows [r0, r1) of the picture (the rows its blocks can reach: about
// 1.5 times the picture's worth of memory over all the bands. ponytail: merge only the strips where two bands overlap if
// that ever matters).
struct band {
    int r0 = 0, r1 = 0;
    std::vector<std::vector<float>> num, den;  // per colour channel: (r1 - r0) * w values
};

struct candidate {
    float d;
    int x, y;
    bool operator<(const candidate& o) const { return d != o.d ? d < o.d : y != o.y ? y < o.y : x < o.x; }
};

void run_band(const std::vector<std::vector<float>>& P, int w, int h, int colour, float sigma, const std::vector<int>& xs,
              const std::vector<int>& ys, std::size_t first, std::size_t last, band& out) {
    const auto& kaiser = tab().kaiser;
    // the stacks of these reference blocks reach `search` rows further up and down
    out.r0 = std::max(0, ys[first] - search);
    out.r1 = std::min(h, ys[last - 1] + search + B);
    const std::size_t rows = std::size_t(out.r1 - out.r0);
    out.num.assign(std::size_t(colour), std::vector<float>(rows * std::size_t(w), 0.0f));
    out.den.assign(std::size_t(colour), std::vector<float>(rows * std::size_t(w), 0.0f));

    const float limit = match_sigma2 * sigma * sigma * float(BB);  // the sum of squared differences that is still a match
    const float thr = lambda_3d * sigma;
    std::vector<candidate> cand;
    cand.reserve(std::size_t(2 * search + 1) * std::size_t(2 * search + 1));
    std::vector<float> g(std::size_t(max_group) * BB);
    std::vector<float> tmp(std::size_t{BB});
    const float* ref = P[0].data();

    for (std::size_t iy = first; iy < last; ++iy)
        for (const int x : xs) {
            const int y = ys[iy];
            cand.clear();
            const int x0 = std::max(0, x - search), x1 = std::min(w - B, x + search);
            const int y0 = std::max(0, y - search), y1 = std::min(h - B, y + search);
            for (int cy = y0; cy <= y1; ++cy)
                for (int cx = x0; cx <= x1; ++cx) {
                    float d = 0;
                    for (int j = 0; j < B && d <= limit; ++j) {
                        const float* a = ref + std::size_t(y + j) * std::size_t(w) + std::size_t(x);
                        const float* b = ref + std::size_t(cy + j) * std::size_t(w) + std::size_t(cx);
                        for (int i = 0; i < B; ++i) {
                            const float e = a[i] - b[i];
                            d += e * e;
                        }
                    }
                    // the reference block comes first whatever ties there are: it is the one every pixel is sure to be covered by
                    if (d <= limit) cand.push_back({cx == x && cy == y ? -1.0f : d, cx, cy});
                }
            // the reference block is in the list (its distance is 0, and it sorts first), so the stack is never empty
            const std::size_t keep = std::min<std::size_t>(cand.size(), max_group);
            std::partial_sort(cand.begin(), cand.begin() + std::ptrdiff_t(keep), cand.end());
            int k = 1;
            while (std::size_t(k) * 2 <= keep) k *= 2;

            for (int ch = 0; ch < colour; ++ch) {
                const float* plane = P[std::size_t(ch)].data();
                for (int m = 0; m < k; ++m) {
                    for (int j = 0; j < B; ++j)
                        std::copy_n(plane + std::size_t(cand[std::size_t(m)].y + j) * std::size_t(w) + std::size_t(cand[std::size_t(m)].x), B,
                                    tmp.data() + j * B);
                    dct8x8(tmp.data(), g.data() + std::size_t(m) * BB);
                }
                haar_forward(g.data(), k);
                int kept = 0;
                for (int i = 0; i < k * BB; ++i) {
                    if (std::fabs(g[std::size_t(i)]) > thr) ++kept;
                    else g[std::size_t(i)] = 0.0f;
                }
                haar_inverse(g.data(), k);
                const float wgt = 1.0f / float(std::max(1, kept));
                auto& num = out.num[std::size_t(ch)];
                auto& den = out.den[std::size_t(ch)];
                for (int m = 0; m < k; ++m) {
                    idct8x8(g.data() + std::size_t(m) * BB, tmp.data());
                    for (int j = 0; j < B; ++j) {
                        const std::size_t at = std::size_t(cand[std::size_t(m)].y + j - out.r0) * std::size_t(w) + std::size_t(cand[std::size_t(m)].x);
                        for (int i = 0; i < B; ++i) {
                            const float wk = wgt * kaiser[j * B + i];
                            num[at + std::size_t(i)] += wk * tmp[std::size_t(j * B + i)];
                            den[at + std::size_t(i)] += wk;
                        }
                    }
                }
            }
        }
}

template <class T>
detail::filter_out_t<T> make_out(int w, int h, int c) {
    if constexpr (std::is_same_v<T, std::uint8_t>) return image8u(w, h, pixel_format_from_channels(c));
    else return mat<T>(w, h, c);
}

}  // namespace

template <class T>
detail::filter_out_t<T> detail::bm3d_mat(const mat<T>& src, float sigma) {
    using px_range = pixel_range<T>;
    if (!(sigma > 0.0f) || !std::isfinite(sigma)) throw std::invalid_argument("sigma must be a positive finite number");
    if (src.empty()) return detail::filter_out_t<T>();
    const int w = src.width(), h = src.height(), c = src.channels();
    if (c > 4) throw std::invalid_argument("expected an image of 1 to 4 channels (gray, gray + alpha, RGB, RGBA)");
    if (w < B || h < B) throw std::invalid_argument("the picture must be at least 8 x 8");
    const int colour = (c == 2 || c == 4) ? c - 1 : c;
    const float maxv = float(px_range::max);
    const std::size_t n = std::size_t(w) * std::size_t(h);

    // the colour channels as floats in 0..1, and for colour in an orthonormal opponent space (noise keeps its sigma)
    std::vector<std::vector<float>> P(std::size_t(colour), std::vector<float>(n, 0.0f));
    parallel_for(std::size_t(h), double(w) * 2.0, [&](std::size_t b, std::size_t e) {
        constexpr float s3 = 0.57735026918962576f, s2 = 0.70710678118654752f, s6 = 0.40824829046386302f;
        for (std::size_t y = b; y < e; ++y) {
            const T* row = src.row(int(y));
            for (int x = 0; x < w; ++x) {
                const std::size_t at = y * std::size_t(w) + std::size_t(x);
                float v[3];
                for (int k = 0; k < colour; ++k) v[k] = float(row[std::size_t(x) * std::size_t(c) + std::size_t(k)]) / maxv;
                if (colour == 3) {
                    P[0][at] = (v[0] + v[1] + v[2]) * s3;
                    P[1][at] = (v[0] - v[2]) * s2;
                    P[2][at] = (v[0] - 2.0f * v[1] + v[2]) * s6;
                } else {
                    P[0][at] = v[0];
                }
            }
        }
    });

    const std::vector<int> xs = positions(w), ys = positions(h);
    const std::size_t nbands = (ys.size() + band_refs - 1) / band_refs;
    std::vector<band> bands(nbands);
    parallel_for(nbands, double(band_refs) * double(xs.size()) * double(colour) * ref_ns, [&](std::size_t b, std::size_t e) {
        for (std::size_t i = b; i < e; ++i)
            run_band(P, w, h, colour, sigma, xs, ys, i * band_refs, std::min(ys.size(), (i + 1) * band_refs), bands[i]);
    });

    // for every row, the bands that touch it (always the same ones, in the same order)
    std::vector<int> lo(std::size_t(h), -1), hi(std::size_t(h), -1);
    for (std::size_t b = 0; b < nbands; ++b)
        for (int y = bands[b].r0; y < bands[b].r1; ++y) {
            if (lo[std::size_t(y)] < 0) lo[std::size_t(y)] = int(b);
            hi[std::size_t(y)] = int(b);
        }

    detail::filter_out_t<T> out = make_out<T>(w, h, c);
    parallel_for(std::size_t(h), double(w) * double(colour) * 10.0, [&](std::size_t b, std::size_t e) {
        constexpr float s3 = 0.57735026918962576f, s2 = 0.70710678118654752f, s6 = 0.40824829046386302f;
        for (std::size_t y = b; y < e; ++y) {
            const T* in = src.row(int(y));
            T* o = out.row(int(y));
            for (int x = 0; x < w; ++x) {
                float est[3];
                for (int k = 0; k < colour; ++k) {
                    float num = 0, den = 0;
                    for (int bi = lo[y]; bi <= hi[y]; ++bi) {
                        const std::size_t at = std::size_t(int(y) - bands[std::size_t(bi)].r0) * std::size_t(w) + std::size_t(x);
                        num += bands[std::size_t(bi)].num[std::size_t(k)][at];
                        den += bands[std::size_t(bi)].den[std::size_t(k)][at];
                    }
                    est[k] = num / den;  // every pixel is covered by a block, and a window value is never 0
                }
                float v[3];
                if (colour == 3) {
                    v[0] = est[0] * s3 + est[1] * s2 + est[2] * s6;
                    v[1] = est[0] * s3 - est[2] * 2.0f * s6;
                    v[2] = est[0] * s3 - est[1] * s2 + est[2] * s6;
                } else {
                    v[0] = est[0];
                }
                T* px = o + std::size_t(x) * std::size_t(c);
                for (int k = 0; k < colour; ++k) px[k] = px_range::store(v[k] * maxv);
                for (int k = colour; k < c; ++k) px[k] = in[std::size_t(x) * std::size_t(c) + std::size_t(k)];  // alpha
            }
        }
    });
    return out;
}

#define STB_INSTANTIATE_BM3D(T) template STB_API detail::filter_out_t<T> detail::bm3d_mat<T>(const mat<T>&, float);
STB_INSTANTIATE_BM3D(std::uint8_t)
STB_INSTANTIATE_BM3D(std::uint16_t)
STB_INSTANTIATE_BM3D(std::uint32_t)
STB_INSTANTIATE_BM3D(float)
STB_INSTANTIATE_BM3D(double)
#undef STB_INSTANTIATE_BM3D

}  // namespace stb
