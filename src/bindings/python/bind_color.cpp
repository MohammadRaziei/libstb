#include <nanobind/stl/string.h>
#include <nanobind/operators.h>

#include <functional>
#include <string>

#include "binding.hpp"
#include "stb/color.hpp"

namespace nb = nanobind;
using namespace nb::literals;

// libstb.Color: stb::color as a Python class. It is the one colour of the Python API: every function that takes
// a colour takes a Color, a string ("red", "#ff8800"), or (r, g, b[, a]); an int is not a colour (Color(77) is
// the gray 77). See text_colour() in binding.hpp.
void bind_color(nb::module_& m) {
    // The parse errors of stb::color; a ValueError, as std::invalid_argument is for the rest of the module.
    nb::exception<stb::invalid_color_error>(m, "InvalidColorError", PyExc_ValueError);

    using stb::color;
    nb::class_<color> c(m, "Color",
        "A colour: red, green, blue and alpha, each 0..255 (stb::color).\n\n"
        "    Color(255, 136, 0)        # r, g, b; alpha 255\n"
        "    Color(255, 136, 0, 128)   # r, g, b, a\n"
        "    Color(77)                 # a gray: 77, 77, 77\n"
        "    Color(\"#ff8800\")          # a CSS colour: \"red\", \"#f80\", \"rgb(255 136 0 / 50%)\", ...\n"
        "    Color.from_value(0xFF8800FF)   # packed 0xRRGGBBAA, as value() gives it\n"
        "    Color.red, Color.white, ...    # the named colours: attributes, no parentheses\n\n"
        "Wherever libstb takes a colour it takes a Color, a string such as \"red\" or \"#ff8800\", or a tuple\n"
        "(r, g, b) / (r, g, b, a). A bare int is not a colour: write Color(77) for a gray.");

    c.def(nb::init<std::uint8_t, std::uint8_t, std::uint8_t, std::uint8_t>(), "r"_a, "g"_a, "b"_a, "a"_a = 255)
        .def("__init__", [](color* self, std::uint8_t gray) { new (self) color(gray, gray, gray); }, "gray"_a,
             "A gray: red, green and blue all `gray`, opaque.")
        .def(nb::init<const std::string&>(), "value"_a,
             "Parse a CSS colour: a name, \"#rgb\", \"#rrggbb\", \"#rrggbbaa\", rgb(), rgba(), hsl() or hsla().\n"
             "InvalidColorError (a ValueError) if it is not one.")
        .def_static("from_string", &color::from_string, "value"_a, "The same as Color(value).")
        .def_static("from_hash", &color::from_hash, "value"_a, "From \"#rgb\", \"#rgba\", \"#rrggbb\" or \"#rrggbbaa\".")
        .def_static("from_name", &color::from_name, "value"_a, "From a CSS colour name (148 of them, and \"transparent\").")
        .def_static("from_value", &color::from_value, "value"_a, "From 0xRRGGBBAA.")
        .def_static("rgba", &color::rgba, "r"_a, "g"_a, "b"_a, "a"_a = 255)
        .def("value", &color::value, "The colour packed as 0xRRGGBBAA.")
        .def("blend", &color::blend, "other"_a, "percentage"_a,
             "Linear mix per channel: `percentage` (clamped to 0..100) percent of `other`.")
        .def_prop_rw("r", &color::r, &color::set_r)
        .def_prop_rw("g", &color::g, &color::set_g)
        .def_prop_rw("b", &color::b, &color::set_b)
        .def_prop_rw("a", &color::a, &color::set_a)
        .def("__iter__", [](const color& v) { return nb::iter(nb::make_tuple(v.r(), v.g(), v.b(), v.a())); },
             "(r, g, b, a), so tuple(color) and r, g, b, a = color work.")
        .def("__eq__", [](const color& a, const color& b) { return a == b; }, nb::is_operator())
        .def("__hash__", [](const color& v) { return std::hash<std::uint32_t>{}(v.value()); })
        .def("__str__", &color::to_string)
        .def("__repr__", [](const color& v) {
            return "Color(" + std::to_string(v.r()) + ", " + std::to_string(v.g()) + ", " + std::to_string(v.b()) + ", " +
                   std::to_string(v.a()) + ")";
        });

    // The named colours are read-only class attributes, Color.red and not Color.red(): a colour is a value, not an action.
    // Each read builds a new Color, so changing one (Color.red.r = 0) can never change what Color.red is.
#define LIBSTB_COLOR_CONSTANT(name) \
    c.def_prop_ro_static(#name, [](nb::handle) { return color::name(); }, "The CSS colour " #name ".")
    LIBSTB_COLOR_CONSTANT(black);
    LIBSTB_COLOR_CONSTANT(white);
    LIBSTB_COLOR_CONSTANT(red);
    LIBSTB_COLOR_CONSTANT(green);
    LIBSTB_COLOR_CONSTANT(lime);
    LIBSTB_COLOR_CONSTANT(blue);
    LIBSTB_COLOR_CONSTANT(yellow);
    LIBSTB_COLOR_CONSTANT(cyan);
    LIBSTB_COLOR_CONSTANT(magenta);
    LIBSTB_COLOR_CONSTANT(silver);
    LIBSTB_COLOR_CONSTANT(gray);
    LIBSTB_COLOR_CONSTANT(maroon);
    LIBSTB_COLOR_CONSTANT(olive);
    LIBSTB_COLOR_CONSTANT(purple);
    LIBSTB_COLOR_CONSTANT(teal);
    LIBSTB_COLOR_CONSTANT(navy);
    LIBSTB_COLOR_CONSTANT(orange);
    LIBSTB_COLOR_CONSTANT(pink);
    LIBSTB_COLOR_CONSTANT(brown);
    LIBSTB_COLOR_CONSTANT(transparent);
#undef LIBSTB_COLOR_CONSTANT
}
