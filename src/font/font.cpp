#include "stb/font.hpp"

#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstdint>
#include "stb/path.hpp"
#include <memory>
#include <map>
#include <mutex>
#include <unordered_map>
#include <stdexcept>
#include <string>
#include <set>
#include <unordered_set>
#include <utility>

#if defined(__unix__) || defined(__APPLE__)
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#define STB_FONT_HAVE_MMAP 1
#endif

#include "font/font_cache.hpp"
#include "util/file.hpp"
#include "stb/parallel.hpp"
#include "stb/rtl.hpp"
#include "font/shaper/text_shaper.hpp"
#include "font/shaper/bidi.hpp"
#include "stb/util.hpp"

#include "font/truetype/truetype.hpp"
#include "font/woff.hpp"
#include "util/log.hpp"

namespace stb {

// ------------------------------------------------------------------ pimpl

// The font file's bytes: either owned memory or a read-only mapping of the file.
// The face points into this, so it is never moved after init.
struct font_bytes {
    std::vector<std::uint8_t> owned;
    const std::uint8_t* ptr = nullptr;
    std::size_t len = 0;
#ifdef STB_FONT_HAVE_MMAP
    void* map = nullptr;
#endif

    font_bytes() = default;
    font_bytes(const font_bytes&) = delete;
    font_bytes& operator=(const font_bytes&) = delete;
    font_bytes(font_bytes&&) = delete;  // `ptr` points into `owned` or the mapping
    font_bytes& operator=(font_bytes&&) = delete;
    ~font_bytes() {
#ifdef STB_FONT_HAVE_MMAP
        if (map) ::munmap(map, len);
#endif
    }

    void own(std::vector<std::uint8_t> v) {
#ifdef STB_FONT_HAVE_MMAP
        if (map) {  // the bytes replace a mapping (a WOFF file unpacked to its sfnt)
            ::munmap(map, len);
            map = nullptr;
        }
#endif
        owned = std::move(v);
        ptr = owned.data();
        len = owned.size();
    }

#ifdef STB_FONT_HAVE_MMAP
    // Maps the file instead of reading it: opening a 750 KB font costs a few
    // microseconds, and only the pages the font reader actually touches are paged in.
    // Returns false (caller falls back to reading) on any problem, including the
    // empty / over-2-GiB files read_file reports a proper error for.
    bool map_file(const stb::path& path) {
        const int fd = ::open(path.c_str(), O_RDONLY);
        if (fd < 0) return false;
        struct stat st;
        const bool ok = ::fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0 && st.st_size <= INT_MAX;
        void* m = ok ? ::mmap(nullptr, static_cast<std::size_t>(st.st_size), PROT_READ, MAP_PRIVATE, fd, 0) : MAP_FAILED;
        ::close(fd);
        if (m == MAP_FAILED) return false;
        map = m;
        ptr = static_cast<const std::uint8_t*>(m);
        len = static_cast<std::size_t>(st.st_size);
        return true;
    }
#endif
};

struct font::impl {
    font_bytes data;
    truetype::face face;
    int index = 0;
    // A font made by with_variation has no bytes of its own: its face reads those of `base`, which it keeps alive.
    std::shared_ptr<const impl> base;
    // with_fallback: the fonts that draw the characters this one has no glyph for, in order (never a font with its own
    // fallbacks: the chain is flattened when it is made, so there is no cycle).
    std::vector<std::shared_ptr<const impl>> fallbacks;

    float scale(float pixel_height) const { return face.scale_for_pixel_height(pixel_height); }

    // The outline commands of every glyph asked for so far (font::outline): parsing a glyph is the costly part of drawing
    // text, and a page asks for the same few glyphs again and again. ponytail: unbounded, at most one entry per glyph of
    // the font; bound it (LRU) if a caller ever walks every glyph of a large CJK font.
    mutable std::mutex outline_mutex;
    mutable std::unordered_map<std::uint32_t, std::vector<outline_command>> outline_cache;

    // The font's GSUB data for Arabic script, parsed the first time right-to-left text is shaped.
    const arabic_layout& arabic() const {
        std::call_once(arabic_once_, [this] {
            arabic_ = arabic_layout::build(face.file(), std::uint32_t(face.font_start()));
        });
        return arabic_;
    }

private:
    mutable std::once_flag arabic_once_;
    mutable arabic_layout arabic_;
};

namespace {

void check_px(float px) {
    if (!(px > 0.0f) || px > font::max_pixel_height)  // also rejects NaN
        throw std::invalid_argument(sformat("pixel_height must be in (0, %d]", int(font::max_pixel_height)));
}

int check_cp(char32_t cp) {
    if (cp > 0x10FFFF) throw std::invalid_argument("code point out of range");
    return static_cast<int>(cp);
}

// One pass over the text: where every glyph's pen and baseline are.
struct layout {
    struct item {
        int gid;         // glyph index in the font `font`
        float x;         // pen position
        float baseline;
        const font::impl* owner;  // the font of this glyph: the text's own, or one of its fallbacks
    };
    std::vector<item> items;
    float width = 0;
    float height = 0;
    int lines = 1;
};

// The shaper's view of a font.
class font_glyphs final : public glyph_source {
public:
    explicit font_glyphs(const font::impl& f) : f_(f) {}
    std::uint32_t glyph(char32_t cp) const override {
        return cp > 0x10FFFF ? 0 : std::uint32_t(f_.face.glyph_index(int(cp)));
    }
    const arabic_layout* arabic() const override { return &f_.arabic(); }

private:
    const font::impl& f_;
};

struct shaped_glyph_of {
    visual_glyph g;
    const font::impl* owner;
};

// Characters that go with the one before them whatever the font: line breaks and the invisible joiners and marks.
bool stays_with_previous(char32_t cp) {
    return cp == U'\n' || cp == U'\r' || (cp >= 0x200B && cp <= 0x200F) || cp == 0x061C || cp == 0x2060 ||
           (cp >= 0xFE00 && cp <= 0xFE0F);
}

// The font of each character: the first of `chain` with a glyph for it. A character without a strong direction (a
// space, a digit, a mark) stays with the font before it when that one has it, so words and marks are not cut.
// Nothing has a glyph: the first font, which draws its .notdef.
std::size_t pick_font(const std::vector<const font::impl*>& chain, char32_t cp, std::size_t previous) {
    if (stays_with_previous(cp)) return previous;
    const bidi::cls c = bidi::classify(cp);
    const bool strong = c == bidi::cls::L || c == bidi::cls::R || c == bidi::cls::AL;
    const int icp = cp > 0x10FFFF ? 0 : int(cp);
    if (!strong && chain[previous]->face.glyph_index(icp) != 0) return previous;
    for (std::size_t i = 0; i < chain.size(); ++i)
        if (chain[i]->face.glyph_index(icp) != 0) return i;
    return 0;
}

// The glyphs of `logical` in visual order. With fallback fonts, a line is cut into runs of one font, each run is
// shaped by its own font (joining, GSUB, GPOS) as a line of its own, and the runs are put in the order of the
// bidirectional algorithm: left to right in a left-to-right paragraph, the other way round in a right-to-left one, and
// a stretch of right-to-left runs reversed. ponytail: runs are ordered as wholes (UAX #9 would look at each character),
// and a Persian word cut in two fonts is not joined across the cut.
std::vector<shaped_glyph_of> shape_text(const font::impl& f, const std::u32string& logical) {
    std::vector<shaped_glyph_of> out;
    std::vector<const font::impl*> chain{&f};
    for (const auto& fb : f.fallbacks) chain.push_back(fb.get());

    std::vector<std::size_t> pick(logical.size());
    bool fallback_used = false;
    for (std::size_t i = 0, prev = 0; i < logical.size() && chain.size() > 1; ++i) {
        prev = pick[i] = pick_font(chain, logical[i], prev);
        fallback_used = fallback_used || prev != 0;
    }
    if (!fallback_used) {
        for (const visual_glyph& g : text_shaper(font_glyphs(f)).shape(logical)) out.push_back({g, &f});
        return out;
    }

    struct run {
        std::size_t begin, end, font;
        bool rtl;       // where the run is placed
        bool base_rtl;  // the direction it is shaped in
    };
    for (std::size_t line = 0; line <= logical.size();) {
        std::size_t stop = logical.find(U'\n', line);
        if (stop == std::u32string::npos) stop = logical.size();
        std::vector<run> runs;
        for (std::size_t i = line; i < stop;) {
            std::size_t j = i;
            while (j < stop && pick[j] == pick[i]) ++j;
            runs.push_back({i, j, pick[i], false, false});
            i = j;
        }
        // The first strong character decides the direction of the paragraph.
        bool paragraph_rtl = false;
        for (std::size_t i = line; i < stop; ++i) {
            const bidi::cls c = bidi::classify(logical[i]);
            if (c == bidi::cls::L || c == bidi::cls::R || c == bidi::cls::AL) {
                paragraph_rtl = c != bidi::cls::L;
                break;
            }
        }
        // A run of right-to-left letters only is placed right to left, one of left-to-right letters only left to
        // right; a run with both, or with neither, goes the way of the paragraph.
        // A run of one direction is shaped in the direction its trailing spaces belong to: that of the letters on both
        // sides of them if they agree, else the paragraph's (UAX #9 N1, N2).
        for (std::size_t k = 0; k < runs.size(); ++k) {
            run& r = runs[k];
            bool has_l = false, has_r = false;
            for (std::size_t i = r.begin; i < r.end; ++i) {
                const bidi::cls c = bidi::classify(logical[i]);
                has_l = has_l || c == bidi::cls::L;
                has_r = has_r || c == bidi::cls::R || c == bidi::cls::AL;
            }
            r.rtl = has_r == has_l ? paragraph_rtl : has_r;
            r.base_rtl = paragraph_rtl;
            if (has_r != has_l) {
                bool next_rtl = paragraph_rtl;
                for (std::size_t i = r.end; i < stop; ++i) {
                    const bidi::cls c = bidi::classify(logical[i]);
                    if (c == bidi::cls::L || c == bidi::cls::R || c == bidi::cls::AL) {
                        next_rtl = c != bidi::cls::L;
                        break;
                    }
                }
                if (next_rtl == r.rtl) r.base_rtl = r.rtl;
            }
        }
        // Stretches of runs with the same direction, in the order they are drawn.
        std::vector<std::pair<std::size_t, std::size_t>> stretches;  // [first, last) in `runs`
        for (std::size_t i = 0; i < runs.size();) {
            std::size_t j = i;
            while (j < runs.size() && runs[j].rtl == runs[i].rtl) ++j;
            stretches.push_back({i, j});
            i = j;
        }
        if (paragraph_rtl) std::reverse(stretches.begin(), stretches.end());
        for (const auto& [a, b] : stretches) {
            std::vector<const run*> ordered;
            for (std::size_t k = a; k < b; ++k) ordered.push_back(&runs[k]);
            if (runs[a].rtl) std::reverse(ordered.begin(), ordered.end());
            for (const run* r : ordered) {
                const font::impl& rf = *chain[r->font];
                shaper_options opt;
                opt.direction = r->base_rtl ? bidi::base_dir::rtl : bidi::base_dir::ltr;
                for (const visual_glyph& g :
                     text_shaper(font_glyphs(rf)).shape(std::u32string_view(logical).substr(r->begin, r->end - r->begin), opt))
                    out.push_back({g, &rf});
            }
        }
        if (stop < logical.size()) out.push_back({visual_glyph{0, U'\n', std::uint32_t(stop)}, &f});
        line = stop + 1;
    }
    return out;
}

layout do_layout(const font::impl& f, const std::u32string& logical, float px) {
    // Glyphs in visual order: right-to-left lines (Persian, Arabic, ...) are joined, substituted
    // with the font's GSUB features and reordered; other text is one glyph per character.
    const std::vector<shaped_glyph_of> glyphs = shape_text(f, logical);
    const float ps = f.scale(px);  // the lines are as high as this font says, whatever draws the glyphs
    int asc = 0, desc = 0, gap = 0;
    f.face.v_metrics(asc, desc, gap);
    const float ascent = asc * ps;
    const float line_h = (asc - desc + gap) * ps;

    // A mark the font's GPOS has no anchor for (harakat in a font without mark attachment) is
    // centred on the ink of the letter before it and stacked above or below its ink box. `base` is
    // that letter.
    struct ink_box { bool valid = false; float cx = 0, top = 0, bottom = 0; } base;
    const float mark_gap = 0.05f * px;

    layout lay;
    float x = 0;
    int line = 0;
    int prev = 0;
    bool has_prev = false;
    float base_x = 0;  // the pen where the last glyph that takes room was put: GPOS marks hang on it
    bool prev_kerned = false;  // the last glyph's kerning is the font's GPOS lookups (see visual_glyph::kerned)
    const font::impl* prev_font = &f;
    for (const shaped_glyph_of& sh : glyphs) {
        const visual_glyph& sg = sh.g;
        const font::impl& cf = *sh.owner;
        const float s = cf.scale(px);
        if (&cf != prev_font) {  // glyph indices, kerning and marks mean something only inside one font
            prev_font = &cf;
            has_prev = false;
            base.valid = false;
        }
        if (sg.cp == U'\n' && sg.gid == 0) {
            lay.width = std::max(lay.width, x);
            x = 0;
            ++line;
            has_prev = false;
            base.valid = false;
            continue;
        }
        if (sg.cp == U'\r') continue;
        const int gid = int(sg.gid);
        const float baseline = ascent + line * line_h;
        if (sg.attached && has_prev) {  // placed by the font's GPOS: takes no room, breaks no pair
            lay.items.push_back({gid, base_x + float(sg.mark_x + sg.shift_x) * s, baseline - float(sg.mark_y + sg.shift_y) * s, &cf});
            continue;
        }
        const truetype::box ink = cf.face.bitmap_box(gid, s, s);
        const int bx0 = ink.x0, by0 = ink.y0, bx1 = ink.x1, by1 = ink.y1;
        const bool has_ink = bx1 > bx0 && by1 > by0;
        if (base.valid && has_ink && is_arabic_mark(sg.cp)) {
            float dy;
            if (is_arabic_mark_below(sg.cp)) {
                dy = (base.bottom + mark_gap) - float(by0);
                base.bottom = float(by1) + dy;
            } else {
                dy = (base.top - mark_gap) - float(by1);
                base.top = float(by0) + dy;
            }
            lay.items.push_back({gid, base.cx - 0.5f * float(bx0 + bx1), baseline + dy, &cf});
            continue;  // a mark takes no room and does not break kerning
        }
        int adv = 0, lsb = 0;
        cf.face.h_metrics(gid, adv, lsb);
        if (is_arabic_mark(sg.cp)) {  // a mark without a letter to sit on: where it is, with no room
            lay.items.push_back({gid, x + float(sg.shift_x) * s, baseline - float(sg.shift_y) * s, &cf});
            continue;
        }
        if (has_prev && !(sg.kerned && prev_kerned)) x += cf.face.kern_advance(prev, gid) * s;
        lay.items.push_back({gid, x + float(sg.shift_x) * s, baseline - float(sg.shift_y) * s, &cf});
        base_x = x;
        base = has_ink ? ink_box{true, x + 0.5f * float(bx0 + bx1), float(by0), float(by1)} : ink_box{};
        x += float(adv + sg.kern) * s;
        prev = gid;
        prev_kerned = sg.kerned;
        has_prev = true;
    }
    lay.width = std::max(lay.width, x);
    lay.lines = line + 1;
    lay.height = lay.lines * line_h;
    return lay;
}

}  // namespace

// ------------------------------------------------------------------ atlas

atlas::atlas(image bitmap, std::vector<atlas_glyph> glyphs)
    : bitmap_(std::move(bitmap)), glyphs_(std::move(glyphs)) {
    for (std::size_t i = 0; i < glyphs_.size(); ++i) index_.emplace(glyphs_[i].codepoint, i);
}

const atlas_glyph* atlas::find(char32_t codepoint) const noexcept {
    const auto it = index_.find(codepoint);
    return it == index_.end() ? nullptr : &glyphs_[it->second];
}

// ------------------------------------------------------------------- font

namespace {

// A WOFF 1.0 file holds a TrueType/OpenType font in compressed tables: unpacks it to `sfnt` and
// returns true, so everything after this reads an ordinary font file. Returns false for any other
// bytes. WOFF2 needs Brotli, which libstb does not have: it is refused with a clear message.
bool unpack_web_font(const std::uint8_t* data, std::size_t size, std::vector<std::uint8_t>& sfnt) {
    switch (detail::web_font_signature(data, size)) {
        case detail::web_font_kind::woff1:
            sfnt = detail::woff1_to_sfnt(data, size);
            return true;
        case detail::web_font_kind::woff2:
            throw decode_error("WOFF2 fonts are not supported (WOFF 1.0, TrueType and OpenType are)");
        case detail::web_font_kind::none:
            break;
    }
    return false;
}

void init_font(font::impl* p, int index) {
    const otl::byte_view file(p->data.ptr, p->data.len);
    const int offset = truetype::face::offset_for_index(file, index);
    if (offset < 0) throw decode_error("no font at this index (not a TrueType/OpenType file?)");
    if (!p->face.init(file, offset))
        throw decode_error("not a valid TrueType/OpenType font");
    int asc = 0, desc = 0, gap = 0;
    p->face.v_metrics(asc, desc, gap);
    if (asc - desc <= 0) throw decode_error("font has no usable vertical metrics");
}

}  // namespace

font font::from_memory(std::vector<std::uint8_t> data, int index) {
    if (index < 0) throw std::invalid_argument("font index must be >= 0");
    if (data.empty()) throw decode_error("empty font data");

    std::vector<std::uint8_t> sfnt;
    if (unpack_web_font(data.data(), data.size(), sfnt)) data = std::move(sfnt);

    auto p = std::make_shared<impl>();
    p->data.own(std::move(data));
    p->index = index;
    init_font(p.get(), index);
    return font(std::move(p));
}

font font::open(const stb::path& path, int index) {
    if (index < 0) throw std::invalid_argument("font index must be >= 0");
    auto p = std::make_shared<impl>();
    p->index = index;
#ifdef STB_FONT_HAVE_MMAP
    if (!p->data.map_file(path))
#endif
    {
        p->data.own(detail::read_file(path));  // throws io_error / limit_error with the right errno
        if (p->data.len == 0) throw decode_error("empty font data");
    }
    std::vector<std::uint8_t> sfnt;
    if (unpack_web_font(p->data.ptr, p->data.len, sfnt)) p->data.own(std::move(sfnt));  // drops a file mapping
    init_font(p.get(), index);
    return font(std::move(p));
}

font_metrics font::metrics(float px) const {
    check_px(px);
    const float s = impl_->scale(px);
    int asc = 0, desc = 0, gap = 0;
    impl_->face.v_metrics(asc, desc, gap);
    return {asc * s, desc * s, gap * s};
}

bool font::has_glyph(char32_t cp) const { return impl_->face.glyph_index(check_cp(cp)) != 0; }

float font::advance(char32_t cp, float px) const {
    check_px(px);
    int adv = 0, lsb = 0;
    impl_->face.h_metrics(impl_->face.glyph_index(check_cp(cp)), adv, lsb);
    return adv * impl_->scale(px);
}

float font::kerning(char32_t left, char32_t right, float px) const {
    check_px(px);
    const truetype::face& face = impl_->face;
    return face.kern_advance(face.glyph_index(check_cp(left)), face.glyph_index(check_cp(right))) * impl_->scale(px);
}

// ------------------------------------------------------------ glyph-index API (font units)

std::vector<char32_t> font::codepoints() const { return impl_->face.codepoints(); }

std::uint32_t font::glyph_index(char32_t cp) const { return std::uint32_t(impl_->face.glyph_index(check_cp(cp))); }

std::uint32_t font::glyph_count() const noexcept { return std::uint32_t(impl_->face.num_glyphs()); }

glyph_metrics font::glyph_info(std::uint32_t g) const {
    glyph_metrics m;
    if (g >= glyph_count()) return m;
    const truetype::face& face = impl_->face;
    int advance = 0, lsb = 0;
    face.h_metrics(int(g), advance, lsb);
    m.advance = float(advance);
    m.lsb = float(lsb);
    truetype::box b;
    if (face.glyph_box(int(g), b) && (b.x1 > b.x0 || b.y1 > b.y0)) {
        m.x_min = float(b.x0), m.y_min = float(b.y0), m.x_max = float(b.x1), m.y_max = float(b.y1);
        m.has_outline = true;
    }
    return m;
}

font_design_metrics font::design_metrics() const noexcept {
    const truetype::face& face = impl_->face;
    font_design_metrics d;
    d.units_per_em = face.units_per_em();
    face.v_metrics(d.ascent, d.descent, d.line_gap);
    const truetype::box b = face.font_box();
    d.x_min = b.x0, d.y_min = b.y0, d.x_max = b.x1, d.y_max = b.y1;
    return d;
}

font_embedding font::embedding() const noexcept {
    const truetype::face& face = impl_->face;
    const otl::byte_view os2 = otl::find_table(face.file(), std::uint32_t(face.font_start()), otl::make_tag('O', 'S', '/', '2'));
    return font_embedding(os2.has(8, 2) ? os2.u16(8) : std::uint16_t(0));  // fsType; no OS/2 table, no restriction
}

// ---------------------------------------------------------------- subsetting (the work is in truetype/subset.cpp)

std::uint32_t font_subset::new_index(std::uint32_t old_index) const noexcept {
    const auto it = std::lower_bound(kept_.begin(), kept_.end(), old_index);
    return it != kept_.end() && *it == old_index ? std::uint32_t(it - kept_.begin()) : absent;
}

subsetter::subsetter(const font& f) : font_(f) {}

bool subsetter::supported() const noexcept { return truetype::can_subset(font_.impl_->face); }

subsetter& subsetter::glyph(std::uint32_t index) & {
    if (index >= font_.glyph_count()) throw std::invalid_argument("glyph index is past the end of the font");
    glyphs_.push_back(index);
    return *this;
}

subsetter& subsetter::glyphs(const std::vector<std::uint32_t>& indices) & {
    for (const std::uint32_t index : indices)
        if (index >= font_.glyph_count()) throw std::invalid_argument("glyph index is past the end of the font");
    glyphs_.insert(glyphs_.end(), indices.begin(), indices.end());
    return *this;
}

font_subset subsetter::run() const {
    truetype::subset_output made = truetype::subset(font_.impl_->face, glyphs_);
    font_subset out;
    out.data_ = std::move(made.data);
    out.kept_ = std::move(made.kept);
    return out;
}

static void parse_outline(const truetype::face& face, std::uint32_t g, std::vector<outline_command>& out) {
    const std::vector<truetype::vertex> vertices = face.outline(int(g));
    const auto at = [](int x, int y) { return point{float(x), float(y)}; };
    const auto command = [](outline_op op, point a = {}, point b = {}, point c = {}) {
        outline_command cmd;
        cmd.op = op, cmd.p[0] = a, cmd.p[1] = b, cmd.p[2] = c;
        return cmd;
    };
    out.reserve(vertices.size() + 4);
    bool open = false;  // the engine marks a contour only by where the next one starts
    for (const truetype::vertex& v : vertices) {
        switch (v.type) {
            case truetype::vertex::move:
                if (open) out.push_back(command(outline_op::close));
                out.push_back(command(outline_op::move_to, at(v.x, v.y)));
                open = true;
                break;
            case truetype::vertex::line: out.push_back(command(outline_op::line_to, at(v.x, v.y))); break;
            case truetype::vertex::curve:
                out.push_back(command(outline_op::quad_to, at(v.cx, v.cy), at(v.x, v.y)));
                break;
            case truetype::vertex::cubic:
                out.push_back(command(outline_op::cubic_to, at(v.cx, v.cy), at(v.cx1, v.cy1), at(v.x, v.y)));
                break;
            default: break;
        }
    }
    if (open) out.push_back(command(outline_op::close));
}

void font::outline(std::uint32_t g, std::vector<outline_command>& out) const {
    out.clear();
    if (g >= glyph_count()) return;
    {
        const std::lock_guard<std::mutex> lock(impl_->outline_mutex);
        const auto found = impl_->outline_cache.find(g);
        if (found != impl_->outline_cache.end()) {
            out = found->second;
            return;
        }
    }
    parse_outline(impl_->face, g, out);  // outside the lock: two threads may parse the same glyph once, both get the same commands
    const std::lock_guard<std::mutex> lock(impl_->outline_mutex);
    impl_->outline_cache.emplace(g, out);
}

std::vector<outline_command> font::outline(std::uint32_t g) const {
    std::vector<outline_command> out;
    outline(g, out);
    return out;
}

float font::glyph_kerning(std::uint32_t left, std::uint32_t right, kerning_mode mode) const noexcept {
    if (mode == kerning_mode::none || left >= glyph_count() || right >= glyph_count()) return 0.0f;
    const truetype::face& face = impl_->face;
    return float(mode == kerning_mode::kern_table ? face.kern_table_advance(int(left), int(right))
                                                  : face.kern_advance(int(left), int(right)));
}

int font::face_count(const std::vector<std::uint8_t>& data) {
    switch (detail::web_font_signature(data.data(), data.size())) {
        case detail::web_font_kind::woff1:
            return 1;  // a WOFF holds one font (the file is not unpacked here)
        case detail::web_font_kind::woff2:
            throw decode_error("WOFF2 fonts are not supported (WOFF 1.0, TrueType and OpenType are)");
        case detail::web_font_kind::none:
            break;
    }
    const int n = truetype::face::font_count(otl::byte_view(data.data(), data.size()));
    if (n < 1) throw decode_error("not a TrueType/OpenType font or collection");
    return n;
}

int font::face_count(const stb::path& path) { return face_count(detail::read_file(path)); }

// ---------------------------------------------------------------- names and style

namespace {

truetype::face_info info_of(const font::impl& f) {
    truetype::face_info info;
    truetype::read_face_info(f.face.file(), std::uint32_t(f.face.font_start()), info);
    return info;
}

// The faces of font data that may still be a WOFF (unpacked first: `owner` keeps the bytes).
std::vector<font_face_info> scan_view(const std::uint8_t* ptr, std::size_t len) {
    std::vector<std::uint8_t> sfnt;
    if (unpack_web_font(ptr, len, sfnt)) {
        ptr = sfnt.data();
        len = sfnt.size();
        return scan_view(ptr, len);  // the unpacked bytes are a plain sfnt: no second unpacking
    }
    const otl::byte_view file(ptr, len);
    const int count = truetype::face::font_count(file);
    if (count < 1) throw decode_error("not a TrueType/OpenType font or collection");
    std::vector<font_face_info> faces;
    for (int i = 0; i < count; ++i) {
        const int offset = truetype::face::offset_for_index(file, i);
        truetype::face_info info;
        if (offset < 0 || !truetype::read_face_info(file, std::uint32_t(offset), info)) continue;
        faces.push_back({i, std::move(info.family_name), info.bold, info.italic, info.weight, info.width, std::move(info.legacy_family_name), info.weight_min, info.weight_max});
    }
    return faces;
}

}  // namespace

std::string font::family_name() const { return info_of(*impl_).family_name; }
std::string font::legacy_family_name() const { return info_of(*impl_).legacy_family_name; }
bool font::is_bold() const noexcept { return info_of(*impl_).bold; }
bool font::is_italic() const noexcept { return info_of(*impl_).italic; }
int font::weight() const noexcept {
    const int declared = info_of(*impl_).weight;
    return int(std::lround(impl_->face.axis_value(otl::make_tag('w', 'g', 'h', 't'), float(declared))));
}
int font::width() const noexcept { return info_of(*impl_).width; }

namespace {

std::string tag_name(std::uint32_t tag) {
    std::string name(4, ' ');
    for (int i = 0; i < 4; ++i) name[std::size_t(i)] = char((tag >> (24 - 8 * i)) & 0xFFu);
    return name;
}

}  // namespace

std::vector<font_axis> font::axes() const {
    std::vector<font_axis> out;
    for (const truetype::face::axis& a : impl_->face.axes()) out.push_back({tag_name(a.tag), a.min, a.def, a.max});
    return out;
}

font font::with_variation(std::string_view tag, float value) const {
    if (tag.size() != 4) throw std::invalid_argument("a variation axis tag has four characters");
    if (!std::isfinite(value)) throw std::invalid_argument("a variation value must be finite");
    auto p = std::make_shared<impl>();
    p->base = impl_->base ? impl_->base : impl_;  // never a chain of instances: they all read the root's bytes
    p->index = impl_->index;
    p->face = impl_->face;  // a view onto the root's bytes, plus the coordinates set so far
    p->fallbacks = impl_->fallbacks;
    if (!p->face.set_variation(otl::make_tag(tag[0], tag[1], tag[2], tag[3]), value))
        throw std::invalid_argument("the font has no variation axis '" + std::string(tag) + "'");
    return font(std::move(p));
}

font font::with_fallback(const font& other) const {
    auto p = std::make_shared<impl>();
    p->base = impl_->base ? impl_->base : impl_;
    p->index = impl_->index;
    p->face = impl_->face;
    p->fallbacks = impl_->fallbacks;
    p->fallbacks.push_back(other.impl_);
    p->fallbacks.insert(p->fallbacks.end(), other.impl_->fallbacks.begin(), other.impl_->fallbacks.end());
    if (p->fallbacks.size() > max_fallbacks) throw std::invalid_argument(sformat("a font has at most %d fallback fonts", int(max_fallbacks)));
    return font(std::move(p));
}

font font::with_weight(int weight) const {
    for (const truetype::face::axis& a : impl_->face.axes())
        if (a.tag == otl::make_tag('w', 'g', 'h', 't')) return with_variation("wght", float(weight));
    return *this;
}

std::vector<font_face_info> font::scan(const std::vector<std::uint8_t>& data) {
    return scan_view(data.data(), data.size());
}

std::vector<font_face_info> font::scan(const stb::path& path) {
    font_bytes bytes;
#ifdef STB_FONT_HAVE_MMAP
    if (!bytes.map_file(path))
#endif
    {
        bytes.own(detail::read_file(path));  // throws io_error / limit_error
    }
    return scan_view(bytes.ptr, bytes.len);
}

namespace {

bool is_font_file(const stb::path& p) {
    std::string ext = p.suffix().str();
    for (char& c : ext) c = char(std::tolower(static_cast<unsigned char>(c)));
    return ext == ".ttf" || ext == ".otf" || ext == ".ttc" || ext == ".otc" || ext == ".woff";
}

void add_dir_if_exists(std::vector<stb::path>& dirs, const stb::path& dir) {
    if (!dir.empty() && dir.is_dir()) dirs.push_back(dir);
}

constexpr int max_depth = 8;  // symbolic links to folders are followed: this stops a loop

// Every font file below `dir` (sorted by the set, and a file found through two folders is read once).
// The real path of a file is the real path of its folder and its name, unless the file is itself a link. The folder is
// resolved once for all its files: resolving each file read a link for every component of its path, and a few thousand
// font files made that most of the system calls of the walk.
void collect_font_files(const stb::path& dir, int depth, std::set<stb::path>& files) {
    std::vector<stb::path> entries;
    if (!dir.iterdir(entries)) return;  // an unreadable folder contributes nothing
    stb::path real_dir = dir.resolve();
    if (real_dir.empty()) real_dir = dir;
    for (const stb::path& entry : entries) {
        stb::path::status st = entry.lstat();
        const bool link = st.link;
        if (link) st = entry.stat();  // symbolic links are followed
        if (st.type == stb::path::kind::directory) {
            if (depth < max_depth) collect_font_files(entry, depth + 1, files);
        } else if (st.type == stb::path::kind::file && is_font_file(entry)) {
            stb::path key = link ? entry.resolve() : real_dir / entry.name();
            files.insert(key.empty() ? entry : key);
        }
    }
}

}  // namespace

std::vector<stb::path> font::system_font_dirs() {
    std::vector<stb::path> dirs;
#if defined(_WIN32)
    const std::string windir = env("WINDIR", env("SystemRoot", "C:\\Windows").c_str());
    add_dir_if_exists(dirs, stb::path(windir) / "Fonts");
    const std::string local = env("LOCALAPPDATA", "");
    if (!local.empty()) add_dir_if_exists(dirs, stb::path(local) / "Microsoft" / "Windows" / "Fonts");
#elif defined(__APPLE__)
    add_dir_if_exists(dirs, "/System/Library/Fonts");
    add_dir_if_exists(dirs, "/Library/Fonts");
    const std::string home = env("HOME", "");
    if (!home.empty()) add_dir_if_exists(dirs, stb::path(home) / "Library" / "Fonts");
#elif defined(__ANDROID__)
    add_dir_if_exists(dirs, "/system/fonts");
    add_dir_if_exists(dirs, "/product/fonts");
#else
    add_dir_if_exists(dirs, "/usr/share/fonts");
    add_dir_if_exists(dirs, "/usr/local/share/fonts");
    // XDG: $XDG_DATA_DIRS (default /usr/local/share:/usr/share) and $XDG_DATA_HOME (default ~/.local/share).
    const std::string data_dirs = env("XDG_DATA_DIRS", "");
    for (std::size_t start = 0; start <= data_dirs.size();) {
        std::size_t end = data_dirs.find(':', start);
        if (end == std::string::npos) end = data_dirs.size();
        if (end > start) add_dir_if_exists(dirs, stb::path(data_dirs.substr(start, end - start)) / "fonts");
        start = end + 1;
    }
    const std::string home = env("HOME", "");
    std::string data_home = env("XDG_DATA_HOME", "");
    if (data_home.empty() && !home.empty()) data_home = home + "/.local/share";
    if (!data_home.empty()) add_dir_if_exists(dirs, stb::path(data_home) / "fonts");
    if (!home.empty()) add_dir_if_exists(dirs, stb::path(home) / ".fonts");
#endif
    // The same folder can come from two sources (XDG_DATA_DIRS usually lists /usr/share).
    std::vector<stb::path> unique;
    std::set<stb::path> seen;
    for (auto& d : dirs) {
        const stb::path key = d.resolve();
        if (seen.insert(key.empty() ? d : key).second) unique.push_back(std::move(d));
    }
    return unique;
}

namespace {

std::vector<system_font_info> scan_system_fonts(const std::vector<stb::path>& dirs, bool use_cache) {
    std::set<stb::path> files;
    for (const stb::path& dir : dirs) collect_font_files(dir, 0, files);
    // A machine with a few thousand font files spends most of its time here, one file after the other (each is mapped and its
    // name tables read): the files are independent, so they are scanned on as many threads as stb::thread_count() and the size
    // of the job allow, and put together in the order of the sorted paths, as the single thread did.
    const std::vector<stb::path> list(files.begin(), files.end());
    std::vector<std::vector<font_face_info>> scanned(list.size());
    std::vector<char> unreadable(list.size(), 0);

    // What an earlier run learned (font_cache_settings): a file whose size and modification time are the same is not read again.
    // The cache is only for the system folders: a program that names its own folders gets what is in them now.
    stb::path cache_path;
    detail::fontcache::index earlier;
    if (use_cache) {
        const font_cache_settings cache = detail::fontcache::settings();
        if (cache.enabled) cache_path = detail::fontcache::file_for(cache);
        if (!cache_path.empty()) earlier = detail::fontcache::load(cache_path);
    }
    struct stamped {
        std::int64_t size = 0, mtime = 0;
        bool known = false;   // the file could be asked
        bool reused = false;  // and the answer was in the cache
    };
    std::vector<stamped> stamps(cache_path.empty() ? 0 : list.size());

    constexpr double scan_ns_per_file = 10000.0;  // a floor of what one core was measured to do: map a file and read its names
    utils::parallel_for(list.size(), scan_ns_per_file, [&](std::size_t begin, std::size_t end) {
        for (std::size_t i = begin; i < end; ++i) {
            if (!stamps.empty()) {
                stamped& st = stamps[i];
                st.known = detail::fontcache::stamp(list[i], st.size, st.mtime);  // before the read: a file that changes while it is read is read again next time
                if (st.known) {
                    const auto hit = earlier.find(list[i].str());
                    if (hit != earlier.end() && hit->second.size == st.size && hit->second.mtime == st.mtime) {
                        scanned[i] = hit->second.faces;
                        unreadable[i] = hit->second.unreadable ? 1 : 0;
                        st.reused = true;
                        continue;
                    }
                }
            }
            try {
                scanned[i] = font::scan(list[i]);
            } catch (const std::exception&) {
                unreadable[i] = 1;  // unreadable, or not a font (or a WOFF2)
            }
        }
    });

    if (!stamps.empty()) {
        std::size_t reused = 0;
        for (const stamped& st : stamps) reused += st.reused ? 1 : 0;
        // The index is written when a file was read, or when it holds a file that is gone: not on every run.
        if (reused != list.size() || earlier.size() != reused) {
            detail::fontcache::index now;
            now.reserve(list.size());
            for (std::size_t i = 0; i < list.size(); ++i) {
                if (!stamps[i].known) continue;
                detail::fontcache::entry e;
                e.size = stamps[i].size;
                e.mtime = stamps[i].mtime;
                e.unreadable = unreadable[i] != 0;
                if (!e.unreadable) e.faces = scanned[i];
                now.emplace(list[i].str(), std::move(e));
            }
            const bool stored = detail::fontcache::store(cache_path, now);
            detail::loggers::font().debug("system_fonts: %zu of %zu file(s) came from the cache; the index %s", reused, list.size(),
                                          stored ? "was written" : "could not be written");
        } else {
            detail::loggers::font().debug("system_fonts: all %zu file(s) came from the cache", list.size());
        }
    }

    std::vector<system_font_info> result;
    std::size_t skipped = 0;
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (unreadable[i]) {
            ++skipped;
            continue;
        }
        for (font_face_info& face : scanned[i]) {
            system_font_info found;
            static_cast<font_face_info&>(found) = std::move(face);
            found.path = list[i];
            result.push_back(std::move(found));
        }
    }
    detail::loggers::font().debug("system_fonts: %zu face(s) in %zu file(s), %zu file(s) skipped", result.size(), files.size(), skipped);
    return result;
}

}  // namespace

std::vector<system_font_info> font::system_fonts() { return scan_system_fonts(system_font_dirs(), true); }

std::vector<system_font_info> font::system_fonts(const std::vector<stb::path>& dirs) { return scan_system_fonts(dirs, false); }

font_cache_settings font::cache_settings() { return detail::fontcache::settings(); }
void font::set_cache_settings(const font_cache_settings& settings) { detail::fontcache::set_settings(settings); }
stb::path font::cache_file() { return detail::fontcache::file_for(detail::fontcache::settings()); }
bool font::clear_cache() {
    const stb::path file = cache_file();
    return file.empty() || file.unlink() || !file.exists();
}

namespace {

// Rasterises one glyph of the font by glyph index.
glyph render_glyph_index(const font::impl& f, int gid, float px) {
    const float s = f.scale(px);
    const truetype::bitmap bmp = f.face.render(gid, s, s);

    glyph g;
    g.x_offset = bmp.x_offset;
    g.y_offset = bmp.y_offset;
    int adv = 0, lsb = 0;
    f.face.h_metrics(gid, adv, lsb);
    g.advance = adv * s;
    if (bmp.width > 0 && bmp.height > 0) g.bitmap = image(bmp.width, bmp.height, pixel_format::gray, bmp.pixels);
    return g;
}

}  // namespace

glyph font::render_glyph(char32_t cp, float px) const {
    check_px(px);
    return render_glyph_index(*impl_, impl_->face.glyph_index(check_cp(cp)), px);
}

std::vector<std::uint32_t> font::shape_glyphs(std::string_view utf8) const {
    std::vector<std::uint32_t> out;
    for (const visual_glyph& g : text_shaper(font_glyphs(*impl_)).shape(utf8_decode(utf8)))
        if (!(g.cp == U'\r' && g.gid == 0)) out.push_back(g.gid);
    return out;
}

std::vector<shaped_glyph> font::shape(std::string_view utf8) const { return shape_with(utf8, 0, utf8.size(), {}); }

std::vector<shaped_glyph> font::shape(std::string_view utf8, std::size_t begin, std::size_t end) const {
    return shape_with(utf8, begin, end, {});
}

shaping::shaping(const font& f, std::string_view utf8) : font_(&f), text_(utf8), end_(utf8.size()) {}

shaping& shaping::range(std::size_t begin, std::size_t end) & {
    if (begin > end || end > text_.size()) throw std::invalid_argument("shaping: the range is not inside the text");
    begin_ = begin;
    end_ = end;
    return *this;
}

shaping& shaping::direction(text_direction d) & {
    if (d != text_direction::automatic && d != text_direction::ltr && d != text_direction::rtl)
        throw std::invalid_argument("shaping: direction must be automatic, ltr or rtl");
    p_.direction = d;
    return *this;
}

shaping& shaping::kerning(kerning_mode k) & {
    if (k != kerning_mode::none && k != kerning_mode::kern_table && k != kerning_mode::automatic)
        throw std::invalid_argument("shaping: kerning must be none, kern_table or automatic");
    p_.kerning = k;
    return *this;
}

shaping& shaping::ligatures(bool on) & {
    p_.ligatures = on;
    return *this;
}

std::vector<shaped_glyph> shaping::run() const { return font_->shape_with(text_, begin_, end_, p_); }

std::vector<shaped_glyph> font::shape_with(std::string_view utf8, std::size_t begin, std::size_t end, const detail::shape_params& options) const {
    if (static_cast<unsigned long long>(utf8.size()) > 0xFFFFFFFFull) throw limit_error("text is longer than 4 GiB");
    if (begin > end || end > utf8.size()) throw std::invalid_argument("shape: the range is not inside the text");
    // An edge inside a UTF-8 sequence would cut a character in two (a continuation byte is 10xxxxxx).
    const auto is_continuation = [&](std::size_t i) { return i < utf8.size() && (std::uint8_t(utf8[i]) & 0xC0) == 0x80; };
    if (is_continuation(begin) || is_continuation(end))
        throw std::invalid_argument("shape: the range starts or ends inside a UTF-8 sequence");
    const std::u32string text = utf8_decode(utf8);

    // The byte offset of every character (and of the end): a character's length in UTF-8 follows from
    // its value, since utf8_decode refuses the overlong forms.
    std::vector<std::uint32_t> byte_at(text.size() + 1, 0);
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char32_t c = text[i];
        byte_at[i + 1] = byte_at[i] + (c < 0x80 ? 1u : c < 0x800 ? 2u : c < 0x10000 ? 3u : 4u);
    }

    shaper_options so;
    so.direction = options.direction == text_direction::ltr   ? bidi::base_dir::ltr
                   : options.direction == text_direction::rtl ? bidi::base_dir::rtl
                                                               : bidi::base_dir::automatic;
    so.ligatures = options.ligatures;
    const std::vector<visual_glyph> visual = text_shaper(font_glyphs(*impl_)).shape(text, so);

    // Positions in font units, with the same rules do_layout applies to pixels: a glyph advances by
    // its hmtx advance, kerning with the glyph before it goes into that glyph's advance, and a mark
    // takes no room. A mark goes where the font's GPOS says (vg.attached); without an anchor it is
    // centred on the ink of the letter before it and stacks above or below it.
    const float mark_gap = 0.05f * float(design_metrics().units_per_em);
    struct ink_box {
        bool valid = false;
        float cx = 0, top = 0, bottom = 0;  // of the letter marks attach to; y is up
    } base;
    struct attached_mark {
        std::size_t glyph, letter;  // indices in `out`
        float x;                    // where its origin goes, from the letter's origin
    };
    std::vector<attached_mark> marks;
    constexpr std::size_t no_glyph = static_cast<std::size_t>(-1);
    std::size_t prev = no_glyph;  // the last glyph that takes room: the next kerning goes to its advance
    std::uint32_t prev_gid = 0;
    bool prev_kerned = false;  // the kerning of the last glyph is the font's GPOS lookups (visual_glyph::kerned)
    const bool gpos_kerning = options.kerning == kerning_mode::automatic;

    std::vector<shaped_glyph> out;
    out.reserve(visual.size());
    for (const visual_glyph& vg : visual) {
        if (vg.cp == U'\r') continue;
        shaped_glyph sg;
        sg.glyph = vg.gid;
        sg.cluster = byte_at[vg.cluster];
        sg.kind = vg.gid == 0 ? glyph_kind::notdef : glyph_kind::normal;
        if (vg.cp == U'\n' && vg.gid == 0) {  // a new line: the caller moves the pen
            sg.kind = glyph_kind::line_break;
            out.push_back(sg);
            prev = no_glyph;
            base = ink_box{};
            continue;
        }
        if (vg.attached && prev != no_glyph) {  // placed by the font's GPOS, from the origin of its letter
            sg.y_offset = float(vg.mark_y + vg.shift_y);
            marks.push_back({out.size(), prev, float(vg.mark_x + vg.shift_x)});
            out.push_back(sg);  // no advance, and the kerning pair goes on across it
            continue;
        }
        const glyph_metrics gm = glyph_info(vg.gid);
        const bool has_ink = gm.has_outline && gm.x_max > gm.x_min && gm.y_max > gm.y_min;
        if (base.valid && has_ink && is_arabic_mark(vg.cp)) {
            float dy;
            if (is_arabic_mark_below(vg.cp)) {
                dy = (base.bottom - mark_gap) - gm.y_max;
                base.bottom = gm.y_min + dy;
            } else {
                dy = (base.top + mark_gap) - gm.y_min;
                base.top = gm.y_max + dy;
            }
            sg.y_offset = dy;
            marks.push_back({out.size(), prev, base.cx - 0.5f * (gm.x_min + gm.x_max)});
            out.push_back(sg);  // no advance, and the kerning pair goes on across it
            continue;
        }
        if (is_arabic_mark(vg.cp)) {  // a mark without a letter to sit on: where it is, with no room
            sg.x_offset = float(vg.shift_x);
            sg.y_offset = float(vg.shift_y);
            out.push_back(sg);
            continue;
        }
        // The font's GPOS kerning (vg.kern) is `automatic` kerning; kern_table asks for the legacy table only.
        if (prev != no_glyph && !(gpos_kerning && vg.kerned && prev_kerned)) out[prev].x_advance += glyph_kerning(prev_gid, vg.gid, options.kerning);
        sg.x_advance = gm.advance + (gpos_kerning ? float(vg.kern) : 0.0f);
        sg.x_offset = float(vg.shift_x);
        sg.y_offset = float(vg.shift_y);
        out.push_back(sg);
        prev = out.size() - 1;
        prev_gid = vg.gid;
        prev_kerned = vg.kerned;
        base = has_ink ? ink_box{true, 0.5f * (gm.x_min + gm.x_max), gm.y_max, gm.y_min} : ink_box{};
    }
    // A mark is drawn from the pen where it comes, which is after the advance of its letter (kerning
    // included, known only now): the offset takes that advance back.
    for (const attached_mark& m : marks) out[m.glyph].x_offset = m.x - out[m.letter].x_advance;

    // The part asked for: the glyphs whose cluster is in it. They were shaped with the whole text, so
    // the joining shapes, ligatures and kerning at its edges are those of the whole run.
    if (begin != 0 || end != utf8.size())
        out.erase(std::remove_if(out.begin(), out.end(),
                                 [&](const shaped_glyph& g) { return g.cluster < begin || g.cluster >= end; }),
                  out.end());
    return out;
}

namespace {

// 1: right to left, -1: left to right, 0: no strong character (the first strong one decides, UAX #9 P2).
int strong_direction(std::string_view utf8) {
    for (const char32_t cp : utf8_decode(utf8)) {
        const bidi::cls c = bidi::classify(cp);
        if (c == bidi::cls::R || c == bidi::cls::AL) return 1;
        if (c == bidi::cls::L) return -1;
    }
    return 0;
}

}  // namespace

std::string font::wrap(std::string_view utf8, float px, float max_width) const {
    check_px(px);
    if (!(max_width >= 0)) throw std::invalid_argument("max_width must be >= 0");
    utf8_decode(utf8);  // refuse malformed text before cutting it
    if (max_width == 0) return std::string(utf8);

    std::string out;
    for (std::size_t from = 0;;) {
        const std::size_t nl = utf8.find('\n', from);
        const std::string_view para = utf8.substr(from, nl == std::string_view::npos ? nl : nl - from);
        const int dir = strong_direction(para);
        const auto marked = [dir](std::string_view line) {
            const int own = strong_direction(line);
            const char* mark = own == 0 || own == dir ? "" : dir > 0 ? "\xE2\x80\x8F" : "\xE2\x80\x8E";  // RLM, LRM
            return mark + std::string(line);
        };
        // [start, end) is the line being filled. ponytail: every candidate line is shaped again, so the cost grows
        // with the words per line; measure word by word if long paragraphs show up in a profile.
        std::size_t start = 0, end = 0;
        for (std::size_t word = para.find_first_not_of(' '); word != std::string_view::npos;) {
            const std::size_t stop = std::min(para.find(' ', word), para.size());
            if (end != 0 && measure(marked(para.substr(start, stop - start)), px).width > max_width) {
                out += marked(para.substr(start, end - start)) + '\n';
                start = word;
            }
            end = stop;
            word = para.find_first_not_of(' ', stop);
        }
        out += marked(para.substr(start));
        if (nl == std::string_view::npos) return out;
        out += '\n';
        from = nl + 1;
    }
}

text_size font::measure(std::string_view utf8, float px, float max_width) const {
    check_px(px);
    if (max_width != 0) return measure(wrap(utf8, px, max_width), px);
    const layout L = do_layout(*impl_, utf8_decode(utf8), px);
    return {L.width, L.height, L.lines};
}

text_bitmap font::render(std::string_view utf8, float px, std::size_t max_bytes) const {
    check_px(px);
    const layout L = do_layout(*impl_, utf8_decode(utf8), px);
    if (detail::loggers::font().is_enabled_for(logging::level::debug)) {
        std::size_t missing = 0;
        for (const auto& it : L.items) missing += it.gid == 0 ? 1 : 0;
        if (missing != 0)
            detail::loggers::font().debug("render: %zu of %zu glyph(s) are not in the font (its .notdef glyph is drawn)", missing,
                                          L.items.size());
    }

    // Rasterise each distinct character once.
    std::map<std::pair<const impl*, int>, glyph> cache;
    for (const auto& it : L.items) {
        const auto key = std::make_pair(it.owner, it.gid);
        if (!cache.count(key)) cache.emplace(key, render_glyph_index(*it.owner, it.gid, px));
    }

    // Canvas = layout box plus any overhanging ink.
    long long minx = 0, miny = 0;
    long long maxx = std::llround(std::ceil(L.width));
    long long maxy = std::llround(std::ceil(L.height));
    struct placed {
        const glyph* g;
        long long x, y;
    };
    std::vector<placed> placements;
    for (const auto& it : L.items) {
        const glyph& g = cache.at({it.owner, it.gid});
        if (g.bitmap.empty()) continue;
        const long long gx = std::llround(it.x) + g.x_offset;
        const long long gy = std::llround(it.baseline) + g.y_offset;
        minx = std::min(minx, gx);
        miny = std::min(miny, gy);
        maxx = std::max(maxx, gx + g.bitmap.width());
        maxy = std::max(maxy, gy + g.bitmap.height());
        placements.push_back({&g, gx, gy});
    }
    const long long w = maxx - minx, h = maxy - miny;
    if (w < 1 || h < 1) throw std::invalid_argument("text produces an empty image");
    if (w > INT_MAX || h > INT_MAX ||
        std::uint64_t(w) * std::uint64_t(h) > std::min<std::uint64_t>(max_bytes, INT_MAX))
        throw limit_error(sformat("rendered text too large: %lldx%lld", w, h));

    image canvas(int(w), int(h), pixel_format::gray);
    for (const auto& p : placements) {
        const image& b = p.g->bitmap;
        for (int row = 0; row < b.height(); ++row) {
            std::uint8_t* dst = canvas.data() + std::size_t(p.y - miny + row) * canvas.stride() + std::size_t(p.x - minx);
            const std::uint8_t* src = b.data() + std::size_t(row) * b.stride();
            // Saturating add: overlapping glyphs (kerning, italics) accumulate coverage.
            for (int col = 0; col < b.width(); ++col)
                dst[col] = static_cast<std::uint8_t>(std::min(255, int(dst[col]) + int(src[col])));
        }
    }
    return {std::move(canvas), int(-minx), int(-miny)};
}

image font::draw_text(const image& dst, std::string_view utf8, float px, int x, int y,
                      const color& text_color, text_align align, bool wrap) const {
    image out = dst.copy();
    draw_text_in_place(out, utf8, px, x, y, text_color, align, wrap);
    return out;
}

void font::draw_text_in_place(image& dst, std::string_view utf8, float px, int x, int y,
                              const color& text_color, text_align align, bool wrap) const {
    std::string wrapped;
    if (wrap) {
        wrapped = this->wrap(utf8, px, detail::room_for_text(dst.width(), x, align));
        utf8 = wrapped;
    }
    if (align != text_align::left && utf8.find_first_not_of("\n\r") != std::string_view::npos) {
        // Each line goes where its own width puts it; lines keep the pitch the layout uses.
        const text_size all = measure(utf8, px);
        const float pitch = all.height / float(all.lines);
        const float k = align == text_align::center ? 0.5f : 1.0f;
        int line = 0;
        for (std::size_t pos = 0; pos <= utf8.size(); ++line) {
            std::size_t end = utf8.find('\n', pos);
            if (end == std::string_view::npos) end = utf8.size();
            const std::string_view text = utf8.substr(pos, end - pos);
            pos = end + 1;
            if (text.find_first_not_of('\r') == std::string_view::npos) continue;   // blank line
            const float w = measure(text, px).width;
            draw_text_in_place(dst, text, px, x - int(std::lround(w * k)), y + int(std::lround(float(line) * pitch)),
                               text_color, text_align::left, false);
        }
        return;
    }
    // The coverage mask becomes the alpha of a solid-colour RGBA layer that image::composite
    // blends: no second blending loop to keep in step with it (and it gets the SIMD kernels).
    const text_bitmap t = render(utf8, px);
    const image& cov = t.bitmap;
    image layer(cov.width(), cov.height(), pixel_format::rgba);
    for (int row = 0; row < cov.height(); ++row) {
        const std::uint8_t* s = cov.data() + std::size_t(row) * cov.stride();
        std::uint8_t* d = layer.data() + std::size_t(row) * layer.stride();
        for (int col = 0; col < cov.width(); ++col, d += 4) {
            d[0] = text_color.r();
            d[1] = text_color.g();
            d[2] = text_color.b();
            d[3] = static_cast<std::uint8_t>((int(s[col]) * text_color.a() + 127) / 255);
        }
    }
    dst.blend(layer, int(std::int64_t(x) - t.origin_x), int(std::int64_t(y) - t.origin_y));
}

atlas font::make_atlas(std::u32string_view codepoints, float px, int width, int height, int padding) const {
    check_px(px);
    if (width < 1 || height < 1) throw std::invalid_argument("atlas width and height must be >= 1");
    if (padding < 0) throw std::invalid_argument("padding must be >= 0");
    if (std::uint64_t(width) * std::uint64_t(height) > std::uint64_t(INT_MAX))
        throw limit_error("atlas larger than 2 GiB");

    std::vector<int> ids;
    std::unordered_set<char32_t> seen;
    for (char32_t cp : codepoints)
        if (seen.insert(cp).second) ids.push_back(check_cp(cp));
    if (ids.empty()) throw std::invalid_argument("no code points given");

    std::vector<std::uint8_t> pixels(std::size_t(width) * std::size_t(height), 0);
    if (width - padding < 1 || height - padding < 1) throw limit_error("atlas too small for the requested glyphs");

    std::vector<truetype::packed_glyph> packed;
    if (!truetype::pack_glyphs(impl_->face, pixels.data(), width, height, padding, px, ids, packed))
        throw limit_error("atlas too small for the requested glyphs");

    std::vector<atlas_glyph> glyphs;
    glyphs.reserve(ids.size());
    for (std::size_t i = 0; i < ids.size(); ++i) {
        const truetype::packed_glyph& c = packed[i];
        glyphs.push_back({char32_t(ids[i]), c.x0, c.y0, c.x1, c.y1, c.x_offset, c.y_offset, c.x_offset2, c.y_offset2, c.x_advance});
    }
    return atlas(image(width, height, pixel_format::gray, std::move(pixels)), std::move(glyphs));
}

// --------------------------------------------------------------- estimate
// Font-free size estimate: advance widths come from fixed tables (see
// tools/gen_font_metrics.py), so the result is the same on every machine.

namespace {

// BEGIN GENERATED (tools/gen_font_metrics.py), do not edit by hand
// All values are in 1/2048 em. Latin table: U+0020..U+00FF; extras: U+2013, U+2014, U+2018, U+2019, U+201C, U+201D, U+2022, U+2026, U+20AC, U+2122.
constexpr int estimate_low = 0x20, estimate_high = 0xFF;
constexpr char32_t estimate_extra_cps[10] = {0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2026, 0x20AC, 0x2122};
struct estimate_family {
    std::uint16_t latin[estimate_high - estimate_low + 1];
    std::uint16_t extra[10];
    std::uint16_t fallback;  // any other narrow character
    int ascent, descent, line_gap;
};
const estimate_family estimate_families[3] = {
    {  // sans (LiberationSans)
    {
    569, 569, 727, 1139, 1139, 1821, 1366, 391, 682, 682, 797, 1196, 569, 682, 569, 569,
    1139, 1139, 1139, 1139, 1139, 1139, 1139, 1139, 1139, 1139, 569, 569, 1196, 1196, 1196, 1139,
    2079, 1366, 1366, 1479, 1479, 1366, 1251, 1593, 1479, 569, 1024, 1366, 1139, 1706, 1479, 1593,
    1366, 1593, 1479, 1366, 1251, 1479, 1366, 1933, 1366, 1366, 1251, 569, 569, 569, 961, 1139,
    682, 1139, 1139, 1024, 1139, 1139, 569, 1139, 1139, 455, 455, 1024, 455, 1706, 1139, 1139,
    1139, 1139, 682, 1024, 569, 1139, 1024, 1479, 1024, 1024, 1024, 684, 532, 684, 1196, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    569, 682, 1139, 1139, 1139, 1139, 532, 1139, 682, 1509, 758, 1139, 1196, 682, 1509, 1131,
    819, 1124, 682, 682, 682, 1180, 1100, 682, 682, 682, 748, 1139, 1708, 1708, 1708, 1251,
    1366, 1366, 1366, 1366, 1366, 1366, 2048, 1479, 1366, 1366, 1366, 1366, 569, 569, 569, 569,
    1479, 1479, 1593, 1593, 1593, 1593, 1593, 1196, 1593, 1479, 1479, 1479, 1479, 1366, 1366, 1251,
    1139, 1139, 1139, 1139, 1139, 1139, 1821, 1024, 1139, 1139, 1139, 1139, 569, 569, 569, 569,
    1139, 1139, 1139, 1139, 1139, 1139, 1139, 1124, 1251, 1139, 1139, 1139, 1139, 1024, 1139, 1024,
    },
    {1139, 2048, 455, 455, 682, 682, 717, 2048, 1139, 2048},
    1195,
    1854, -434, 67,
    },
    {  // serif (LiberationSerif)
    {
    512, 682, 836, 1024, 1024, 1706, 1593, 369, 682, 682, 1024, 1155, 512, 682, 512, 569,
    1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 569, 569, 1155, 1155, 1155, 909,
    1886, 1479, 1366, 1366, 1479, 1251, 1139, 1479, 1479, 682, 797, 1479, 1251, 1821, 1479, 1479,
    1139, 1479, 1366, 1139, 1251, 1479, 1479, 1933, 1479, 1479, 1251, 682, 569, 682, 961, 1024,
    682, 909, 1024, 909, 1024, 909, 682, 1024, 1024, 569, 569, 1024, 569, 1593, 1024, 1024,
    1024, 1024, 682, 797, 569, 1024, 1024, 1479, 1024, 1024, 909, 983, 410, 983, 1108, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    512, 682, 1024, 1024, 1024, 1024, 410, 1024, 682, 1556, 565, 1024, 1155, 682, 1556, 1024,
    819, 1124, 614, 614, 682, 1180, 928, 682, 682, 614, 635, 1024, 1536, 1536, 1536, 909,
    1479, 1479, 1479, 1479, 1479, 1479, 1821, 1366, 1251, 1251, 1251, 1251, 682, 682, 682, 682,
    1479, 1479, 1479, 1479, 1479, 1479, 1479, 1155, 1479, 1479, 1479, 1479, 1479, 1479, 1139, 1024,
    909, 909, 909, 909, 909, 909, 1366, 909, 909, 909, 909, 909, 569, 569, 569, 569,
    1024, 1024, 1024, 1024, 1024, 1024, 1024, 1124, 1024, 1024, 1024, 1024, 1024, 1024, 1024, 1024,
    },
    {1024, 2048, 682, 682, 909, 909, 717, 2048, 1024, 2007},
    1153,
    1825, -443, 87,
    },
    {  // mono (LiberationMono)
    {
    1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229,
    1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229,
    1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229,
    1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229,
    1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229,
    1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229,
    1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229,
    1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229,
    1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229,
    1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229,
    1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229,
    },
    {1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229, 1229},
    1229,
    1705, -615, 0,
    },
};
// END GENERATED

constexpr float em_units = 2048.0f;

const estimate_family& family_data(font_family f) {
    switch (f) {
        case font_family::sans: return estimate_families[0];
        case font_family::serif: return estimate_families[1];
        case font_family::mono: return estimate_families[2];
    }
    throw std::invalid_argument("unknown font family");
}

// Characters that take no room (combining marks, joiners, variation selectors) ...
bool is_zero_width(char32_t c) {
    return (c >= 0x0300 && c <= 0x036F) || (c >= 0x200B && c <= 0x200F) || (c >= 0x20D0 && c <= 0x20FF) ||
           (c >= 0xFE00 && c <= 0xFE0F) || c == 0xFEFF || c == 0x2060;
}

// ... and the ones that take a full em (CJK, Hangul, fullwidth forms, emoji).
bool is_wide(char32_t c) {
    return (c >= 0x1100 && c <= 0x115F) || (c >= 0x2E80 && c <= 0xA4CF) || (c >= 0xAC00 && c <= 0xD7A3) ||
           (c >= 0xF900 && c <= 0xFAFF) || (c >= 0xFE30 && c <= 0xFE6F) || (c >= 0xFF00 && c <= 0xFF60) ||
           (c >= 0xFFE0 && c <= 0xFFE6) || (c >= 0x1F300 && c <= 0x1FAFF) || (c >= 0x20000 && c <= 0x3FFFD);
}

float estimate_units(const estimate_family& fam, char32_t c) {
    if (c >= char32_t(estimate_low) && c <= char32_t(estimate_high)) return fam.latin[c - estimate_low];
    for (int i = 0; i < int(sizeof estimate_extra_cps / sizeof estimate_extra_cps[0]); ++i)
        if (estimate_extra_cps[i] == c) return fam.extra[i];
    if (c < 0x20 || is_zero_width(c)) return 0.0f;
    if (is_wide(c)) return em_units;
    return fam.fallback;
}

// The same scale face::scale_for_pixel_height uses: pixel_height / (ascent - descent).
float estimate_scale(const estimate_family& f, float px) {
    check_px(px);
    return px / (f.ascent - f.descent);
}

}  // namespace

font_metrics estimate_metrics(float px, font_family family) {
    const estimate_family& f = family_data(family);
    const float s = estimate_scale(f, px);
    return {f.ascent * s, f.descent * s, f.line_gap * s};
}

text_size estimate_text(std::string_view utf8, float px, font_family family) {
    const estimate_family& f = family_data(family);
    const float s = estimate_scale(f, px);
    const float line_h = estimate_metrics(px, family).line_height();

    float x = 0, widest = 0;
    int lines = 1;
    for (char32_t c : utf8_decode(utf8)) {
        if (c == U'\n') {
            widest = std::max(widest, x);
            x = 0;
            ++lines;
        } else if (c != U'\r') {
            x += estimate_units(f, c) * s;
        }
    }
    widest = std::max(widest, x);
    return {widest, lines * line_h, lines};
}

}  // namespace stb
