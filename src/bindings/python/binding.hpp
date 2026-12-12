#pragma once

// Internal helpers shared by the bind_*.cpp files.

#include <nanobind/nanobind.h>

#include <array>
#include <stdexcept>
#include <string>

#include "stb.h"

namespace nb = nanobind;

// A contiguous bytes-like object (bytes, bytearray, memoryview, array.array, a numpy array...),
// held as a Py_buffer and released however the scope is left. Throws the Python error
// (TypeError, BufferError) if `obj` does not offer one.
struct py_buffer {
    Py_buffer view{};
    bool ok = false;

    py_buffer() = default;
    explicit py_buffer(PyObject* obj) {
        if (PyObject_GetBuffer(obj, &view, PyBUF_SIMPLE) != 0) throw nb::python_error();
        ok = true;
    }
    py_buffer(const py_buffer&) = delete;
    py_buffer& operator=(const py_buffer&) = delete;
    ~py_buffer() {
        if (ok) PyBuffer_Release(&view);
    }
};

// One command of an outline as a Python tuple ("M", x, y), ("L", x, y), ("Q", cx, cy, x, y),
// ("C", c1x, c1y, c2x, c2y, x, y) or ("Z",). Defined in bind_outline.cpp.
nb::tuple command_tuple(const stb::outline_command& c);

inline std::uint8_t byte_of(nb::handle h) {
    const long v = nb::cast<long>(h);
    if (v < 0 || v > 255) throw std::invalid_argument("colour values must be in 0..255");
    return static_cast<std::uint8_t>(v);
}

// A colour argument: an int (every value the same) or a sequence of exactly `n` ints.
template <std::size_t N>
inline std::array<std::uint8_t, N> colour_of(nb::handle obj, std::size_t n, const char* what) {
    std::array<std::uint8_t, N> out{};
    if (PyLong_Check(obj.ptr())) {
        out.fill(byte_of(obj));
        return out;
    }
    nb::sequence seq = nb::cast<nb::sequence>(obj);
    if (nb::len(seq) != n)
        throw std::invalid_argument(stb::sformat("%s needs one value per channel (%zu) or a single int", std::string(what).c_str(), n));
    for (std::size_t i = 0; i < n; ++i) out[i] = byte_of(seq[i]);
    return out;
}

// A colour argument: a libstb.Color, a string stb::color parses ("red", "#ff8800", "#f80", "rgb(...)"), or a
// tuple / list (r, g, b) or (r, g, b, a) (a missing alpha is 255). An int is not a colour (what gray would it
// be, or is it 0xRRGGBBAA?): Color(77) says it.
inline stb::color text_colour(nb::handle obj) {
    stb::color c;
    if (nb::try_cast<stb::color>(obj, c, /*convert=*/false)) return c;
    if (nb::isinstance<nb::str>(obj)) return stb::color(nb::cast<std::string>(obj));
    if (PyTuple_Check(obj.ptr()) || PyList_Check(obj.ptr())) {
        if (nb::len(obj) == 4) {
            const auto v = colour_of<4>(obj, 4, "color");
            return stb::color(v[0], v[1], v[2], v[3]);
        }
        const auto v = colour_of<3>(obj, 3, "color");
        return stb::color(v[0], v[1], v[2]);
    }
    if (PyLong_Check(obj.ptr()))
        throw nb::type_error("a colour is not an int: use Color(gray), a string such as \"red\", or (r, g, b[, a])");
    throw nb::type_error("a colour is a Color, a string such as \"red\" or \"#ff8800\", or (r, g, b[, a])");
}

// An enum argument given as the enum or by its lower-case name ("multiply", "center").
inline stb::blend_mode to_blend_mode(nb::handle h) {
    if (nb::isinstance<nb::str>(h)) return stb::blend_mode_from_name(nb::cast<std::string>(h));
    stb::blend_mode m;
    if (nb::try_cast<stb::blend_mode>(h, m, /*convert=*/false)) return m;
    throw nb::type_error("mode must be a BlendMode or its name, e.g. 'multiply'");
}

inline stb::composite_op to_composite_op(nb::handle h) {
    if (nb::isinstance<nb::str>(h)) return stb::composite_op_from_name(nb::cast<std::string>(h));
    stb::composite_op o;
    if (nb::try_cast<stb::composite_op>(h, o, /*convert=*/false)) return o;
    throw nb::type_error("op must be a CompositeOp or its name, e.g. 'source_in'");
}

inline stb::align to_align(nb::handle h) {
    if (nb::isinstance<nb::str>(h)) {
        const std::string n = nb::cast<std::string>(h);
        if (n == "start") return stb::align::start;
        if (n == "center") return stb::align::center;
        if (n == "end") return stb::align::end;
        throw std::invalid_argument("align must be 'start', 'center' or 'end'");
    }
    stb::align a;
    if (nb::try_cast<stb::align>(h, a, /*convert=*/false)) return a;
    throw nb::type_error("align must be an Align or one of 'start', 'center', 'end'");
}

void bind_image(nb::module_& m);
void bind_filter(nb::module_& m);  // needs the Image class: after bind_image
void bind_resizer(nb::module_& m);
void bind_font(nb::module_& m);
void bind_outline(nb::module_& m);
void bind_zlib(nb::module_& m);
void bind_logging(nb::module_& m);
void bind_color(nb::module_& m);
