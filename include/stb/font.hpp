#pragma once

// The font engine (TrueType / CFF outlines, the rasterizer, the rectangle packer) lives in
// src/font/ only; `font` hides it behind a pimpl, so no engine type appears in this header.
//
// !!! SECURITY: the font reader checks its bounds, but it has not been fuzzed. Only load
// !!! fonts you trust (your own, or vetted system fonts).

#include <cstddef>
#include <cstdint>
#include "stb/path.hpp"
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <unordered_map>
#include <vector>

#include "stb/export.hpp"
#include "stb/color.hpp"
#include "stb/error.hpp"
#include "stb/image.hpp"
#include "stb/outline.hpp"

namespace stb {

// Vertical metrics in pixels at a given pixel height.
struct font_metrics {
    float ascent = 0;    // above the baseline (positive)
    float descent = 0;   // below the baseline (negative)
    float line_gap = 0;
    float line_height() const noexcept { return ascent - descent + line_gap; }
};

// One rasterised character: an 8-bit coverage mask (1 channel; empty for
// blank glyphs such as space) plus where it sits relative to the pen.
struct glyph {
    image bitmap;
    int x_offset = 0;      // pen -> left edge of the bitmap
    int y_offset = 0;      // baseline -> top edge (negative = above the baseline)
    float advance = 0;     // how far the pen moves afterwards
};

// Where draw_text puts `x` (and how its lines line up): left = x is the left edge of every line,
// center = x is the horizontal centre of every line, right = x is the right edge of every line.
enum class text_align { left, center, right };

namespace detail {
// The widest a line anchored at x can be and stay inside a picture of `width` pixels; 0 (no limit) when the
// anchor leaves no room at all.
inline float room_for_text(int width, int x, text_align align) noexcept {
    const long long right = (long long)width - x;
    const long long room = align == text_align::left ? right
                         : align == text_align::right ? (long long)x
                                                      : 2 * (right < x ? right : (long long)x);
    return room > 0 ? float(room) : 0.0f;
}
}  // namespace detail

struct text_size {
    float width = 0;
    float height = 0;
    int lines = 1;
};

// A rendered line of text. The bitmap covers the layout box (0,0)-(width,
// height) plus any ink overhanging it; (origin_x, origin_y) is the pixel of
// the bitmap where the layout box's top-left corner sits.
struct text_bitmap {
    image bitmap;
    int origin_x = 0;
    int origin_y = 0;
};

// Where one character lives in a glyph atlas, plus the quad offsets a
// renderer needs (relative to the pen at the baseline).
struct atlas_glyph {
    char32_t codepoint = 0;
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;  // pixel rectangle in the atlas
    float xoff = 0, yoff = 0;            // top-left of the quad
    float xoff2 = 0, yoff2 = 0;          // bottom-right of the quad
    float advance = 0;
};

// A packed glyph sheet: one 1-channel image plus the lookup table.
class STB_API atlas {
public:
    atlas(image bitmap, std::vector<atlas_glyph> glyphs);

    const image& bitmap() const noexcept { return bitmap_; }
    const std::vector<atlas_glyph>& glyphs() const noexcept { return glyphs_; }
    // nullptr if the codepoint is not in the atlas.
    const atlas_glyph* find(char32_t codepoint) const noexcept;

private:
    image bitmap_;
    std::vector<atlas_glyph> glyphs_;
    std::unordered_map<char32_t, std::size_t> index_;
};

// ------------------------------------------------------ outlines and font-unit metrics
//
// Everything below is in FONT UNITS, the font's own design grid (font::design_metrics().units_per_em
// per em, 1000 or 2048 usually), with y pointing UP like the font itself and no scaling or hinting
// applied: what a vector renderer needs. To draw at `size` as the em in output units multiply by
// size / units_per_em; to draw at the size draw_text() calls pixel_height (the height from the descent
// to the ascent, see font::metrics) multiply by pixel_height / (ascent - descent). Flip y if the output
// grows downwards.

// Outlines use stb::point and stb::outline_command from stb/outline.hpp, so a glyph outline goes
// straight into a stb::outline (outline::add_commands) and from there to the rasterizer.

// One glyph's horizontal metrics and ink box.
struct glyph_metrics {
    float advance = 0;       // how far the pen moves after the glyph
    float lsb = 0;           // left side bearing: pen -> the glyph's left edge (hmtx)
    float x_min = 0, y_min = 0, x_max = 0, y_max = 0;  // the ink box; all 0 when has_outline is false
    bool has_outline = false;                          // false for a glyph with nothing to draw, e.g. space
};

// The font's vertical metrics and bounding box in font units (font::metrics gives the same
// vertical numbers scaled to pixels).
struct font_design_metrics {
    int units_per_em = 0;
    int ascent = 0;    // above the baseline (positive), hhea
    int descent = 0;   // below the baseline (negative), hhea
    int line_gap = 0;  // hhea
    int x_min = 0, y_min = 0, x_max = 0, y_max = 0;  // the box that holds every glyph (head)
};

// Which kerning a glyph pair gets (font::glyph_kerning).
//   none        no kerning
//   kern_table  the legacy `kern` table only, even when the font also has GPOS
//   automatic   GPOS pair adjustment if the font has GPOS, else the `kern` table (what kerning() and
//               text rendering use)
enum class kerning_mode { none, kern_table, automatic };

// ------------------------------------------------------------------------ shaping
//
// font::shape turns UTF-8 text into the glyphs to draw, in font units like the outline API above,
// so a vector renderer can place them without going through pixels.

// The direction of the paragraph (UAX #9): automatic is that of the first strong letter, which is
// what draw_text does. Forcing it matters for text that starts with a neutral or a number, or when
// the caller knows better (a Persian UI string that opens with a Latin word).
enum class text_direction { automatic, ltr, rtl };

namespace detail {
struct shape_params {  // the settings of a `shaping` builder; the defaults are the documented ones
    text_direction direction = text_direction::automatic;
    kerning_mode kerning = kerning_mode::automatic;
    bool ligatures = true;
};
}  // namespace detail

class shaping;  // the builder that shapes with settings; defined after font
class subsetter;  // the builder that makes a smaller font file; defined after font

// What a shaped glyph is. `glyph == 0` alone does not say: a line break and a character the font has
// no glyph for both have glyph 0.
//   normal      a glyph of the font
//   notdef      a character the font has no glyph for: glyph 0 is the font's ".notdef" glyph, to draw
//   line_break  a '\n': nothing to draw, the caller starts the next line
enum class glyph_kind : std::uint8_t { normal, notdef, line_break };

// One glyph of the result, with the pen implied: a glyph is drawn at (pen.x + x_offset, pen.y +
// y_offset) and the pen then moves right by x_advance. All in font units, y up.
struct shaped_glyph {
    std::uint32_t glyph = 0;    // glyph index of the font (what outline() and glyph_info() take); 0 for a line break or a missing glyph
    std::uint32_t cluster = 0;  // byte offset in the UTF-8 text of the first character this glyph stands for
    float x_advance = 0;        // the glyph's advance plus the kerning to the next glyph; 0 for a mark
    float x_offset = 0;         // mark placement: from the pen to where the glyph is drawn
    float y_offset = 0;
    glyph_kind kind = glyph_kind::normal;
};

// What font::scan reports about one font of a file.
struct font_face_info {
    int index = 0;            // the face's number in its file: 0 for a .ttf / .otf / .woff, 0..n-1 for a .ttc
    std::string family_name;  // UTF-8, as font::family_name() gives it; empty if the font has no name
    bool bold = false;
    bool italic = false;
    int weight = 400;         // OS/2 usWeightClass: 100 thin ... 400 regular ... 700 bold ... 900 black (400 or 700 if the font has none)
    int width = 5;            // OS/2 usWidthClass: 1 ultra-condensed ... 5 normal ... 9 ultra-expanded (5 if the font has none)
    std::string legacy_family_name;  // as font::legacy_family_name() gives it
    // The weights a variable font can be set to (the range of its `wght` axis, rounded; see font::with_weight).
    // Both equal `weight` for a font that has no such axis.
    int weight_min = 400;
    int weight_max = 400;
};

// One design axis of a variable font (its `fvar` table): "wght" (weight, 1..1000), "wdth" (width in percent of
// normal), "ital", "slnt", "opsz", or a font's own axis.
struct font_axis {
    std::string tag;  // four characters
    float min = 0;
    float default_value = 0;
    float max = 0;
};

// How font::system_fonts() (the form without folders) keeps what it learned from the font files of the system, so that the next
// run of a program does not read them all again: a file of its own with, for each font file, the faces in it and the size and
// modification time of the file when it was read. Only files that are new or changed are read again. One setting for the whole
// process, shared by everything in it that uses libstb (a Python program and the libraries it loads see the same one).
struct font_cache_settings {
    bool enabled = true;
    // The folder of the file. Empty: the user's cache folder of the platform (the folder given by $XDG_CACHE_HOME or ~/.cache on
    // Linux, ~/Library/Caches on macOS, %LOCALAPPDATA% on Windows) plus "libstb". A cache that cannot be read or written is
    // not an error: the fonts are scanned as if it was off.
    stb::path directory;
};

// A font face found on the system by font::system_fonts: where it is (open it with
// font::open(path, index)) and what it calls itself.
struct system_font_info : font_face_info {
    stb::path path;
};

// What a font's license (OS/2 fsType) allows when the font is put inside a document such as a PDF. A value that
// reports the bits, with no policy: the program that writes the document decides what to do with them.
class font_embedding {
public:
    enum class level {
        installable,    // no restriction
        restricted,     // the license forbids embedding
        preview_print,  // may be embedded to view and print the document, which is then read-only
        editable        // may be embedded and the document may be edited
    };

    explicit font_embedding(std::uint16_t fs_type = 0) noexcept : fs_type_(fs_type) {}

    // The most restrictive of the level bits that are set (the standard allows only one).
    level permission() const noexcept {
        if (fs_type_ & 0x0002u) return level::restricted;
        if (fs_type_ & 0x0004u) return level::preview_print;
        if (fs_type_ & 0x0008u) return level::editable;
        return level::installable;
    }
    // false when the font says it may only be embedded whole ("no subsetting", bit 8).
    bool subsetting_allowed() const noexcept { return (fs_type_ & 0x0100u) == 0; }
    // true when only the bitmaps of the font may be embedded, not its outlines (bit 9).
    bool bitmap_only() const noexcept { return (fs_type_ & 0x0200u) != 0; }
    // The raw OS/2 fsType.
    std::uint16_t fs_type() const noexcept { return fs_type_; }

private:
    std::uint16_t fs_type_;
};

// A TrueType/OpenType font. Cheap to copy (copies share one immutable
// parsed font) and safe to use from many threads at once.
//
// Text arguments are UTF-8; '\n' starts a new line. Characters the font has
// no glyph for render as its ".notdef" glyph (check with has_glyph()).
class STB_API font {
public:
    static constexpr float max_pixel_height = 2048.0f;

    // Takes ownership of the file contents. `index` selects a face inside a
    // .ttc collection. A WOFF 1.0 file (.woff) is unpacked to the font it holds, in memory, and
    // read like any other (it has one face, so `index` must be 0); WOFF2 is not supported.
    // Throws invalid_argument (index < 0), decode_error (a damaged or WOFF2 file), limit_error
    // (a WOFF that would unpack to more than 512 MiB).
    static font from_memory(std::vector<std::uint8_t> data, int index = 0);
    // Also throws io_error / limit_error.
    static font open(const stb::path& path, int index = 0);

    // pixel_height is the height in pixels from the font's descent to its ascent (hhea ascent minus
    // descent, which is the em only in fonts where the two happen to be equal), in (0, max_pixel_height];
    // so ascent - descent of the result is pixel_height. anything else throws invalid_argument.
    font_metrics metrics(float pixel_height) const;
    bool has_glyph(char32_t codepoint) const;
    // Every Unicode scalar value the font maps to a real glyph (glyph 0, .notdef, does not count), ascending:
    // exactly the code points for which has_glyph() is true, without asking all 1.1 million of them.
    std::vector<char32_t> codepoints() const;
    float advance(char32_t codepoint, float pixel_height) const;
    // Kerning (kern table or GPOS pair adjustment) in pixels, usually <= 0.
    float kerning(char32_t left, char32_t right, float pixel_height) const;

    glyph render_glyph(char32_t codepoint, float pixel_height) const;

    // ---- glyph-index API: outlines and metrics in font units (see the section above the class).
    // The glyph indices are the font's own, the ones shape_glyphs() returns. An index at or past
    // glyph_count() is not a glyph: these functions give an empty outline, zero metrics and no
    // kerning for it instead of throwing, so they are safe in a loop over untrusted indices.

    // The glyph of a character; 0 (".notdef") if the font has none (has_glyph() tells). Throws
    // invalid_argument for a code point above U+10FFFF.
    std::uint32_t glyph_index(char32_t codepoint) const;
    std::uint32_t glyph_count() const noexcept;
    glyph_metrics glyph_info(std::uint32_t glyph) const;
    font_design_metrics design_metrics() const noexcept;

    // What the font's license says about putting it inside a document (OS/2 fsType); installable if the font has
    // no OS/2 table. libstb only reports it: whether to embed is the caller's decision.
    font_embedding embedding() const noexcept;

    // The outline of a glyph: every contour is move_to ... close, in the font's own point order and
    // curve types (quad_to for TrueType, cubic_to for CFF). Empty for a glyph with no outline. The
    // second form fills `out` (cleared first, its capacity kept), for drawing many glyphs without an
    // allocation each.
    std::vector<outline_command> outline(std::uint32_t glyph) const;
    void outline(std::uint32_t glyph, std::vector<outline_command>& out) const;

    // Kerning between two glyphs, in font units (usually <= 0). kerning() is the same for characters
    // and in pixels, always in automatic mode.
    float glyph_kerning(std::uint32_t left, std::uint32_t right, kerning_mode mode = kerning_mode::automatic) const noexcept;

    // How many fonts a file holds: 1 for a .ttf / .otf / .woff, the number of faces for a .ttc
    // collection (font::from_memory / open take an index below it). It does not check that every
    // face is usable, nor unpack a WOFF. Throws decode_error if the data is none of these (or is
    // WOFF2), io_error / limit_error for a path.
    static int face_count(const std::vector<std::uint8_t>& data);
    static int face_count(const stb::path& path);

    // ---- names and style: read from the tables name, OS/2 and head, so they cost nothing to open.

    // The family the font belongs to, UTF-8 ("DejaVu Sans"): the typographic family (name id 16) if
    // the font has one, else the family (id 1). English (Windows platform) is preferred, then any
    // other language, then the Unicode and Mac platforms. Empty if the font has no name.
    std::string family_name() const;
    // The family as a program that knows only four styles (regular, bold, italic, bold italic) lists it: name id 1
    // ("DejaVu Sans Light", "Inter Light"), where family_name() gives the typographic family ("DejaVu Sans",
    // "Inter"). The same as family_name() when the font has no id 16 (or no id 1). A CSS font-family that names
    // a weight or width ("font-family: Inter Light") means this one. Empty if the font has no name.
    std::string legacy_family_name() const;
    // OS/2 fsSelection (bold; italic or oblique); a font without an OS/2 table (or with one too
    // short to have fsSelection) is judged by head.macStyle.
    bool is_bold() const noexcept;
    bool is_italic() const noexcept;
    // OS/2 usWeightClass (1..1000, 400 regular, 700 bold) and usWidthClass (1..9, 5 normal, 4 semi-condensed):
    // what tells "DejaVu Sans", "DejaVu Sans ExtraLight" and "DejaVu Sans Condensed Bold" apart when they share the
    // family name. A font without an OS/2 table (or with a value outside the range) gives 700 or 400 by is_bold()
    // and 5.
    // For a variable font, weight() is the current value of its `wght` axis (the default instance's until
    // with_weight / with_variation change it), rounded.
    int weight() const noexcept;
    int width() const noexcept;

    // ---- variable fonts (TrueType outlines with `gvar`; the weight, width and other axes of OpenType font
    // variations). A font that is not variable has no axes and is returned unchanged by with_weight.
    //
    // The design axes, empty for a font that is not variable.
    std::vector<font_axis> axes() const;
    // A font with the axis `tag` set to `value` (clamped to the axis's range) and every other axis as it is in
    // this one. Shares the file bytes with this font; outlines, advances and glyph boxes follow the new
    // coordinates. Kerning (GPOS), the vertical metrics (MVAR) and left side bearings stay those of the default
    // instance. Throws invalid_argument if the font has no axis `tag` (or `tag` is not four characters).
    font with_variation(std::string_view tag, float value) const;
    // with_variation("wght", weight) if the font has a weight axis, else this font unchanged. CSS weights
    // (400 regular, 700 bold) are the axis's own units.
    font with_weight(int weight) const;

    // ---- fallback fonts. A font with no glyph for a character is not enough for mixed text (Persian and Latin,
    // emoji, CJK): the result of a.with_fallback(b) draws each character with the first of a, b, and the fonts
    // already chained to either, that has a glyph for it. It is a font like any other: measure, wrap, render, draw_text,
    // the canvas and with_variation (which keeps the chain) all use the fallbacks. Spaces, digits, marks and joiners
    // stay with the font of the character before them when it has them, so a word is not cut in two fonts. A character
    // no font has is drawn as the first font's .notdef. Every font draws at the same pixel_height; the lines are as
    // high as the first font says. Text that the first font covers completely is laid out exactly as before.
    // shape(), shape_glyphs(), outline(), glyph_index() and the other per-glyph calls use the first font only (a glyph
    // index belongs to one font). Throws invalid_argument for more than max_fallbacks fonts in the chain.
    static constexpr std::size_t max_fallbacks = 16;
    font with_fallback(const font& other) const;

    // One entry per font of a file (a .ttc gives one for each of its faces), read from the name,
    // OS/2 and head tables alone: no cmap, outlines or metrics are parsed, and a file on disk is
    // mapped, not read. A face that is not a font (no head and no OS/2 table) is left out. Throws
    // decode_error if the data is none of .ttf / .otf / .ttc / .woff (or is WOFF2), io_error /
    // limit_error for a path.
    static std::vector<font_face_info> scan(const std::vector<std::uint8_t>& data);
    static std::vector<font_face_info> scan(const stb::path& path);

    // The folders where the operating system keeps its fonts, the ones that exist: on Linux
    // /usr/share/fonts, /usr/local/share/fonts, the XDG data folders' fonts, ~/.fonts; on macOS
    // /System/Library/Fonts, /Library/Fonts, ~/Library/Fonts; on Windows %WINDIR%\Fonts and
    // %LOCALAPPDATA%\Microsoft\Windows\Fonts; on Android /system/fonts.
    static std::vector<stb::path> system_font_dirs();
    // Every face of every font file (.ttf .otf .ttc .otc .woff, any case) under system_font_dirs(),
    // sorted by path and index. Files that cannot be read or are not fonts are skipped, so one
    // damaged file does not hide the others. The second form looks in the given folders instead
    // (subfolders too), for an application's own font folder.
    static std::vector<system_font_info> system_fonts();
    static std::vector<system_font_info> system_fonts(const std::vector<stb::path>& dirs);

    // The cache of system_fonts() (see font_cache_settings): what is in use now (a copy), changing it for the whole process,
    // the file it is in (empty when the settings leave nowhere to put it), and deleting that file (true when it is gone).
    // Thread-safe. The form of system_fonts() with folders never reads or writes it.
    static font_cache_settings cache_settings();
    static void set_cache_settings(const font_cache_settings& settings);
    static stb::path cache_file();
    static bool clear_cache();

    // Throws invalid_argument on malformed UTF-8.
    // With max_width > 0 the size is that of wrap(utf8, pixel_height, max_width).
    text_size measure(std::string_view utf8, float pixel_height, float max_width = 0) const;

    // `utf8` with line breaks put in so that no line is wider than max_width pixels (0: returned as it is).
    // Lines break at spaces only (never at a zero width non-joiner); the spaces at a break are dropped, and a
    // word wider than max_width stays whole on its own line. A '\n' still ends a line. A line that would read in
    // the other direction than its paragraph (say, one that starts with a Latin word in Persian text) starts
    // with an invisible RLM or LRM. Throws invalid_argument on malformed UTF-8 or a negative or NaN max_width.
    std::string wrap(std::string_view utf8, float pixel_height, float max_width) const;

    // Shapes `utf8` into positioned glyphs in VISUAL order (left to right on the page), in font
    // units with y up. It makes the same decisions as draw_text (and shape_glyphs): joined letter
    // shapes, ligatures and the other GSUB features of the font, mirrored brackets, the
    // right-to-left order, and kerning; what differs is that nothing is rounded to pixels.
    //
    //   - cluster says where a glyph came from, so a caller can map a glyph back to the text (a caret,
    //     a selection, a link). It is the byte offset of the first character the glyph stands for:
    //     a ligature takes the offset of its first letter, and in a right-to-left run the offsets
    //     go down as the glyphs go right. A character that no glyph carries on its own (the second
    //     letter of a ligature) is the part of the text between one cluster and the next one in
    //     text order. Zero width joiners and the other invisible bidi controls disappear from a
    //     right-to-left line, and '\r' always does; no glyph names them.
    //   - A '\n' is a glyph with glyph 0, no advance and a cluster of its own: the caller starts the
    //     next line (its pitch is design_metrics() ascent - descent + line_gap) and the pen goes
    //     back to 0. Each line is shaped and ordered on its own.
    //   - Kerning (options.kerning) is added to the advance of the first glyph of the pair, so the
    //     pen needs nothing else. Marks (the harakat of Arabic script) take no advance and do not
    //     break a pair and are placed with x_offset and y_offset. Where the font's GPOS (features
    //     mark and mkmk: mark to base, to ligature and to mark) has an anchor for the mark, that
    //     decides, as in other shapers; any other mark is centred on the ink of the letter before
    //     it and stacked above or below it.
    //   - glyph_kind says what a glyph with glyph 0 is: a line break or a missing character.
    //
    // Throws invalid_argument on malformed UTF-8, limit_error for text over 4 GiB.
    // With the defaults (direction automatic, kerning automatic, ligatures on); for anything else see `shaping`.
    std::vector<shaped_glyph> shape(std::string_view utf8) const;

    // The glyphs of the part [begin, end) of `utf8` (byte offsets), shaped as a part of the whole text:
    // the direction, the joining shape of a letter at the edge of the part, ligatures and kerning
    // across it are those of the whole run, so the parts of a text that is drawn in pieces (a span
    // with another colour or weight) fit together. `cluster` is still a byte offset in all of
    // `utf8`, and the glyphs come in the order they have in shape(utf8). A glyph belongs to the
    // part its cluster is in: a ligature of letters on both sides of `begin` is in the part with
    // its first letter. The advance of the last glyph of a part includes the kerning to the first
    // glyph of the next one.
    // Throws invalid_argument if begin > end, end > utf8.size(), or begin or end is inside a UTF-8
    // sequence (and as shape() does).
    std::vector<shaped_glyph> shape(std::string_view utf8, std::size_t begin, std::size_t end) const;

    // The glyph indices of the font that `utf8` is drawn with, in visual order ('\n' is 0 and
    // starts a new line). This is what shaping decides: joined letter shapes, ligatures, mirrored
    // brackets and the right-to-left order. For diagnostics and tests; marks follow their letter.
    std::vector<std::uint32_t> shape_glyphs(std::string_view utf8) const;
    // Single 1-channel coverage image of the whole text. Throws
    // invalid_argument (malformed UTF-8, or empty text), limit_error
    // (result would exceed max_bytes).
    text_bitmap render(std::string_view utf8, float pixel_height,
                       std::size_t max_bytes = std::size_t(1) << 28) const;

    // A copy of `dst` with `utf8` drawn on it in `text_color`. The colour's alpha scales the glyph
    // coverage, so color(255, 255, 255, 128) gives translucent text ("red"_c and color("#ff8800")
    // work too). With `wrap` (the default) a line that would leave `dst` is broken (see wrap()); a word
    // wider than the room stays whole and is clipped. (x, y) is where the text's layout box starts (its top-left corner); with
    // text_align::center or right, `x` is instead the centre or right edge of each line (see
    // text_align). The text may hang over the edges and is clipped. `dst` may have 1 to 4
    // channels: gray gets the luminance of the colour, and alpha is blended with the usual "over"
    // operator (see image::composite). Throws what render() throws, plus invalid_argument for an
    // empty `dst`.
    image draw_text(const image& dst, std::string_view utf8, float pixel_height, int x, int y,
                    const color& text_color = color(), text_align align = text_align::left, bool wrap = true) const;
    // The same, drawn into `dst` itself (no copy; see image::blend).
    void draw_text_in_place(image& dst, std::string_view utf8, float pixel_height, int x, int y,
                            const color& text_color = color(),
                            text_align align = text_align::left, bool wrap = true) const;

    // Packs the given characters (duplicates ignored) into one width x height
    // sheet with `padding` pixels between glyphs. Throws limit_error if they
    // do not all fit.
    atlas make_atlas(std::u32string_view codepoints, float pixel_height, int width, int height,
                     int padding = 1) const;

    // Opaque pimpl (holds the font file bytes and the parsed font face). Public
    // only so that helpers in font.cpp can name it; it is incomplete here, so
    // nothing outside stb_core can look inside.
    struct impl;

private:
    explicit font(std::shared_ptr<const impl> p) noexcept : impl_(std::move(p)) {}
    std::vector<shaped_glyph> shape_with(std::string_view utf8, std::size_t begin, std::size_t end, const detail::shape_params& options) const;
    friend class shaping;
    friend class subsetter;

    std::shared_ptr<const impl> impl_;
};

// Shapes text with settings (see font::shape for what shaping does). The font and the text are the main parameters and go in
// the constructor; every other setting is a call that returns the builder, so they chain in any order and run() shapes:
//
//     auto glyphs = stb::shaping(font, "فارسی and Latin").direction(stb::text_direction::rtl).kerning(stb::kerning_mode::none).run();
//     auto part   = stb::shaping(font, text).range(6, 11).ligatures(false).run();
//
// The font and the text are not copied: both must outlive the builder (a std::string temporary is refused at compile time).
// A bad value throws invalid_argument at the call that gives it (the part's offsets at range(); a part that starts or ends
// inside a UTF-8 sequence, and malformed UTF-8, at run()).
class STB_API shaping {
public:
    shaping(const font& f, std::string_view utf8);
    // A std::string temporary would leave the builder with a dangling view: refused at compile time. A string literal, a
    // named string and a string_view are fine (a template, so that a const char* is not also a candidate for std::string&&).
    template <class S, std::enable_if_t<std::is_same_v<S, std::string>, int> = 0>
    shaping(const font&, S&&) = delete;

    // The part [begin, end) of the text (byte offsets) is shaped as a part of the whole text; see font::shape(utf8, begin, end).
    // Default: the whole text. Throws invalid_argument if begin > end or end > the size of the text.
    shaping& range(std::size_t begin, std::size_t end) &;
    // The direction of the paragraph (default automatic).
    shaping& direction(text_direction d) &;
    // Kerning (default automatic).
    shaping& kerning(kerning_mode k) &;
    // false: the optional ligature features of the font (liga, clig) do not run, so ligatures such as "fi" or the Allah
    // glyph stay as separate letters. The required ones (rlig: lam + alef) and the joining shapes always do: without them
    // Arabic script is wrong, not plain (default true).
    shaping& ligatures(bool on) &;

    // The same on a temporary, so that a chain starting from the constructor works.
    shaping&& range(std::size_t begin, std::size_t end) && { range(begin, end); return std::move(*this); }
    shaping&& direction(text_direction d) && { direction(d); return std::move(*this); }
    shaping&& kerning(kerning_mode k) && { kerning(k); return std::move(*this); }
    shaping&& ligatures(bool on) && { ligatures(on); return std::move(*this); }

    // Does the work; can be called again. Throws what font::shape throws.
    std::vector<shaped_glyph> run() const;

private:
    const font* font_;
    std::string_view text_;
    std::size_t begin_ = 0;
    std::size_t end_;
    detail::shape_params p_;
};

// A font file that holds some of the glyphs of another font, made by subsetter.
class STB_API font_subset {
public:
    // new_index() of a glyph that is not in the subset.
    static constexpr std::uint32_t absent = 0xFFFFFFFFu;

    // A complete .ttf with one face: glyph, metric and hinting tables, and an empty character map. It has no
    // layout tables (GSUB, GPOS, kern) and no name: shape the text with the original font first, then write the
    // glyph indices from new_index().
    const std::vector<std::uint8_t>& data() const noexcept { return data_; }
    // How many glyphs it holds; the new indices are 0 .. glyph_count() - 1, and new index 0 is .notdef.
    std::uint32_t glyph_count() const noexcept { return static_cast<std::uint32_t>(kept_.size()); }
    // The index in the subset of a glyph of the original font, or `absent`. The glyphs keep their order.
    std::uint32_t new_index(std::uint32_t old_index) const noexcept;

private:
    friend class subsetter;
    std::vector<std::uint8_t> data_;
    std::vector<std::uint32_t> kept_;  // the old index of each glyph, ascending
};

// Makes a font file with only the glyphs a document uses (what a PDF embeds), with settings. The font goes in the
// constructor, the glyphs are calls that return the builder, and run() makes the subset:
//
//     stb::subsetter s(font);
//     if (s.supported()) {
//         for (auto g : used_glyphs) s.glyph(g);
//         stb::font_subset sub = s.run();   // sub.data() is the file, sub.new_index(g) the glyph's number in it
//     }
//
// The glyphs are numbered again. Glyph 0 (.notdef) and the parts of every composite glyph are added by run().
// A subset of a font whose license forbids it is the caller's to avoid: see font::embedding().
class STB_API subsetter {
public:
    // Keeps a copy of the font (cheap: the bytes are shared).
    explicit subsetter(const font& f);

    // true when the font has TrueType outlines (glyf) and no variation applied. A variable font at its default
    // axes works (the subset is its default instance); with_weight / with_variation make it unsupported, and so does
    // CFF. ponytail: those two are the next steps (an instance would need its outlines written out, CFF its own subsetter).
    bool supported() const noexcept;

    // A glyph to keep (a duplicate does nothing). Throws invalid_argument for an index at or past font::glyph_count().
    subsetter& glyph(std::uint32_t index) &;
    subsetter& glyphs(const std::vector<std::uint32_t>& indices) &;
    subsetter&& glyph(std::uint32_t index) && { glyph(index); return std::move(*this); }
    subsetter&& glyphs(const std::vector<std::uint32_t>& indices) && { glyphs(indices); return std::move(*this); }

    // Does the work; can be called again. Throws stb::error if !supported(), decode_error if the glyph data is damaged
    // (a composite glyph that names a glyph the font does not have).
    font_subset run() const;

private:
    font font_;
    std::vector<std::uint32_t> glyphs_;
};

// ---------------------------------------------------------------- estimates
//
// Rough text size WITHOUT a font file, for layout code that only needs to know how much room a
// string takes (label boxes, SVG sizing, tests that must give the same numbers on every
// machine). Advance widths come from fixed tables of three metric-compatible families:
//   sans  ~ Arial / Helvetica      serif ~ Times New Roman      mono ~ Courier New
// (derived from Liberation Sans / Serif / Mono, SIL OFL; no font is bundled).
//
// It is an estimate: no kerning, no shaping, no bold or italic. Basic Latin, Latin-1 and common
// punctuation use the table; CJK, Hangul, fullwidth forms and emoji count as 1 em; combining
// marks and control characters as 0; any other character (Cyrillic, Greek, Arabic, ...) gets the
// family's average letter width, so such text is only roughly right. For exact numbers load a
// real font and use font::measure.

enum class font_family { sans, serif, mono };

// Vertical metrics at `pixel_height` (the em height; same meaning as font::metrics).
// Throws invalid_argument unless 0 < pixel_height <= font::max_pixel_height.
STB_API font_metrics estimate_metrics(float pixel_height, font_family family = font_family::sans);

// Same result type and line rules as font::measure ('\n' starts a new line, '\r' is ignored).
// Throws invalid_argument on malformed UTF-8 or a bad pixel_height.
STB_API text_size estimate_text(std::string_view utf8, float pixel_height,
                        font_family family = font_family::sans);

}  // namespace stb
