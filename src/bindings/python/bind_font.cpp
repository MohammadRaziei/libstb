#include "stb/nanobind/path.hpp"
#include <nanobind/stl/optional.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/tuple.h>
#include <nanobind/stl/vector.h>

#include <cstdint>
#include <limits>
#include <optional>
#include <tuple>

#include "binding.hpp"

using namespace nb::literals;

namespace {

using face_tuple = std::tuple<int, std::string, bool, bool, int, int, std::string, int, int>;

std::vector<face_tuple> face_tuples(const std::vector<stb::font_face_info>& faces) {
    std::vector<face_tuple> out;
    out.reserve(faces.size());
    for (const auto& f : faces) out.emplace_back(f.index, f.family_name, f.bold, f.italic, f.weight, f.width, f.legacy_family_name, f.weight_min, f.weight_max);
    return out;
}

// Python passes single characters as 1-char str (UTF-8 over the wire).
char32_t one_char(const std::string& s) {
    const std::u32string cps = stb::utf8_decode(s);
    if (cps.size() != 1) throw std::invalid_argument("expected exactly one character");
    return cps[0];
}

std::string to_utf8(char32_t cp) {
    std::string s;
    if (cp < 0x80) {
        s += char(cp);
    } else if (cp < 0x800) {
        s += char(0xC0 | (cp >> 6));
        s += char(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        s += char(0xE0 | (cp >> 12));
        s += char(0x80 | ((cp >> 6) & 0x3F));
        s += char(0x80 | (cp & 0x3F));
    } else {
        s += char(0xF0 | (cp >> 18));
        s += char(0x80 | ((cp >> 12) & 0x3F));
        s += char(0x80 | ((cp >> 6) & 0x3F));
        s += char(0x80 | (cp & 0x3F));
    }
    return s;
}

stb::font_family parse_family(const std::string& name) {
    if (name == "sans") return stb::font_family::sans;
    if (name == "serif") return stb::font_family::serif;
    if (name == "mono") return stb::font_family::mono;
    throw std::invalid_argument("family must be \"sans\", \"serif\" or \"mono\"");
}

// "left", "center" or "right".
stb::text_align text_alignment(const std::string& name) {
    if (name == "left") return stb::text_align::left;
    if (name == "center") return stb::text_align::center;
    if (name == "right") return stb::text_align::right;
    throw std::invalid_argument("align must be \"left\", \"center\" or \"right\", got \"" + name + "\"");
}

// A font argument: the native Font, or the Python Font wrapper that holds one in `_f`.
stb::font font_of(nb::handle h) {
    nb::object o = nb::borrow(h);
    if (nb::hasattr(o, "_f")) o = o.attr("_f");
    if (!nb::isinstance<stb::font>(o)) throw nb::type_error("font must be a libstb.Font");
    return nb::cast<stb::font>(o);
}

// A glyph index from Python: any int that fits the font's 32-bit index. One past the glyphs of the
// font is not an error (the glyph functions answer "nothing" for it), a negative or oversized number is.
std::uint32_t glyph_id(long long g) {
    if (g < 0 || g > static_cast<long long>(std::numeric_limits<std::uint32_t>::max()))
        throw std::invalid_argument("a glyph index must be in 0..4294967295");
    return static_cast<std::uint32_t>(g);
}

stb::kerning_mode parse_kerning(const std::string& name) {
    if (name == "automatic") return stb::kerning_mode::automatic;
    if (name == "kern_table") return stb::kerning_mode::kern_table;
    if (name == "none") return stb::kerning_mode::none;
    throw std::invalid_argument("kerning must be \"automatic\", \"kern_table\" or \"none\", got \"" + name + "\"");
}

stb::text_direction parse_direction(const std::string& name) {
    if (name == "auto") return stb::text_direction::automatic;
    if (name == "ltr") return stb::text_direction::ltr;
    if (name == "rtl") return stb::text_direction::rtl;
    throw std::invalid_argument("direction must be \"auto\", \"ltr\" or \"rtl\", got \"" + name + "\"");
}

// font::shape costs about 0.2 to 0.4 microseconds per byte of text (measured on the test fonts), and
// letting go of the GIL and taking it back costs more than a short text takes. From 512 bytes
// (roughly 100 microseconds) on, other Python threads gain more than the switch costs, so only a
// text at least this long is shaped without the GIL.
constexpr std::size_t shape_without_gil_from_bytes = 512;

const char* kind_name(stb::glyph_kind kind) {
    switch (kind) {
        case stb::glyph_kind::notdef: return "notdef";
        case stb::glyph_kind::line_break: return "line_break";
        case stb::glyph_kind::normal: break;
    }
    return "normal";
}

// Draws the texts on the canvas's copy without holding the GIL; the Image is made after it returns.
stb::image finish_canvas(stb::canvas& c) {
    nb::gil_scoped_release release;
    return c.finish();
}

}  // namespace

// Native tuples here; the Python package (font.py) wraps them in NamedTuples
// and Image objects.
void bind_font(nb::module_& m) {
    using stb::font;

    nb::class_<font>(m, "Font", "A TrueType/OpenType font. Only load fonts you trust.")
        // Path -> font without the file ever passing through a Python bytes object
        // (that read plus the copy into the C++ buffer is what made open() slow).
        .def_static(
            "open",
            [](const stb::path& path, int index) { return font::open(path, index); },
            "path"_a, "index"_a = 0, nb::call_guard<nb::gil_scoped_release>())
        .def_static(
            "from_bytes",
            [](nb::bytes data, int index) {
                const auto* p = reinterpret_cast<const std::uint8_t*>(data.c_str());
                return font::from_memory(std::vector<std::uint8_t>(p, p + data.size()), index);
            },
            "data"_a, "index"_a = 0)
        .def("metrics",
             [](const font& f, float px) {
                 const auto v = f.metrics(px);
                 return std::make_tuple(v.ascent, v.descent, v.line_gap);
             },
             "pixel_height"_a)
        .def("has_glyph", [](const font& f, const std::string& ch) { return f.has_glyph(one_char(ch)); },
             "char"_a)
        .def("advance",
             [](const font& f, const std::string& ch, float px) { return f.advance(one_char(ch), px); },
             "char"_a, "pixel_height"_a)
        .def("kerning",
             [](const font& f, const std::string& l, const std::string& r, float px) {
                 return f.kerning(one_char(l), one_char(r), px);
             },
             "left"_a, "right"_a, "pixel_height"_a)
        .def("render_glyph",
             [](const font& f, const std::string& ch, float px) {
                 stb::glyph g = f.render_glyph(one_char(ch), px);
                 nb::object bitmap = nb::none();  // blank glyphs (space) have no bitmap
                 if (!g.bitmap.empty()) bitmap = nb::cast(std::move(g.bitmap));
                 return std::make_tuple(bitmap, g.x_offset, g.y_offset, g.advance);
             },
             "char"_a, "pixel_height"_a)
        .def("shape_glyphs",
             [](const font& f, const std::string& text) { return f.shape_glyphs(text); }, "text"_a)
        // ---- glyph-index API (stb::font): outlines and metrics in font units, y up ----
        .def_static(
            "face_count",
            [](const stb::path& path) { return font::face_count(path); }, "path"_a,
            nb::call_guard<nb::gil_scoped_release>())
        .def_static(
            "face_count_bytes",
            [](nb::bytes data) {
                const auto* p = reinterpret_cast<const std::uint8_t*>(data.c_str());
                return font::face_count(std::vector<std::uint8_t>(p, p + data.size()));
            },
            "data"_a)
        // ---- names and style; the faces come back as plain tuples, libstb/font.py names them ----
        .def_prop_ro("family_name", [](const font& f) { return f.family_name(); })
        .def_prop_ro("legacy_family_name", [](const font& f) { return f.legacy_family_name(); })
        .def_prop_ro("is_bold", [](const font& f) { return f.is_bold(); })
        .def_prop_ro("is_italic", [](const font& f) { return f.is_italic(); })
        .def_prop_ro("weight", [](const font& f) { return f.weight(); })
        .def_prop_ro("width", [](const font& f) { return f.width(); })
        // ---- variable fonts; libstb/font.py names the axes ----
        .def("axes",
             [](const font& f) {
                 std::vector<std::tuple<std::string, float, float, float>> out;
                 for (const auto& a : f.axes()) out.emplace_back(a.tag, a.min, a.default_value, a.max);
                 return out;
             })
        .def("with_variation", [](const font& f, const std::string& tag, float value) { return f.with_variation(tag, value); },
             "tag"_a, "value"_a)
        .def("with_weight", [](const font& f, int weight) { return f.with_weight(weight); }, "weight"_a)
        .def("with_fallback", [](const font& f, nb::handle other) { return f.with_fallback(font_of(other)); }, "other"_a)
        .def_static(
            "scan",
            [](const stb::path& path) { return face_tuples(font::scan(path)); }, "path"_a,
            nb::call_guard<nb::gil_scoped_release>())
        .def_static(
            "scan_bytes",
            [](nb::bytes data) {
                const auto* p = reinterpret_cast<const std::uint8_t*>(data.c_str());
                return face_tuples(font::scan(std::vector<std::uint8_t>(p, p + data.size())));
            },
            "data"_a)
        .def_static("system_font_dirs", [] { return font::system_font_dirs(); })
        // The cache of system_fonts() (font_cache_settings): one setting for the whole process.
        .def_static("cache_settings", [] {
            const stb::font_cache_settings s = font::cache_settings();
            return std::make_tuple(s.enabled, !s.directory.empty(), s.directory);  // an empty path would come back as "."
        })
        .def_static(
            "set_cache_settings",
            [](bool enabled, const stb::path& directory) {
                stb::font_cache_settings s;
                s.enabled = enabled;
                s.directory = directory;
                font::set_cache_settings(s);
            },
            "enabled"_a, "directory"_a)
        .def_static("cache_file", [] { return font::cache_file(); })
        .def_static("clear_cache", [] { return font::clear_cache(); }, nb::call_guard<nb::gil_scoped_release>())
        .def_static(
            "system_fonts",
            [](const std::optional<std::vector<stb::path>>& dirs) {
                const auto found = dirs ? font::system_fonts(*dirs) : font::system_fonts();
                std::vector<std::tuple<stb::path, int, std::string, bool, bool, int, int, std::string, int, int>> out;
                out.reserve(found.size());
                for (const auto& f : found) out.emplace_back(f.path, f.index, f.family_name, f.bold, f.italic, f.weight, f.width, f.legacy_family_name, f.weight_min, f.weight_max);
                return out;
            },
            "dirs"_a = nb::none(), nb::call_guard<nb::gil_scoped_release>())
        .def("glyph_index",
             [](const font& f, const std::string& ch) { return f.glyph_index(one_char(ch)); }, "char"_a)
        .def_prop_ro("glyph_count", [](const font& f) { return f.glyph_count(); })
        .def("glyph_info",
             [](const font& f, long long glyph) {
                 const stb::glyph_metrics m = f.glyph_info(glyph_id(glyph));
                 return std::make_tuple(m.advance, m.lsb, m.x_min, m.y_min, m.x_max, m.y_max, m.has_outline);
             },
             "glyph"_a)
        .def("design_metrics",
             [](const font& f) {
                 const stb::font_design_metrics d = f.design_metrics();
                 return std::make_tuple(d.units_per_em, d.ascent, d.descent, d.line_gap, d.x_min, d.y_min, d.x_max,
                                        d.y_max);
             })
        // ---- embedding a font in a document ----
        .def("embedding",
             [](const font& f) {
                 const stb::font_embedding e = f.embedding();
                 return std::make_tuple(static_cast<int>(e.permission()), e.subsetting_allowed(), e.bitmap_only(),
                                        static_cast<int>(e.fs_type()));
             })
        .def("can_subset", [](const font& f) { return stb::subsetter(f).supported(); })
        .def("subset",
             [](const font& f, const std::vector<long long>& glyphs) {
                 stb::subsetter builder(f);
                 for (const long long g : glyphs) builder.glyph(glyph_id(g));
                 const stb::font_subset sub = builder.run();
                 // the old index of each glyph of the subset, in the order of the new indices
                 nb::list kept;
                 for (std::uint32_t g = 0; g < f.glyph_count(); ++g)
                     if (sub.new_index(g) != stb::font_subset::absent) kept.append(g);
                 return std::make_tuple(nb::bytes(reinterpret_cast<const char*>(sub.data().data()), sub.data().size()), kept);
             },
             "glyphs"_a)
        .def("outline",
             [](const font& f, long long glyph) {
                 nb::list out;
                 for (const stb::outline_command& c : f.outline(glyph_id(glyph))) out.append(command_tuple(c));
                 return out;
             },
             "glyph"_a)
        .def("glyph_kerning",
             [](const font& f, long long left, long long right, const std::string& mode) {
                 return f.glyph_kerning(glyph_id(left), glyph_id(right), parse_kerning(mode));
             },
             "left"_a, "right"_a, "mode"_a = "automatic")
        // ---- shaping: positioned glyphs in font units ----
        .def("shape",
             [](const font& f, const std::string& text, const std::string& direction, const std::string& kerning,
                bool ligatures, std::size_t begin, std::optional<std::size_t> end) {
                 const std::size_t stop = end.value_or(text.size());
                 const stb::shaping shaper = std::move(
                     stb::shaping(f, text).range(begin, stop).direction(parse_direction(direction)).kerning(parse_kerning(kerning)).ligatures(ligatures));
                 std::vector<stb::shaped_glyph> glyphs;
                 if (text.size() >= shape_without_gil_from_bytes) {
                     nb::gil_scoped_release release;
                     glyphs = shaper.run();
                 } else {
                     glyphs = shaper.run();
                 }
                 nb::list out;
                 for (const stb::shaped_glyph& g : glyphs)
                     out.append(nb::make_tuple(g.glyph, g.cluster, g.x_advance, g.x_offset, g.y_offset, kind_name(g.kind)));
                 return out;
             },
             "text"_a, "direction"_a = "auto", "kerning"_a = "automatic", "ligatures"_a = true, "begin"_a = 0,
             "end"_a = nb::none())
        .def("measure",
             [](const font& f, const std::string& text, float px, float max_width) {
                 const auto s = f.measure(text, px, max_width);
                 return std::make_tuple(s.width, s.height, s.lines);
             },
             "text"_a, "pixel_height"_a, "max_width"_a = 0.0f)
        .def("wrap",
             [](const font& f, const std::string& text, float px, float max_width) { return f.wrap(text, px, max_width); },
             "text"_a, "pixel_height"_a, "max_width"_a,
             "`text` with line breaks put in at spaces so that no line is wider than `max_width` pixels "
             "(0: unchanged). A word wider than that stays whole.")
        .def("render",
             [](const font& f, const std::string& text, float px, std::size_t max_bytes) {
                 stb::text_bitmap t;
                 {
                     nb::gil_scoped_release release;
                     t = f.render(text, px, max_bytes);
                 }
                 return std::make_tuple(std::move(t.bitmap), t.origin_x, t.origin_y);
             },
             "text"_a, "pixel_height"_a, "max_bytes"_a = std::size_t(1) << 28)
        .def("make_atlas",
             [](const font& f, const std::string& chars, float px, int width, int height, int padding) {
                 stb::atlas a = [&] {
                     const std::u32string cps = stb::utf8_decode(chars);
                     nb::gil_scoped_release release;
                     return f.make_atlas(cps, px, width, height, padding);
                 }();
                 using entry = std::tuple<std::string, int, int, int, int, float, float, float, float, float>;
                 std::vector<entry> glyphs;
                 for (const auto& g : a.glyphs())
                     glyphs.emplace_back(to_utf8(g.codepoint), g.x0, g.y0, g.x1, g.y1, g.xoff, g.yoff,
                                         g.xoff2, g.yoff2, g.advance);
                 stb::image bitmap = a.bitmap().copy();  // explicit copy: the atlas dies with this lambda
                 return std::make_tuple(std::move(bitmap), std::move(glyphs));
             },
             "chars"_a, "pixel_height"_a, "width"_a, "height"_a, "padding"_a = 1);

    // Font-free estimates (font.py wraps them in NamedTuples)
    m.def("estimate_text",
          [](const std::string& text, float px, const std::string& family) {
              const auto s = stb::estimate_text(text, px, parse_family(family));
              return std::make_tuple(s.width, s.height, s.lines);
          },
          "text"_a, "pixel_height"_a, "family"_a = "sans");
    m.def("estimate_metrics",
          [](float px, const std::string& family) {
              const auto v = stb::estimate_metrics(px, parse_family(family));
              return std::make_tuple(v.ascent, v.descent, v.line_gap);
          },
          "pixel_height"_a, "family"_a = "sans");

    // ---- Canvas: several texts on one copy of an Image (stb::canvas). Same methods as C++. ----
    using stb::canvas;
    using text_item = stb::canvas::text_item;
    constexpr auto keep = nb::rv_policy::reference_internal;  // a text keeps its canvas alive

    nb::class_<text_item>(
        m, "CanvasText",
        "One text on a Canvas, as returned by Canvas.add_text(). Its settings start from the Canvas "
        "defaults of that moment. Each method changes this text only and returns it, so calls "
        "chain; the next text starts again from the Canvas. Every method raises ValueError once "
        "the Canvas was finished.")
        .def(
            "font",
            [](text_item& t, nb::handle f, std::optional<float> px) -> text_item& {
                if (px) t.font(font_of(f), *px);
                else t.font(font_of(f));
                return t;
            },
            "font"_a, "pixel_height"_a = nb::none(), keep,
            "Font for this text. The pixel height stays what it was unless `pixel_height` is given.")
        .def(
            "size", [](text_item& t, float px) -> text_item& { return t.size(px); }, "pixel_height"_a, keep,
            "Pixel height for this text (the font stays the one it already has).")
        .def(
            "color", [](text_item& t, nb::handle c) -> text_item& { return t.color(text_colour(c)); },
            "color"_a, keep,
            "Colour for this text: a Color, (r, g, b), (r, g, b, a) or a string such as "
            "\"red\" or \"#ff8800\".")
        .def(
            "align",
            [](text_item& t, const std::string& a) -> text_item& { return t.align(text_alignment(a)); },
            "align"_a, keep,
            "\"left\", \"center\" or \"right\": how this text lines up with its x (see Image.draw_text).")
        .def(
            "wrap", [](text_item& t, bool on) -> text_item& { return t.wrap(on); }, "on"_a, keep,
            "Whether long lines are broken. True by default.")
        .def(
            "max_width", [](text_item& t, float px) -> text_item& { return t.max_width(px); }, "pixels"_a, keep,
            "Break this text at spaces into lines no wider than `pixels` (see Font.wrap). 0 never breaks.")
        .def(
            "line_spacing", [](text_item& t, float f) -> text_item& { return t.line_spacing(f); }, "factor"_a, keep,
            "The distance between lines as a multiple of the font's own (1 by default).")
        .def(
            "bg_color",
            [](text_item& t, nb::handle c) -> text_item& { return t.bg_color(text_colour(c)); },
            "color"_a, keep,
            "Fill this text's layout box (grown by padding() on every side) with `color` before the "
            "text is drawn. Takes the same values as color(); its alpha is honoured. No background by default.")
        .def(
            "padding", [](text_item& t, int px) -> text_item& { return t.padding(px); }, "pixels"_a, keep,
            "Pixels added on every side of the background box (default 0). ValueError if negative.");

    using shape_item = stb::canvas::shape_item;
    nb::class_<shape_item>(
        m, "CanvasShape",
        "One rectangle, ellipse or line on a Canvas, as returned by Canvas.add_rect(), "
        "add_ellipse() and add_line(). Each method changes this shape only and returns it, so calls "
        "chain; the next item starts again from the Canvas. Every method raises ValueError once the "
        "Canvas was finished.")
        .def(
            "fill", [](shape_item& t, nb::handle c) -> shape_item& { return t.fill(text_colour(c)); },
            "color"_a, keep,
            "Fill colour (rectangles and ellipses; they start filled with the Canvas colour). "
            "Takes the same values as CanvasText.color(). ValueError for a line.")
        .def(
            "no_fill", [](shape_item& t) -> shape_item& { return t.no_fill(); }, keep,
            "Do not fill (rectangles and ellipses). ValueError for a line.")
        .def(
            "stroke",
            [](shape_item& t, float width, nb::handle c) -> shape_item& {
                return c.is_none() ? t.stroke(width) : t.stroke(width, text_colour(c));
            },
            "width"_a, "color"_a = nb::none(), keep,
            "Border of `width` pixels drawn inside the box (rectangles and ellipses), in `color` or "
            "the Canvas colour. For a line: its width and colour (it starts with width 1). "
            "ValueError if width <= 0.")
        .def(
            "radius", [](shape_item& t, float px) -> shape_item& { return t.radius(px); }, "pixels"_a, keep,
            "Corner radius in pixels (rectangles only; at most half the short side is used). "
            "ValueError if negative or not a rectangle.");

    using image_item = stb::canvas::image_item;
    nb::class_<image_item>(
        m, "CanvasImage",
        "One image on a Canvas, as returned by Canvas.add_image(). Each method changes this image only and "
        "returns it, so calls chain. Every method raises ValueError once the Canvas was finished.")
        .def(
            "blend", [](image_item& t, nb::handle mode) -> image_item& { return t.blend(to_blend_mode(mode)); },
            "mode"_a, keep,
            "How the colours mix: a BlendMode or its name (\"normal\" by default, \"multiply\", \"screen\", \"overlay\", "
            "\"darken\", \"lighten\", \"add\", \"difference\").")
        .def(
            "composite", [](image_item& t, nb::handle op) -> image_item& { return t.composite(to_composite_op(op)); },
            "op"_a, keep,
            "How the alpha is shared with what is below: a CompositeOp or its name (\"source_over\", the usual\n"
            "\"over\", by default; the others work inside the image's rectangle, as in Image.blend).")
        .def(
            "opacity", [](image_item& t, float o) -> image_item& { return t.opacity(o); }, "opacity"_a, keep,
            "Scales the image's alpha, 0..1 (1 by default). ValueError outside 0..1.");

    using regions_item = stb::canvas::regions_item;
    // The colour of a border: as everywhere, except that a number is refused (it would be the width, not a gray level).
    static const auto border_colour = [](nb::handle c) {
        if (nb::isinstance<nb::int_>(c) || nb::isinstance<nb::float_>(c))
            throw nb::type_error("borders: a color is a name, '#rrggbb' or a tuple, not a number (the width is the first argument)");
        return text_colour(c);
    };
    using region_style = regions_item::region_style;
    constexpr auto keep_style = nb::rv_policy::reference_internal;
    nb::class_<region_style>(
        m, "RegionStyle",
        "One region of a Canvas.add_regions() item, or a few, styled on their own, as returned by CanvasRegions.region() and\n"
        "CanvasRegions.regions(). It draws on that item and keeps it alive; its methods change this style and return it, so calls chain.\n"
        "Every method raises ValueError once the Canvas was finished.")
        .def(
            "fill", [](region_style& t, nb::handle color) -> region_style& { return t.fill(text_colour(color)); }, "color"_a, keep_style,
            "These regions in `color` (its alpha blends it in), over the fill of the item.")
        .def(
            "borders",
            [](region_style& t, int width, nb::handle color) -> region_style& {
                if (color.is_valid() && !color.is_none()) return t.borders(width, border_colour(color));
                return t.borders(width);
            },
            "width"_a = 1, "color"_a = nb::none(), keep_style,
            "The lines around these regions (every edge that has one of them on a side), `width` pixels wide (1 by default), in `color` (the Canvas colour\n"
            "as it was when the item was added if left out). The same as CanvasRegions.borders(). ValueError if width < 1.")
        .def(
            "borders", [](region_style& t, nb::handle color) -> region_style& { return t.borders(1, border_colour(color)); }, "color"_a, keep_style,
            "borders(color): one pixel wide, in `color`, the shorthand of borders(1, color).")
        .def(
            "region", [](region_style& t, int r) { return t.region(r); }, "region"_a, nb::keep_alive<0, 1>(),
            "Another region of the same item. IndexError unless 0 <= region < count.")
        .def(
            "regions", [](region_style& t, std::vector<int> rs) { return t.regions(std::move(rs)); }, "regions"_a, nb::keep_alive<0, 1>(),
            "Other regions of the same item, with the same style. IndexError unless every one is in [0, count).");

    nb::class_<regions_item>(
        m, "CanvasRegions",
        "The regions of a RegionMap on a Canvas, as returned by Canvas.add_regions(). It starts with no borders and no fill, so \n"
        "it draws nothing until borders(), a fill_* or a region() style is called. The order of drawing is: the fill of every region, the\n"
        "fills of single regions, the borders, the borders of single regions, each in the order they were asked for. Each method \n"
        "changes this item only and returns it, so calls chain. Every method raises ValueError once the Canvas was finished.")
        .def(
            "region", [](regions_item& t, int r) { return t.region(r); }, "region"_a, nb::keep_alive<0, 1>(),
            "One region on its own: region(4).fill(\"red\"), region(4).borders(3, \"white\"). The RegionStyle draws on this item.\n"
            "IndexError unless 0 <= region < count.")
        .def(
            "regions", [](regions_item& t, std::vector<int> rs) { return t.regions(std::move(rs)); }, "regions"_a, nb::keep_alive<0, 1>(),
            "Several regions with the same style: regions([4, 7]).fill(\"red\"). An empty list styles nothing. IndexError unless every\n"
            "one is in [0, count).")
        .def(
            "fill_region", [](regions_item& t, int r, nb::handle color) -> regions_item& { return t.fill_region(r, text_colour(color)); },
            "region"_a, "color"_a, keep,
            "The shorthand of region(r).fill(color) that gives the item back, so that it goes on with the item: fill_mean().fill_region(4, color).")
        .def(
            "borders",
            [](regions_item& t, int width, nb::handle color) -> regions_item& {
                if (color.is_valid() && !color.is_none()) return t.borders(width, border_colour(color));
                return t.borders(width);
            },
            "width"_a = 1, "color"_a = nb::none(), keep,
            "The borders `width` pixels wide (1 by default), in `color` (the Canvas colour as it was when the item was added if left out). "
            "The same shape as stroke() of the shapes. A color is a name, '#rrggbb' or a tuple: a number is not one (TypeError), so that "
            "it cannot be taken for the width. ValueError if width < 1.")
        .def(
            "borders", [](regions_item& t, nb::handle color) -> regions_item& { return t.borders(1, border_colour(color)); }, "color"_a, keep,
            "borders(color): one pixel wide, in `color`, the shorthand of borders(1, color). The first argument is the width when it is an int and "
            "the color otherwise (a name, a tuple), so borders(\"red\") and borders(3, \"red\") work and borders(\"red\", 3) is a TypeError.")
        .def("no_borders", [](regions_item& t) -> regions_item& { return t.no_borders(); }, keep, "Draw no borders (the start): undoes an earlier borders(), and the borders of single regions.")
        .def("fill_mean", [](regions_item& t) -> regions_item& { return t.fill_mean(); }, keep,
             "Fill every region with the mean colour of the picture below it, as it is when this item is reached.")
        .def(
            "fill_colorize",
            [](regions_item& t, nb::handle palette) -> regions_item& {
                if (palette.is_valid() && !palette.is_none()) {
                    std::vector<stb::color> colours;
                    for (nb::handle item : palette) colours.push_back(text_colour(item));
                    return t.fill_colorize(std::move(colours));
                }
                return t.fill_colorize();
            },
            "palette"_a = nb::none(), keep,
            "Fill every region with a colour of its own (see RegionMap.colorize), or region r with palette[r % len(palette)]. "
            "ValueError for an empty palette.")
        .def("no_fill", [](regions_item& t) -> regions_item& { return t.no_fill(); }, keep, "Do not fill (the start): undoes a fill_* and the fills of single regions.")
        .def(
            "blend", [](regions_item& t, nb::handle mode) -> regions_item& { return t.blend(to_blend_mode(mode)); }, "mode"_a, keep,
            "How the colours mix: a BlendMode or its name (\"normal\" by default).")
        .def(
            "composite", [](regions_item& t, nb::handle op) -> regions_item& { return t.composite(to_composite_op(op)); }, "op"_a, keep,
            "How the alpha is shared with what is below: a CompositeOp or its name (\"source_over\" by default).")
        .def(
            "opacity", [](regions_item& t, float o) -> regions_item& { return t.opacity(o); }, "opacity"_a, keep,
            "Scales the alpha of the fill and of the borders, 0..1 (1 by default). ValueError outside 0..1.");

    nb::class_<canvas>(
        m, "Canvas",
        "Several texts and shapes on ONE copy of an Image.\n\n"
        "Image.draw_text copies the image on every call; a Canvas copies it once, collects the texts "
        "you add and draws them all in finish(). The Image you pass in is never modified. The "
        "set_*() methods set the defaults for what is added after them; add_text() adds a text and "
        "returns it (a CanvasText), so that text's own font, size, colour, alignment and background "
        "can be set; add_rect(), add_ellipse() and add_line() add shapes (a CanvasShape). Every item "
        "starts again from the Canvas::\n\n"
        "    c = stb.Canvas(img)\n"
        "    c.set_font(font, 48).set_color(\"white\")\n\n"
        "    c.add_text(\"Title\", 20, 20)\n"
        "    c.add_text(\"Sub\", 200, 90).align(\"center\").color(\"#ffcc00\").bg_color(\"red\").padding(10)\n"
        "    c.add_text(\"small\", 20, 200).size(24)\n"
        "    c.add_rect(10, 240, 300, 40).fill(\"#222\").radius(8).stroke(2, \"white\")\n"
        "    c.add_line(0, 300, 400, 300).stroke(3, \"red\")\n\n"
        "    out = c.finish()\n\n"
        "An item takes the defaults as they are when it is added: changing a default later does not "
        "touch items that already exist. Items are drawn in the order they were added (a later one "
        "lands on top). Nothing is drawn or checked before finish(), which raises "
        "ValueError for a text without a font, a bad colour or alignment, plus whatever "
        "Image.draw_text raises. It hands the Image over without a copy; the Canvas and all its "
        "texts raise ValueError afterwards. This is the C++ class stb::canvas, with the same "
        "methods and the same pixels.")
        .def(nb::init<const stb::image&>(), "image"_a)
        .def(
            "set_font",
            [](canvas& c, nb::handle f, std::optional<float> px) -> canvas& {
                if (px) c.set_font(font_of(f), *px);
                else c.set_font(font_of(f));
                return c;
            },
            "font"_a, "pixel_height"_a = nb::none(), nb::rv_policy::none,
            "Default font (and `pixel_height`, if given) for the texts added from now on.")
        .def(
            "set_size", [](canvas& c, float px) -> canvas& { return c.set_size(px); }, "pixel_height"_a,
            nb::rv_policy::none, "Default pixel height for the texts added from now on.")
        .def(
            "set_color", [](canvas& c, nb::handle col) -> canvas& { return c.set_color(text_colour(col)); },
            "color"_a, nb::rv_policy::none,
            "Default colour (int, (r, g, b), (r, g, b, a) or a string) for the texts added from now on.")
        .def(
            "set_align",
            [](canvas& c, const std::string& a) -> canvas& { return c.set_align(text_alignment(a)); },
            "align"_a, nb::rv_policy::none,
            "Default \"left\", \"center\" or \"right\" for the texts added from now on.")
        .def(
            "add_text",
            [](canvas& c, const std::string& text, int x, int y) -> text_item& { return c.add_text(text, x, y); },
            "text"_a, "x"_a = 0, "y"_a = 0, keep,
            "Add `text` at (x, y) with the current defaults and return it (a CanvasText).")
        .def(
            "add_image",
            [](canvas& c, const stb::image& img, int x, int y) -> image_item& { return c.add_image(img, x, y); },
            "image"_a, "x"_a = 0, "y"_a = 0, keep,
            "Add `image` with its top-left corner at (x, y) and return it (a CanvasImage): its blend mode and "
            "opacity can be set. It may hang over the edges. The Canvas keeps its own copy of the pixels.")
        .def(
            "add_regions", [](canvas& c, const stb::region_map& map) -> regions_item& { return c.add_regions(map); }, "regions"_a, keep,
            "Add the regions of a RegionMap and return it (a CanvasRegions): its borders, fill, blend mode and opacity can "
            "be set. The Canvas keeps its own copy of the map. ValueError unless it is the size of the picture.")
        .def(
            "add_rect",
            [](canvas& c, int x, int y, int w, int h) -> shape_item& { return c.add_rect(x, y, w, h); },
            "x"_a, "y"_a, "w"_a, "h"_a, keep,
            "Add a rectangle with the box x, y, w, h, filled with the current colour. Smooth edges, "
            "so a rounded corner (CanvasShape.radius) is not jagged. ValueError if w or h <= 0.")
        .def(
            "add_ellipse",
            [](canvas& c, int x, int y, int w, int h) -> shape_item& { return c.add_ellipse(x, y, w, h); },
            "x"_a, "y"_a, "w"_a, "h"_a, keep,
            "Add an ellipse that fits the box x, y, w, h, filled with the current colour. "
            "ValueError if w or h <= 0.")
        .def(
            "add_line",
            [](canvas& c, int x1, int y1, int x2, int y2) -> shape_item& { return c.add_line(x1, y1, x2, y2); },
            "x1"_a, "y1"_a, "x2"_a, "y2"_a, keep,
            "Add a line of width 1 in the current colour from (x1, y1) to (x2, y2); CanvasShape.stroke() "
            "sets its width and colour. It goes through the centres of the end pixels, so an odd "
            "width stays crisp.")
        .def(
            "finish", [](canvas& c) { return finish_canvas(c); },
            "Draw every text in order and return the Image (no further copy).");

    // Image.draw_text(text, font, pixel_height, x=0, y=0, *, color=0, align="left")
    nb::setattr(
        nb::type<stb::image>(), "draw_text",
        nb::cpp_function(
            [](const stb::image& self, const std::string& text, nb::handle f, float px, int x, int y,
               nb::handle color, const std::string& align, bool wrap) {
                const stb::font fo = font_of(f);
                const stb::color c = text_colour(color);
                const stb::text_align a = text_alignment(align);
                nb::gil_scoped_release release;
                return fo.draw_text(self, text, px, x, y, c, a, wrap);
            },
            nb::name("draw_text"), nb::scope(nb::type<stb::image>()), nb::is_method(), "text"_a, "font"_a,
            "pixel_height"_a, "x"_a = 0, "y"_a = 0, nb::kw_only(),
            "color"_a = "black", "align"_a = "left", "wrap"_a = true,
            "A copy of this Image with `text` drawn on it (multi-line, UTF-8).\n\n"
            "(x, y) is where the text's layout box starts (its top-left corner). With "
            "``align=\"center\"`` or ``\"right\"``, x is instead the horizontal centre or right edge of "
            "every line, so ``img.draw_text(\"a\\nlonger line\", font, 32, 200, 10, align=\"center\")`` "
            "centres both lines on x = 200. Lines that would leave the image are broken at "
            "spaces; pass ``wrap=False`` to keep them whole. What still hangs over the edges is clipped.\n\n"
            "`color` is a Color, (r, g, b), (r, g, b, a) or a string such as \"red\" or "
            "\"#ff8800\" (parsed like stb::color does); the alpha scales the glyph coverage, so a < 255 "
            "gives translucent text. The result has this Image's channel count; on an image with "
            "alpha the text is blended with the usual \"over\" operator.\n\n"
            "Raises ValueError (empty text, bad pixel_height, color or align), LimitError.\n\n"
            ">>> img.draw_text(\"Hello\", font, 32, 10, 10, color=(255, 255, 255))"));
}
