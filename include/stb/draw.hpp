#pragma once

// Drawing on images: shapes (draw_shape) and the canvas that collects texts and shapes on one
// copy of an image.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "stb/export.hpp"
#include "stb/color.hpp"
#include "stb/util.hpp"
#include "stb/font.hpp"
#include "stb/raster.hpp"
#include "stb/image.hpp"
#include "stb/region_map.hpp"

namespace stb {

// A rectangle (optionally with rounded corners), an ellipse or a line, drawn with smooth edges.
// Most code uses these through stb::canvas (add_rect, add_ellipse, add_line); draw_shape is the
// plain function underneath.
//
// Pixel (px, py) is the square [px, px + 1) x [py, py + 1). A rectangle or ellipse with integer
// x, y, w, h therefore covers whole pixels with sharp edges; a rounded corner, an ellipse or a
// slanted line gets partial coverage on its edge pixels, and that coverage scales the alpha of
// the colour. A line goes through the CENTRES of its end pixels, so an odd width (1, 3, ...) stays
// crisp on whole pixel rows and an even width straddles them (width 2 covers half of the row above
// and below). Everything is blended over the image with the usual "over" operator, so translucent
// colours and images with alpha work.
struct shape {
    enum class kind { rect, ellipse, line };

    kind type = kind::rect;
    // rect and ellipse: the box (ax, ay) to (bx, by). line: the two end points, as the centres
    // of their pixels, so a horizontal line of width 1 at y covers exactly row y.
    double ax = 0, ay = 0, bx = 0, by = 0;
    double radius = 0;                  // rect only: corner radius in pixels (clamped to half the short side)
    std::optional<color> fill;          // rect and ellipse; none = not filled
    std::optional<color> stroke_color;  // rect and ellipse: the border, drawn INSIDE the box. line: the line itself
    double stroke_width = 0;            // border width / line width in pixels

    // The box x, y, w, h. Throws invalid_argument if w or h is not positive.
    static shape make_rect(int x, int y, int w, int h) { return box(kind::rect, x, y, w, h); }
    static shape make_ellipse(int x, int y, int w, int h) { return box(kind::ellipse, x, y, w, h); }
    // A line of width 1 and no colour yet.
    static shape make_line(int x1, int y1, int x2, int y2) {
        shape s;
        s.type = kind::line;
        s.ax = x1 + 0.5;
        s.ay = y1 + 0.5;
        s.bx = x2 + 0.5;
        s.by = y2 + 0.5;
        s.stroke_width = 1;
        return s;
    }

private:
    static shape box(kind k, int x, int y, int w, int h) {
        if (w <= 0 || h <= 0) throw std::invalid_argument("shape: width and height must be positive");
        shape s;
        s.type = k;
        s.ax = x;
        s.ay = y;
        s.bx = double(x) + w;
        s.by = double(y) + h;
        return s;
    }
};

// Blends `s` onto `dst` in place (fill first, then the border). Parts outside the image are
// clipped without allocating for them, so a huge shape is cheap. Throws invalid_argument for a
// negative radius, a stroke width <= 0, or a line without a colour.
STB_API void draw_shape(image& dst, const shape& s);

// Several texts and shapes on ONE copy of an image. font::draw_text copies the image on every
// call; a canvas copies it once, collects what you add, and draws it all in finish(). The image
// you pass in is never modified. The Python class libstb.Canvas has exactly the same methods,
// and draws through this class, so both give identical pixels.
//
//   stb::canvas c(photo);
//   c.set_font(f, 48).set_color("white");                          // defaults for what is added next
//
//   c.add_rect(10, 10, 300, 90).fill("#222").radius(12).stroke(2, "white");   // a shape
//   c.add_text("Title", 20, 20);                                   // uses the defaults
//   c.add_text("Sub", mid, 90).align(stb::text_align::center).color("#ffcc00")
//       .font(other).bg_color("red").padding(10);                  // this text only
//   c.add_text("small", 20, 200).size(24);
//   c.add_line(0, 240, 400, 240).stroke(3, "red");
//   c.add_image(logo, 16, 16).blend(stb::blend_mode::multiply).opacity(0.6f);   // another image
//   c.add_outline(p).fill("#09f").stroke(3, "white").dash({8, 4});     // any stb::outline (stb/outline.hpp)
//   c.add_regions(sp).fill_mean().opacity(0.5f);                   // a region_map (stb/region_map.hpp): every region in its mean colour
//   c.add_regions(sp).borders(3, "red");                           // and the lines between the regions on top
//
//   stb::image out = c.finish();                                   // drawn here, in order
//
// add_text, add_image, add_outline and the add_rect, add_ellipse and add_line shapes return the new item, so its own
// settings can be chained onto it; every item starts again from `c`. An item takes the canvas
// defaults as they are when it is added: changing a default later does not touch items that
// already exist. Items are drawn in the order they were added, so a later one lands on top.
//
// Nothing is drawn (and nothing is checked) before finish(). It throws invalid_argument if a
// text has no font, plus whatever font::draw_text_in_place and draw_shape throw. If it throws,
// the canvas is unusable. A canvas keeps a reference to the font's shared data (fonts are cheap
// to copy), so a font may go out of scope after it was set.
//
// After finish() the canvas is finished: add_*, the set_* calls, an item's setters and a second
// finish() throw invalid_argument. The items stay valid objects until the canvas is destroyed,
// so a reference kept from add_text never dangles. A canvas can be neither copied nor moved
// (its items point back to it).
class canvas {
public:
    // One text on a canvas, as returned by add_text. It belongs to the canvas.
    class text_item {
    public:
        // Font for this text. The pixel height stays what it was; pass it too to change both.
        text_item& font(const stb::font& f) {
            check();
            font_ = f;
            return *this;
        }
        text_item& font(const stb::font& f, float pixel_height) {
            check();
            font_ = f;
            px_ = pixel_height;
            return *this;
        }
        // Pixel height only (the font stays the one this text got from the canvas).
        text_item& size(float pixel_height) {
            check();
            px_ = pixel_height;
            return *this;
        }
        text_item& color(const stb::color& c) {
            check();
            color_ = c;
            return *this;
        }
        // How this text lines up with its x (see text_align).
        text_item& align(text_align a) {
            check();
            align_ = a;
            return *this;
        }
        // Whether long lines are broken (see font::wrap). On by default.
        text_item& wrap(bool on) {
            check();
            wrap_ = on;
            return *this;
        }
        // The width lines are broken at. 0, the default: as far as the edge of the picture.
        text_item& max_width(float pixels) {
            check();
            if (!(pixels >= 0)) throw std::invalid_argument("canvas: max_width must be >= 0");
            max_width_ = pixels;
            return *this;
        }
        // The distance from one line to the next, as a multiple of the font's own. 1 by default.
        text_item& line_spacing(float factor) {
            check();
            if (!(factor > 0 && factor <= 100)) throw std::invalid_argument("canvas: line_spacing must be in (0, 100]");
            spacing_ = factor;
            return *this;
        }
        // Fill the text's layout box (grown by padding() on every side) with `c` before the
        // text is drawn. The alpha of `c` is honoured. No background by default.
        text_item& bg_color(const stb::color& c) {
            check();
            bg_ = c;
            return *this;
        }
        // Pixels added on every side of the layout box for the background. Throws
        // invalid_argument if negative. 0 by default.
        text_item& padding(int pixels) {
            check();
            if (pixels < 0) throw std::invalid_argument("canvas: padding must be >= 0");
            padding_ = pixels;
            return *this;
        }
    private:
        friend class canvas;
        text_item(canvas* owner, std::string utf8, int x, int y, std::optional<stb::font> f, float px,
                  const stb::color& c, text_align a)
            : owner_(owner), text_(std::move(utf8)), x_(x), y_(y), font_(std::move(f)), px_(px), color_(c),
              align_(a) {}
        void check() const { owner_->check(); }

        canvas* owner_;
        std::string text_;
        int x_, y_;
        std::optional<stb::font> font_;
        float px_;
        stb::color color_;
        text_align align_;
        std::optional<stb::color> bg_;
        int padding_ = 0;
        float max_width_ = 0;
        float spacing_ = 1;
        bool wrap_ = true;
    };

    // One image on a canvas, as returned by add_image. It belongs to the canvas, like a text_item.
    class image_item {
    public:
        // How the colours mix (blend_mode::normal by default, the usual "over").
        image_item& blend(blend_mode m) {
            check();
            mode_ = m;
            return *this;
        }
        // How the alpha is shared with what is below (composite_op::source_over by default, the usual
        // "over"). The other operators work inside the image's rectangle, as in image::blend.
        image_item& composite(composite_op op) {
            check();
            op_ = op;
            return *this;
        }
        // Scales the image's alpha, 0..1 (1 by default). Throws invalid_argument outside 0..1.
        image_item& opacity(float o) {
            check();
            if (!(o >= 0.0f && o <= 1.0f)) throw std::invalid_argument("canvas: opacity must be in 0..1");
            opacity_ = o;
            return *this;
        }

    private:
        friend class canvas;
        image_item(canvas* owner, image img, int x, int y) : owner_(owner), img_(std::move(img)), x_(x), y_(y) {}
        void check() const { owner_->check(); }

        canvas* owner_;
        image img_;
        int x_, y_;
        blend_mode mode_ = blend_mode::normal;
        composite_op op_ = composite_op::source_over;
        float opacity_ = 1.0f;
    };

    // One rectangle, ellipse or line on a canvas, as returned by add_rect, add_ellipse and
    // add_line. It belongs to the canvas, like a text_item.
    class shape_item {
    public:
        // Fill colour (rect and ellipse). They start filled with the canvas colour.
        shape_item& fill(const stb::color& c) {
            check();
            need_closed("fill");
            s_.fill = c;
            return *this;
        }
        shape_item& no_fill() {
            check();
            need_closed("no_fill");
            s_.fill.reset();
            return *this;
        }
        // Border of `width` pixels, drawn inside the box (rect and ellipse), in the canvas colour
        // or in `c`. For a line: its width and colour (a line starts with width 1 in the canvas
        // colour). Throws invalid_argument if width <= 0.
        shape_item& stroke(float width) { return stroke(width, default_); }
        shape_item& stroke(float width, const stb::color& c) {
            check();
            if (!(width > 0)) throw std::invalid_argument("canvas: stroke width must be > 0");
            s_.stroke_color = c;
            s_.stroke_width = width;
            return *this;
        }
        // Corner radius in pixels (rect only; clamped to half the short side). Throws
        // invalid_argument if negative or if this is not a rect.
        shape_item& radius(float px) {
            check();
            if (s_.type != shape::kind::rect) throw std::invalid_argument("canvas: radius() is for rectangles only");
            if (px < 0) throw std::invalid_argument("canvas: radius must be >= 0");
            s_.radius = px;
            return *this;
        }

    private:
        friend class canvas;
        shape_item(canvas* owner, shape s, const stb::color& c) : owner_(owner), s_(s), default_(c) {}
        void check() const { owner_->check(); }
        void need_closed(const char* what) const {
            if (s_.type == shape::kind::line) {
                throw std::invalid_argument(std::string("canvas: a line has no fill (") + what + "); use stroke()");
            }
        }

        canvas* owner_;
        shape s_;
        stb::color default_;
    };

    // One vector outline on a canvas, as returned by add_outline. It belongs to the canvas, like a text_item.
    // The outline is copied when it is added and drawn with stb::fill and stb::stroke (see stb/raster.hpp),
    // first the fill, then the stroke on top. It starts filled with the canvas colour and without a
    // stroke. Unlike the box shapes, a stroke is centred on the outline's line, and the outline's own
    // coordinates are floats.
    class outline_item {
    public:
        // Fill colour (the canvas colour by default), or no fill.
        outline_item& fill(const stb::color& c) {
            check();
            fill_ = c;
            return *this;
        }
        outline_item& no_fill() {
            check();
            fill_.reset();
            return *this;
        }
        // How overlapping contours decide what is inside (non_zero by default).
        outline_item& rule(fill_rule r) {
            check();
            rule_ = r;
            return *this;
        }
        // A stroke of `width` (in outline units, see stb/raster.hpp) in the canvas colour or in `c`.
        // Throws invalid_argument if width <= 0.
        outline_item& stroke(float width) { return stroke(width, default_); }
        outline_item& stroke(float width, const stb::color& c) {
            check();
            if (!(width > 0)) throw std::invalid_argument("canvas: stroke width must be > 0");
            style_.width = width;
            stroke_ = c;
            return *this;
        }
        outline_item& no_stroke() {
            check();
            stroke_.reset();
            return *this;
        }
        // The outline's ends, corners and dashes (see stroke_style); they only matter once stroke() has
        // been called. Throws invalid_argument if miter_limit is below 1 or not a number.
        outline_item& cap(line_cap c) {
            check();
            style_.cap = c;
            return *this;
        }
        outline_item& join(line_join j) {
            check();
            style_.join = j;
            return *this;
        }
        outline_item& miter_limit(float limit) {
            check();
            if (!(limit >= 1.0f)) throw std::invalid_argument("canvas: miter limit must be >= 1");
            style_.miter_limit = limit;
            return *this;
        }
        outline_item& dash(std::vector<float> lengths, float offset = 0.0f) {
            check();
            style_.dashes = std::move(lengths);
            style_.dash_offset = offset;
            return *this;
        }
        // Moves the outline to where it is drawn (identity by default): the point (x, y) of the outline lands at
        // the pixel the matrix maps it to.
        outline_item& transform(const matrix& m) {
            check();
            options_.transform = m;
            return *this;
        }
        // How the colours mix (blend_mode::normal by default) and the alpha scale (0..1, 1 by default).
        // Throws invalid_argument outside 0..1.
        outline_item& blend(blend_mode m) {
            check();
            options_.blend = m;
            return *this;
        }
        outline_item& opacity(float o) {
            check();
            if (!(o >= 0.0f && o <= 1.0f)) throw std::invalid_argument("canvas: opacity must be in 0..1");
            options_.opacity = o;
            return *this;
        }
        // How the alpha is shared with what is below (composite_op::source_over by default). The other operators act
        // only where the outline is, in proportion to its coverage (see painter::composite).
        outline_item& composite(composite_op op) {
            check();
            options_.composite = op;
            return *this;
        }

    private:
        friend class canvas;
        outline_item(canvas* owner, stb::outline p, const stb::color& c) : owner_(owner), outline_(std::move(p)), default_(c), fill_(c) {}
        void check() const { owner_->check(); }

        canvas* owner_;
        stb::outline outline_;
        stb::color default_;
        std::optional<stb::color> fill_;
        std::optional<stb::color> stroke_;
        fill_rule rule_ = fill_rule::non_zero;
        stroke_style style_;
        detail::draw_params options_;
    };

    // The regions of a region_map on a canvas, as returned by add_regions. It starts with no borders and no fill, so it
    // draws nothing until borders(), a fill_* or a region() style is called. The order of drawing is: the fill of every
    // region, the fills of single regions, the borders, the borders of single regions, each in the order they were asked
    // for. Each method changes this item only and returns it. All of these are layers, and blend(), composite() and
    // opacity() are the settings of all of them, as for an image_item.
    class regions_item {
    public:
        class region_style {
        public:
            // These regions in colour `c` (its alpha blends it in), over the fill of the item.
            region_style& fill(const stb::color& c) {
                item_->check();
                if (!ids_.empty()) item_->region_fills_.push_back({ids_, c});
                return *this;
            }
            // The lines around these regions: every edge that has one of them on a side, `width` pixels wide (see
            // regions_item::borders), in colour `c` or in the canvas colour as it was when the item was added.
            region_style& borders(int width, const stb::color& c) {
                item_->check();
                if (width < 1) throw std::invalid_argument("canvas: border width must be >= 1");
                if (!ids_.empty()) item_->region_borders_.push_back({ids_, c, width});
                return *this;
            }
            region_style& borders(int width = 1) { return borders(width, item_->default_); }
            region_style& borders(const stb::color& c) { return borders(1, c); }
            // Other regions of the same item.
            region_style region(int r) { return item_->region(r); }
            region_style regions(std::vector<int> rs) { return item_->regions(std::move(rs)); }

        private:
            friend class regions_item;
            region_style(regions_item* item, std::vector<int> ids) : item_(item), ids_(std::move(ids)) {}
            regions_item* item_;
            std::vector<int> ids_;
        };

        // One region on its own: region(4).fill("red"), region(4).borders(3, "white"). The style is a view of this item, so it
        // lives as long as the canvas does. Throws out_of_range unless 0 <= r < count of the map.
        region_style region(int r) { return regions(std::vector<int>{r}); }
        // Several regions with the same style: regions({4, 7}).fill("red"). An empty list styles nothing.
        region_style regions(std::vector<int> rs) {
            check();
            for (const int r : rs)
                if (r < 0 || r >= map_.count()) throw std::out_of_range("canvas: region must be in [0, count)");
            return region_style(this, std::move(rs));
        }
        // The shorthand of region(r).fill(c) that gives the item back, so that it goes on with the item: fill_mean().fill_region(4, c).
        regions_item& fill_region(int r, const stb::color& c) {
            region(r).fill(c);
            return *this;
        }

        // The borders `width` pixels wide (1 by default) in colour `c`, or in the canvas colour as it was when the item
        // was added: the same shape as stroke() of the shapes. Throws invalid_argument if width < 1.
        regions_item& borders(int width, const stb::color& c) {
            check();
            if (width < 1) throw std::invalid_argument("canvas: border width must be >= 1");
            border_ = c;
            width_ = width;
            return *this;
        }
        regions_item& borders(int width = 1) { return borders(width, default_); }
        // One pixel wide, in colour `c`: borders(1, c).
        regions_item& borders(const stb::color& c) { return borders(1, c); }
        // No borders (the start): undoes an earlier borders(), and the borders of single regions.
        regions_item& no_borders() {
            check();
            border_.reset();
            region_borders_.clear();
            return *this;
        }
        // Every region in the mean colour of the picture below it, as it is when the item is reached.
        regions_item& fill_mean() {
            check();
            fill_ = fill_kind::mean;
            return *this;
        }
        // Every region in a colour of its own (going round the hue circle by the golden angle), or in the colours of `palette`, region r
        // getting palette[r % size]. Throws invalid_argument if the palette is empty.
        regions_item& fill_colorize() {
            check();
            fill_ = fill_kind::colorize;
            palette_.clear();
            return *this;
        }
        regions_item& fill_colorize(std::vector<stb::color> palette) {
            check();
            if (palette.empty()) throw std::invalid_argument("canvas: palette must not be empty");
            fill_ = fill_kind::colorize;
            palette_ = std::move(palette);
            return *this;
        }
        // No fill (the start): undoes a fill_* and the fills of single regions.
        regions_item& no_fill() {
            check();
            fill_ = fill_kind::none;
            region_fills_.clear();
            return *this;
        }
        // How the colours mix (blend_mode::normal by default).
        regions_item& blend(blend_mode m) {
            check();
            mode_ = m;
            return *this;
        }
        // How the alpha is shared with what is below (composite_op::source_over by default), as in image::blend.
        regions_item& composite(composite_op op) {
            check();
            op_ = op;
            return *this;
        }
        // Scales the alpha of the fill and of the borders, 0..1 (1 by default). Throws invalid_argument outside 0..1.
        regions_item& opacity(float o) {
            check();
            if (!(o >= 0.0f && o <= 1.0f)) throw std::invalid_argument("canvas: opacity must be in 0..1");
            opacity_ = o;
            return *this;
        }

    private:
        friend class canvas;
        enum class fill_kind { none, mean, colorize };
        struct region_fill {
            std::vector<int> ids;
            stb::color c;
        };
        struct region_border {
            std::vector<int> ids;
            stb::color c;
            int width;
        };
        regions_item(canvas* owner, region_map map, const stb::color& c)
            : owner_(owner), map_(std::move(map)), default_(c) {}
        void check() const { owner_->check(); }

        canvas* owner_;
        region_map map_;
        stb::color default_;
        std::optional<stb::color> border_;
        int width_ = 1;
        fill_kind fill_ = fill_kind::none;
        std::vector<stb::color> palette_;
        blend_mode mode_ = blend_mode::normal;
        composite_op op_ = composite_op::source_over;
        float opacity_ = 1.0f;
        std::vector<region_fill> region_fills_;
        std::vector<region_border> region_borders_;
    };

    // Copies `base` once.
    explicit canvas(const image& base) : img_(base.copy()) {}
    // Neither copied nor moved: the shape and text items it hands out point back to it.
    canvas(const canvas&) = delete;
    canvas& operator=(const canvas&) = delete;
    canvas(canvas&&) = delete;
    canvas& operator=(canvas&&) = delete;

    // Defaults for the texts added from now on. Default colour is black, alignment left.
    canvas& set_font(const font& f) {
        check();
        font_ = f;
        return *this;
    }
    canvas& set_font(const font& f, float pixel_height) {
        check();
        font_ = f;
        px_ = pixel_height;
        return *this;
    }
    canvas& set_size(float pixel_height) {
        check();
        px_ = pixel_height;
        return *this;
    }
    canvas& set_color(const stb::color& c) {
        check();
        color_ = c;
        return *this;
    }
    canvas& set_align(text_align a) {
        check();
        align_ = a;
        return *this;
    }

    // Adds a text (UTF-8, copied) at (x, y) with the current defaults.
    text_item& add_text(std::string_view utf8, int x, int y) {
        check();
        items_.emplace_back(text_item(this, std::string(utf8), x, y, font_, px_, color_, align_));
        return std::get<text_item>(items_.back());
    }

    // Adds an image with its top-left corner at (x, y); it may hang over the edges. The canvas
    // keeps its own copy (a temporary is moved in, not copied), so `img` may go away. Throws
    // invalid_argument if it is empty. See image::blend for how it is mixed in.
    image_item& add_image(const image& img, int x, int y) {
        check();
        return add_image(img.copy(), x, y);
    }
    image_item& add_image(image&& img, int x, int y) {
        check();
        if (img.empty()) throw std::invalid_argument("canvas: image is empty");
        items_.emplace_back(image_item(this, std::move(img), x, y));
        return std::get<image_item>(items_.back());
    }

    // Adds a rectangle / ellipse with the box x, y, w, h (filled with the canvas colour until
    // told otherwise), or a line from (x1, y1) to (x2, y2). Throws invalid_argument if w or h is
    // not positive.
    shape_item& add_rect(int x, int y, int w, int h) {
        return add_shape(shape::make_rect(x, y, w, h), true);
    }
    shape_item& add_ellipse(int x, int y, int w, int h) {
        return add_shape(shape::make_ellipse(x, y, w, h), true);
    }
    shape_item& add_line(int x1, int y1, int x2, int y2) {
        return add_shape(shape::make_line(x1, y1, x2, y2), false);
    }

    // Adds a copy of `p`, filled with the current colour until told otherwise (see outline_item).
    outline_item& add_outline(const stb::outline& p) {
        check();
        items_.emplace_back(outline_item(this, p, color_));
        return std::get<outline_item>(items_.back());
    }

    // Adds the regions of `map` (see regions_item). The canvas keeps its own copy of the map (a temporary is moved in), so
    // `map` may go away. Throws invalid_argument unless the map is the size of the picture.
    regions_item& add_regions(const region_map& map) { return add_regions(map.copy()); }
    regions_item& add_regions(region_map&& map) {
        check();
        if (map.width() != img_.width() || map.height() != img_.height())
            throw std::invalid_argument("canvas: the region map must be the size of the picture");
        items_.emplace_back(regions_item(this, std::move(map), color_));
        return std::get<regions_item>(items_.back());
    }

    bool finished() const { return finished_; }

    // Draws every item in order onto the copy and hands the image over (no further copy).
    image finish() {
        check();
        std::size_t n = 0;  // texts so far, for the message
        for (const item& it : items_) {
            if (const text_item* t = std::get_if<text_item>(&it)) {
                if (!t->font_) {
                    throw std::invalid_argument(
                        sformat("canvas: text #%zu has no font (call set_font() on the canvas or font() on the text)", n));
                }
                ++n;
            }
        }
        finished_ = true;
        for (const item& it : items_) {
            if (const text_item* t = std::get_if<text_item>(&it)) {
                draw_item(*t);
            } else if (const image_item* i = std::get_if<image_item>(&it)) {
                img_.blend(i->img_, i->x_, i->y_, i->mode_, i->opacity_, i->op_);
            } else if (const outline_item* pi = std::get_if<outline_item>(&it)) {
                const detail::draw_params& o = pi->options_;
                if (pi->fill_)
                    painter(img_, pi->outline_, *pi->fill_).transform(o.transform).blend(o.blend).opacity(o.opacity).composite(o.composite).fill(pi->rule_);
                if (pi->stroke_)
                    painter(img_, pi->outline_, *pi->stroke_).transform(o.transform).blend(o.blend).opacity(o.opacity).composite(o.composite).stroke(pi->style_);
            } else if (const regions_item* r = std::get_if<regions_item>(&it)) {
                draw_regions(*r);
            } else {
                draw_shape(img_, std::get<shape_item>(it).s_);
            }
        }
        return std::move(img_);
    }

private:
    void check() const {
        if (finished_) throw std::invalid_argument("canvas: already finished");
    }

    // The fill, then the borders, each one layer through image::blend with the item's settings.
    void draw_regions(const regions_item& r) {
        if (r.fill_ != regions_item::fill_kind::none) {
            const image fill = r.fill_ == regions_item::fill_kind::mean ? r.map_.mean_picture(img_) : r.map_.colorize_picture(r.palette_);
            img_.blend(fill, 0, 0, r.mode_, r.opacity_, r.op_);
        }
        const auto chosen = [&](const std::vector<int>& ids) {
            std::vector<std::uint8_t> flags(std::size_t(r.map_.count()), 0);
            for (const int id : ids) flags[std::size_t(id)] = 1;
            return flags;
        };
        for (const auto& f : r.region_fills_) img_.blend(r.map_.region_layer(chosen(f.ids), f.c), 0, 0, r.mode_, r.opacity_, r.op_);
        if (r.border_) {
            img_.blend(r.map_.border_layer(*r.border_, r.width_), 0, 0, r.mode_, r.opacity_, r.op_);
        }
        for (const auto& b : r.region_borders_) {
            const std::vector<std::uint8_t> only = chosen(b.ids);
            img_.blend(r.map_.border_layer(b.c, b.width, &only), 0, 0, r.mode_, r.opacity_, r.op_);
        }
    }

    shape_item& add_shape(shape s, bool filled) {
        check();
        if (filled) s.fill = color_;
        else s.stroke_color = color_;  // a line: its colour (the width stays 1 until stroke())
        items_.emplace_back(shape_item(this, s, color_));
        return std::get<shape_item>(items_.back());
    }

    // The text is broken into lines once, so that the background and the glyphs agree.
    void draw_item(const text_item& t) {
        std::string text = t.text_;
        if (t.wrap_)
            text = t.font_->wrap(text, t.px_,
                                 t.max_width_ > 0 ? t.max_width_ : detail::room_for_text(img_.width(), t.x_, t.align_));
        const bool spaced = t.spacing_ != 1;
        text_size s{};
        float pitch = 0;  // from one line to the next
        if (t.bg_ || spaced) {
            s = t.font_->measure(text, t.px_);
            pitch = s.height / float(s.lines);
            s.height += float(s.lines - 1) * pitch * (t.spacing_ - 1);
            pitch *= t.spacing_;
        }
        if (t.bg_) fill_box(t, s);
        if (!spaced) {
            t.font_->draw_text_in_place(img_, text, t.px_, t.x_, t.y_, t.color_, t.align_, false);
            return;
        }
        for (std::size_t from = 0, line = 0; from <= text.size(); ++line) {
            const std::size_t stop = std::min(text.find('\n', from), text.size());
            const std::string part = text.substr(from, stop - from);
            from = stop + 1;
            if (part.find_first_not_of('\r') == std::string::npos) continue;  // a blank line has nothing to draw
            const std::int64_t y = t.y_ + std::llround(float(line) * pitch);
            if (y < img_.height())
                t.font_->draw_text_in_place(img_, part, t.px_, t.x_, int(y), t.color_, t.align_, false);
        }
    }

    // The text's layout box grown by its padding, clipped to the image, as one solid layer.
    void fill_box(const text_item& t, const text_size& s) {
        // 64-bit: `long` is 32 bits on Windows, and padding() may be any int.
        const std::int64_t w = std::llround(s.width);
        const std::int64_t h = std::llround(s.height);
        std::int64_t left = t.x_;
        if (t.align_ == text_align::center) left -= std::llround(s.width * 0.5f);
        if (t.align_ == text_align::right) left -= w;
        const std::int64_t pad = t.padding_;
        const std::int64_t x0 = STB_MAX(left - pad, std::int64_t(0));
        const std::int64_t y0 = STB_MAX(std::int64_t(t.y_) - pad, std::int64_t(0));
        const std::int64_t x1 = STB_MIN(left + w + pad, std::int64_t(img_.width()));
        const std::int64_t y1 = STB_MIN(std::int64_t(t.y_) + h + pad, std::int64_t(img_.height()));
        if (x1 <= x0 || y1 <= y0) return;  // entirely outside the image
        image layer(int(x1 - x0), int(y1 - y0), pixel_format::rgba);
        for (int row = 0; row < layer.height(); ++row) {
            std::uint8_t* d = layer.data() + std::size_t(row) * layer.stride();
            for (int col = 0; col < layer.width(); ++col, d += 4) {
                d[0] = t.bg_->r();
                d[1] = t.bg_->g();
                d[2] = t.bg_->b();
                d[3] = t.bg_->a();
            }
        }
        img_.blend(layer, int(x0), int(y0));
    }

    image img_;
    using item = std::variant<text_item, shape_item, image_item, outline_item, regions_item>;
    std::deque<item> items_;  // a deque: the references add_* returns stay valid
    std::optional<font> font_;
    float px_ = 0;
    stb::color color_;
    text_align align_ = text_align::left;
    bool finished_ = false;
};

}  // namespace stb
