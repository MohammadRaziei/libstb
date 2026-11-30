// The reductions of a mat (sum, mean, min, max, norms) and its comparisons (equal, allclose, diff_inf), written once for every element type.
//
// Every one of them gives the same bits for any number of threads: the values are cut in blocks of a fixed size, each block is reduced in order,
// and the blocks are combined in order (an integer sum is exact whatever the order). No fused multiply-add is allowed here (see CMakeLists.txt).
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

#include "stb/mat.hpp"
#include "stb/parallel.hpp"

namespace stb {
namespace {

using utils::parallel_for;

constexpr std::size_t block_values = std::size_t(1) << 14;  // the values of one partial result
constexpr double reduce_ns = 0.4;                          // one value of a sum, a floor (see stb/parallel.hpp)

template <class T>
inline bool is_nan_value(T v) noexcept {
    if constexpr (std::is_floating_point_v<T>) return v != v;
    else return false;
}

// The partial result of every block of the values, in order. fn(first, count) reduces one block.
template <class P, class T, class Fn>
std::vector<P> block_partials(const mat<T>& m, Fn fn) {
    const std::size_t n = m.size();
    const std::size_t blocks = (n + block_values - 1) / block_values;
    std::vector<P> part(blocks);
    const T* d = m.data();
    parallel_for(blocks, double(block_values) * reduce_ns, [&](std::size_t b0, std::size_t b1) {
        for (std::size_t b = b0; b < b1; ++b) {
            const std::size_t off = b * block_values;
            part[b] = fn(d + off, std::min(block_values, n - off));
        }
    });
    return part;
}

void need_values(bool empty, const char* what) {
    if (empty) throw std::invalid_argument(std::string(what) + " of an empty mat");
}

template <class T>
std::uint64_t magnitude_of(T v) noexcept {  // |v| of an integer type, also for the smallest signed value
    if constexpr (std::is_signed_v<T>) return v < 0 ? std::uint64_t(0) - std::uint64_t(std::int64_t(v)) : std::uint64_t(v);
    else return std::uint64_t(v);
}

// ---- the largest or smallest value, NaNs ignored: a NaN only when every value is NaN
template <class T, bool Max, class Get>
double extreme_of(const mat<T>& m, Get get) {
    using P = double;
    const std::vector<P> part = block_partials<P>(m, [&](const T* d, std::size_t n) {
        P best = std::numeric_limits<P>::quiet_NaN();
        for (std::size_t i = 0; i < n; ++i) {
            if (is_nan_value(d[i])) continue;
            const P v = get(d[i]);
            if (best != best || (Max ? v > best : v < best)) best = v;
        }
        return best;
    });
    P best = std::numeric_limits<P>::quiet_NaN();
    for (P v : part)
        if (v == v && (best != best || (Max ? v > best : v < best))) best = v;
    return best;
}

// ---- the matrix norms of one channel
// The sums of |v| (or of v * v) along the columns (by_column) or the rows of a channel, one number each: a column sum is made by one thread, in row order.
template <class T>
std::vector<double> abs_sums(const mat<T>& m, int k, bool by_column, bool squares) {
    const int w = m.width(), h = m.height(), c = m.channels();
    const auto term = [squares](double v) { return squares ? v * v : std::fabs(v); };
    if (by_column) {
        std::vector<double> sum(std::size_t(w), 0.0);
        parallel_for(std::size_t(w), double(h) * reduce_ns, [&](std::size_t x0, std::size_t x1) {
            for (int y = 0; y < h; ++y) {
                const T* row = m.row(y);
                for (std::size_t x = x0; x < x1; ++x) sum[x] += term(double(row[x * std::size_t(c) + std::size_t(k)]));
            }
        });
        return sum;
    }
    std::vector<double> sum(std::size_t(h), 0.0);
    parallel_for(std::size_t(h), double(w) * reduce_ns, [&](std::size_t y0, std::size_t y1) {
        for (std::size_t y = y0; y < y1; ++y) {
            const T* row = m.row(int(y));
            double acc = 0.0;
            for (int x = 0; x < w; ++x) acc += term(double(row[std::size_t(x) * std::size_t(c) + std::size_t(k)]));
            sum[y] = acc;
        }
    });
    return sum;
}

// All the singular values of one channel, the largest first: the one-sided Jacobi (Hestenes) method on the smaller side.
template <class T>
std::vector<double> jacobi_singular_values(const mat<T>& m, int k) {
    const int w = m.width(), h = m.height(), c = m.channels();
    const bool tall = h >= w;
    const std::size_t rows = std::size_t(tall ? h : w), cols = std::size_t(tall ? w : h);
    std::vector<double> a(rows * cols);  // column-major: column j is a[j * rows ..]
    for (int y = 0; y < h; ++y) {
        const T* row = m.row(y);
        for (int x = 0; x < w; ++x) {
            const double v = double(row[std::size_t(x) * std::size_t(c) + std::size_t(k)]);
            if (tall) a[std::size_t(x) * rows + std::size_t(y)] = v;
            else a[std::size_t(y) * rows + std::size_t(x)] = v;
        }
    }
    constexpr double eps = 1.0e-15;
    for (int sweep = 0; sweep < 60; ++sweep) {
        bool rotated = false;
        for (std::size_t p = 0; p + 1 < cols; ++p) {
            for (std::size_t q = p + 1; q < cols; ++q) {
                double alpha = 0.0, beta = 0.0, gamma = 0.0;
                double* cp = a.data() + p * rows;
                double* cq = a.data() + q * rows;
                for (std::size_t i = 0; i < rows; ++i) {
                    alpha += cp[i] * cp[i];
                    beta += cq[i] * cq[i];
                    gamma += cp[i] * cq[i];
                }
                if (gamma == 0.0 || std::fabs(gamma) <= eps * std::sqrt(alpha * beta)) continue;
                const double zeta = (beta - alpha) / (2.0 * gamma);
                const double t = (zeta >= 0.0 ? 1.0 : -1.0) / (std::fabs(zeta) + std::sqrt(1.0 + zeta * zeta));
                const double cs = 1.0 / std::sqrt(1.0 + t * t);
                const double sn = cs * t;
                for (std::size_t i = 0; i < rows; ++i) {
                    const double wp = cp[i], wq = cq[i];
                    cp[i] = cs * wp - sn * wq;
                    cq[i] = sn * wp + cs * wq;
                }
                rotated = true;
            }
        }
        if (!rotated) break;
    }
    std::vector<double> sv(cols);
    for (std::size_t j = 0; j < cols; ++j) {
        double acc = 0.0;
        for (std::size_t i = 0; i < rows; ++i) acc += a[j * rows + i] * a[j * rows + i];
        sv[j] = std::sqrt(acc);
    }
    std::sort(sv.begin(), sv.end(), [](double x, double y) { return x > y; });
    return sv;
}

// The largest singular value of one channel by power iteration on A^T A, from a fixed start (so the result is the same on every run).
template <class T>
double power_spectral_norm(const mat<T>& m, int k) {
    const int w = m.width(), h = m.height(), c = m.channels();
    std::vector<double> x(static_cast<std::size_t>(w)), y(static_cast<std::size_t>(h)), z(static_cast<std::size_t>(w));
    std::uint64_t state = 0x9E3779B97F4A7C15ull;  // splitmix64: a start that is not orthogonal to any structure of the matrix
    double norm = 0.0;
    for (double& v : x) {
        state += 0x9E3779B97F4A7C15ull;
        std::uint64_t r = state;
        r = (r ^ (r >> 30)) * 0xBF58476D1CE4E5B9ull;
        r = (r ^ (r >> 27)) * 0x94D049BB133111EBull;
        r ^= r >> 31;
        v = double(r >> 11) / double(std::uint64_t(1) << 53) - 0.5;
        norm += v * v;
    }
    norm = std::sqrt(norm);
    for (double& v : x) v /= norm;

    double sigma = 0.0;
    for (int it = 0; it < 2000; ++it) {
        parallel_for(std::size_t(h), double(w) * reduce_ns, [&](std::size_t y0, std::size_t y1) {  // y = A x
            for (std::size_t r = y0; r < y1; ++r) {
                const T* row = m.row(int(r));
                double acc = 0.0;
                for (int j = 0; j < w; ++j) acc += double(row[std::size_t(j) * std::size_t(c) + std::size_t(k)]) * x[std::size_t(j)];
                y[r] = acc;
            }
        });
        double ny = 0.0;
        for (double v : y) ny += v * v;
        ny = std::sqrt(ny);
        if (ny == 0.0) return 0.0;
        const double previous = sigma;
        sigma = ny;  // |A x| with |x| = 1
        parallel_for(std::size_t(w), double(h) * reduce_ns, [&](std::size_t x0, std::size_t x1) {  // z = A^T y
            for (std::size_t j = x0; j < x1; ++j) z[j] = 0.0;
            for (int r = 0; r < h; ++r) {
                const T* row = m.row(r);
                const double yr = y[std::size_t(r)];
                for (std::size_t j = x0; j < x1; ++j) z[j] += double(row[j * std::size_t(c) + std::size_t(k)]) * yr;
            }
        });
        double nz = 0.0;
        for (double v : z) nz += v * v;
        nz = std::sqrt(nz);
        if (nz == 0.0) return sigma;
        for (std::size_t j = 0; j < z.size(); ++j) x[j] = z[j] / nz;
        if (it > 0 && std::fabs(sigma - previous) <= 1.0e-13 * sigma) break;
    }
    return sigma;
}

template <class T>
void need_channel(const mat<T>& m, int channel) {
    if (m.empty()) throw std::invalid_argument("singular_values of an empty mat");
    if (channel < 0 || channel >= m.channels()) throw std::invalid_argument("channel is out of range");
}

template <class T>
void need_same_shape(const mat<T>& a, const mat<T>& b) {
    if (a.width() != b.width() || a.height() != b.height() || a.channels() != b.channels())
        throw std::invalid_argument("the mats must have the same width, height and channels");
}

}  // namespace

// ---------------------------------------------------------------------------------------------------- over all the values

template <class T>
detail::sum_t<T> detail::sum_mat(const mat<T>& m) {
    using S = detail::sum_t<T>;
    const std::vector<S> part = block_partials<S>(m, [](const T* d, std::size_t n) {
        S acc = 0;
        for (std::size_t i = 0; i < n; ++i) acc += S(d[i]);
        return acc;
    });
    S total = 0;
    for (S v : part) total += v;
    return total;
}

template <class T>
double detail::mean_mat(const mat<T>& m) {
    need_values(m.empty(), "the mean");
    return double(detail::sum_mat<T>(m)) / double(m.size());
}

template <class T>
T detail::min_mat(const mat<T>& m) {
    need_values(m.empty(), "the minimum");
    return T(extreme_of<T, false>(m, [](T v) { return double(v); }));
}

template <class T>
T detail::max_mat(const mat<T>& m) {
    need_values(m.empty(), "the maximum");
    return T(extreme_of<T, true>(m, [](T v) { return double(v); }));
}

template <class T>
detail::abs_sum_t<T> detail::abs_sum_mat(const mat<T>& m) {
    using S = detail::abs_sum_t<T>;
    const std::vector<S> part = block_partials<S>(m, [](const T* d, std::size_t n) {
        S acc = 0;
        for (std::size_t i = 0; i < n; ++i) {
            if constexpr (std::is_floating_point_v<T>) acc += std::fabs(d[i]);
            else acc += magnitude_of(d[i]);
        }
        return acc;
    });
    S total = 0;
    for (S v : part) total += v;
    return total;
}

template <class T>
double detail::abs_max_mat(const mat<T>& m) {
    if (m.empty()) return 0.0;
    return extreme_of<T, true>(m, [](T v) { return std::fabs(double(v)); });
}

template <class T>
double detail::norm_sq_mat(const mat<T>& m) {
    const std::vector<double> part = block_partials<double>(m, [](const T* d, std::size_t n) {
        double acc = 0.0;
        for (std::size_t i = 0; i < n; ++i) acc += double(d[i]) * double(d[i]);
        return acc;
    });
    double total = 0.0;
    for (double v : part) total += v;
    return total;
}

// ---------------------------------------------------------------------------------------------------- the matrix norms

template <class T>
std::vector<double> detail::singular_values_mat(const mat<T>& m, int channel) {
    need_channel(m, channel);
    return jacobi_singular_values(m, channel);
}

template <class T>
std::vector<double> detail::matrix_norm_mat(const mat<T>& m, matrix_norm which) {
    if (m.empty()) return {};
    const int c = m.channels();
    std::vector<double> out(static_cast<std::size_t>(c));
    for (int k = 0; k < c; ++k) {
        double value = 0.0;
        switch (which) {
            case matrix_norm::one:
            case matrix_norm::inf: {
                const std::vector<double> sums = abs_sums(m, k, which == matrix_norm::one, false);
                for (double v : sums) value = std::max(value, v);
                break;
            }
            case matrix_norm::fro: {
                const std::vector<double> sums = abs_sums(m, k, false, true);  // the sum of squares of each row, added in row order
                for (double v : sums) value += v;
                value = std::sqrt(value);
                break;
            }
            case matrix_norm::spectral:
                value = std::min(m.width(), m.height()) <= 32 ? jacobi_singular_values(m, k)[0] : power_spectral_norm(m, k);
                break;
            case matrix_norm::nuclear:
                for (double v : jacobi_singular_values(m, k)) value += v;
                break;
        }
        out[std::size_t(k)] = value;
    }
    return out;
}

// ---------------------------------------------------------------------------------------------------- comparison

template <class T>
bool detail::equal_mat(const mat<T>& a, const mat<T>& b) {
    if (a.empty() || b.empty()) return a.empty() && b.empty();
    if (a.width() != b.width() || a.height() != b.height() || a.channels() != b.channels()) return false;
    return std::equal(a.data(), a.data() + a.size(), b.data());
}

template <class T>
bool detail::allclose_mat(const mat<T>& a, const mat<T>& b, double atol, double rtol) {
    if (a.empty() || b.empty()) return a.empty() && b.empty();
    if (a.width() != b.width() || a.height() != b.height() || a.channels() != b.channels()) return false;
    const T* pa = a.data();
    const T* pb = b.data();
    for (std::size_t i = 0, n = a.size(); i < n; ++i) {
        const double x = double(pa[i]), y = double(pb[i]);
        if (x == y) continue;  // also two equal infinities
        if (!(std::fabs(x - y) <= atol + rtol * std::fabs(y))) return false;  // false for a NaN
    }
    return true;
}

template <class T>
double detail::diff_inf_mat(const mat<T>& a, const mat<T>& b) {
    need_same_shape(a, b);
    if (a.empty()) return 0.0;
    const T* pa = a.data();
    const T* pb = b.data();
    const std::size_t n = a.size();
    const std::size_t blocks = (n + block_values - 1) / block_values;
    std::vector<double> part(blocks);
    parallel_for(blocks, double(block_values) * reduce_ns, [&](std::size_t b0, std::size_t b1) {
        for (std::size_t blk = b0; blk < b1; ++blk) {
            const std::size_t off = blk * block_values, count = std::min(block_values, n - off);
            double worst = 0.0;
            for (std::size_t i = 0; i < count; ++i) {
                const double d = std::fabs(double(pa[off + i]) - double(pb[off + i]));
                if (d != d) {
                    worst = d;  // a NaN: the result is NaN
                    break;
                }
                worst = std::max(worst, d);
            }
            part[blk] = worst;
        }
    });
    double worst = 0.0;
    for (double v : part) {
        if (v != v) return v;
        worst = std::max(worst, v);
    }
    return worst;
}

// ---------------------------------------------------------------------------------------------------- the types

#define STB_INSTANTIATE_REDUCE(T)                                                                                       \
    template STB_API detail::sum_t<T> detail::sum_mat<T>(const mat<T>&);                                                \
    template STB_API double detail::mean_mat<T>(const mat<T>&);                                                         \
    template STB_API T detail::min_mat<T>(const mat<T>&);                                                               \
    template STB_API T detail::max_mat<T>(const mat<T>&);                                                               \
    template STB_API detail::abs_sum_t<T> detail::abs_sum_mat<T>(const mat<T>&);                                        \
    template STB_API double detail::abs_max_mat<T>(const mat<T>&);                                                      \
    template STB_API double detail::norm_sq_mat<T>(const mat<T>&);                                                      \
    template STB_API std::vector<double> detail::matrix_norm_mat<T>(const mat<T>&, detail::matrix_norm);                \
    template STB_API std::vector<double> detail::singular_values_mat<T>(const mat<T>&, int);                            \
    template STB_API bool detail::equal_mat<T>(const mat<T>&, const mat<T>&);                                           \
    template STB_API bool detail::allclose_mat<T>(const mat<T>&, const mat<T>&, double, double);                        \
    template STB_API double detail::diff_inf_mat<T>(const mat<T>&, const mat<T>&);
STB_INSTANTIATE_REDUCE(std::uint8_t)
STB_INSTANTIATE_REDUCE(std::uint16_t)
STB_INSTANTIATE_REDUCE(std::uint32_t)
STB_INSTANTIATE_REDUCE(std::int16_t)
STB_INSTANTIATE_REDUCE(std::int32_t)
STB_INSTANTIATE_REDUCE(float)
STB_INSTANTIATE_REDUCE(double)
#undef STB_INSTANTIATE_REDUCE

}  // namespace stb
