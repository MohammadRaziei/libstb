#pragma once

// The type traits of libstb: what a pixel type is, what a function can take, and the drop-out types for the return type of a function
// template. They depend on nothing but the standard library (mat<T> is only declared), so every other header can include this one.
//
//   - mat: is_mat_v<M> (a mat<T> or a class derived from one) and mat_value_t<M> (its element type);
//   - the element type: is_unsigned_pixel_v<T> (8, 16, 32 bits), the tabled and the continuous ones, and the types the code is compiled for;
//   - what a function takes: is_image_input_v<M>, is_pixel_input_v<M> and the if_image_t / if_pixel_t drop-out types.

#include <cstdint>
#include <limits>
#include <type_traits>

namespace stb {

template <class T>
class mat;

namespace detail_mat {
template <class T>
std::true_type is_mat_probe(const mat<T>*);  // a pointer to a derived class converts to this one
std::false_type is_mat_probe(...);
}  // namespace detail_mat

namespace traits {

// ---- mat
// is_mat_v<M> is true for a mat<T> and for every class derived from one (image8u too), whatever const or reference M carries;
// mat_value_t<M> is the element type T.
template <class M>
struct is_mat : decltype(detail_mat::is_mat_probe(static_cast<std::decay_t<M>*>(nullptr))) {};
template <class M>
inline constexpr bool is_mat_v = is_mat<M>::value;

// The element type of a mat (mat_value_t<image8u> is std::uint8_t). Only for M with is_mat_v<M>.
template <class M>
using mat_value_t = typename std::decay_t<M>::value_type;

// ---- the element type
// The algorithms are compiled for 8 bits (a mat8u) and for float. The other unsigned integer types (16 bits, 32 bits) are pixels of
// the same family (a level is read as level / max, so a value from 0 to 1, and only the max differs): the same functions take them
// and run them on floats, writing the result back with the rounding and clamping of the type (see cast). So equalize(
// mat<std::uint16_t>) is a mat<std::uint16_t>. Signed integers are not pictures (a level 0 to max): only cast() takes them.
// True for an unsigned integer pixel: 8, 16 and 32 bits. A level is read as level / max (max is numeric_limits<T>::max()), so every
// one of them is a value from 0 to 1 like a float, and only the max differs. A type that a double cannot hold exactly (64 bits),
// bool and the signed integers are not pixels.
template <class T>
inline constexpr bool is_unsigned_pixel_v = std::is_integral_v<T> && std::is_unsigned_v<T> && !std::is_same_v<T, bool> &&
                                            std::numeric_limits<T>::digits <= std::numeric_limits<double>::digits;

// The pixel types the algorithms are compiled for (with their SIMD kernels): 8 bits and float.
template <class T>
inline constexpr bool is_native_pixel_v = std::is_same_v<T, std::uint8_t> || std::is_same_v<T, float>;

// The unsigned pixels that are not native (16 and 32 bits): the same functions take them, and run them through float (cast<float>,
// the float algorithm, cast<T>), so no code is written for each width.
template <class T>
inline constexpr bool is_emulated_pixel_v = is_unsigned_pixel_v<T> && !is_native_pixel_v<T>;

// The unsigned pixels that have a table with one entry for each level (the histogram functions and the look-up tables work on levels):
// the types of at most 16 bits, 256 and 65536 entries. A type with more levels (32 bits) has no such table.
template <class T>
inline constexpr bool is_tabled_pixel_v = is_unsigned_pixel_v<T> && std::numeric_limits<T>::digits <= 16;

// The unsigned pixels that are not tabled (32 bits): their levels are treated as the continuous 0 to 1 of a float.
template <class T>
inline constexpr bool is_continuous_pixel_v = is_unsigned_pixel_v<T> && !is_tabled_pixel_v<T>;

// The floating types an array of pixels can also be made of (the arithmetic of a filter is done in one of these), and any pixel type.
template <class T>
inline constexpr bool is_float_pixel_v = std::is_same_v<T, float> || std::is_same_v<T, double>;
template <class T>
inline constexpr bool is_pixel_v = is_unsigned_pixel_v<T> || is_float_pixel_v<T>;

// The floating type the arithmetic of a pixel type is done in: the narrowest that holds every value of the type exactly (float
// for 8 and 16 bits and for float, double for 32 bits and for double). The same code is written once for F and instantiated for both.
template <class T>
using compute_t = std::conditional_t<(std::numeric_limits<T>::digits <= std::numeric_limits<float>::digits), float, double>;

// ---- what a function takes
namespace detail_image {
template <class M, class = void>
struct is_image_input_impl : std::false_type {};
template <class M>
struct is_image_input_impl<M, std::enable_if_t<is_mat_v<M>>>
    : std::bool_constant<std::is_same_v<mat_value_t<M>, std::uint8_t> || std::is_same_v<mat_value_t<M>, float>> {};
}  // namespace detail_image

// True for what the image functions (tone.hpp) take: a mat8u (so an image8u) or a mat32f (image32f), or a
// class derived from one of them.
template <class M>
struct is_image_input : detail_image::is_image_input_impl<M> {};
template <class M>
inline constexpr bool is_image_input_v = is_image_input<M>::value;

// For the return type of a function template: R (M unless said otherwise) when M is an image input,
// otherwise the function drops out of overload resolution.
//   template <class M> traits::if_image_t<M> equalize(const M& src);          // returns the type it is given
//   template <class M> traits::if_image_t<M, image8u> to_gray(const M& src);  // always an image8u
template <class M, class R = M>
using if_image_t = std::enable_if_t<is_image_input_v<M>, R>;

// The same for the overload that takes an rvalue as `M&&`: it must not be chosen for an lvalue (M would be
// deduced as a reference there).
template <class M, class R = M>
using if_image_rvalue_t = std::enable_if_t<is_image_input_v<M> && !std::is_lvalue_reference_v<M>, R>;

// For the in-place functions: they take `M& img` (a non-const lvalue: M would be deduced as const for a const one)
// and give it back, so the type is M& and the call chains. The same drop-out for anything that is not an image input.
//   template <class M> traits::if_image_mutable_t<M> equalize_inplace(M& img, tone_mode mode);
template <class M>
using if_image_mutable_t = std::enable_if_t<is_image_input_v<M> && !std::is_const_v<M>, M&>;

namespace detail_pixel_input {
template <class M, class = void>
struct impl : std::false_type {};
template <class M>
struct impl<M, std::enable_if_t<is_mat_v<M>>> : std::bool_constant<is_image_input_v<M> || is_unsigned_pixel_v<mat_value_t<M>>> {};
}  // namespace detail_pixel_input

// True for what the algorithms take: an image input (mat8u, mat32f) or a mat of an unsigned pixel type (8, 16 or 32 bits).
template <class M>
inline constexpr bool is_pixel_input_v = detail_pixel_input::impl<M>::value;

// The same three drop-out types as if_image_t, if_image_rvalue_t and if_image_mutable_t, for every pixel input.
template <class M, class R = M>
using if_pixel_t = std::enable_if_t<is_pixel_input_v<M>, R>;
template <class M, class R = M>
using if_pixel_rvalue_t = std::enable_if_t<is_pixel_input_v<M> && !std::is_lvalue_reference_v<M>, R>;
template <class M>
using if_pixel_mutable_t = std::enable_if_t<is_pixel_input_v<M> && !std::is_const_v<M>, M&>;

// A mat (or a class derived from one) of any pixel type: what a function that works on every pixel type takes.
namespace detail_pixel_mat {
template <class M, bool = is_mat_v<M>>
struct impl : std::false_type {};
template <class M>
struct impl<M, true> : std::bool_constant<is_pixel_v<mat_value_t<M>>> {};
}  // namespace detail_pixel_mat
template <class M>
inline constexpr bool is_pixel_mat_v = detail_pixel_mat::impl<M>::value;
template <class M, class R = M>
using if_pixel_mat_t = std::enable_if_t<is_pixel_mat_v<M>, R>;
// For an exported function template on the element type alone (detail::*_mat<T>, built for every pixel type): R when T is a pixel type.
template <class T, class R = void>
using if_pixel_value_t = std::enable_if_t<is_pixel_v<T>, R>;
// The forms of an in-place function (see tone.hpp): the one that changes an lvalue, the one that takes an rvalue and gives it back.
template <class M>
using if_pixel_mat_mutable_t = std::enable_if_t<is_pixel_mat_v<M> && !std::is_const_v<M>, M&>;
template <class M, class R = M>
using if_pixel_mat_rvalue_t = std::enable_if_t<is_pixel_mat_v<M> && !std::is_lvalue_reference_v<M>, R>;

}  // namespace traits

}  // namespace stb
