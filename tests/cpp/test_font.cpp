#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <thread>

#include "conftest.hpp"
#include "stb/draw.hpp"

// The test font (tests/data/make_test_font.py) has solid-rectangle glyphs and
// unitsPerEm=1000, ascent=800, descent=-200, so at pixel_height=100 one font
// unit is exactly 0.1 px and every expectation below is exact:
//   A: advance 60, ink x 10..50, y -70..0   (40 x 70)
//   B: advance 50, ink x 10..40, y -35..0   (30 x 35)
//   space: advance 30, no ink;  legacy kern (A,B) = -10 px

namespace {

stb::font load() { return stb::font::open(std::string(LIBSTB_TEST_DATA_DIR) + "/libstb-test.ttf"); }

bool all_255(const stb::image& img) {
    for (auto v : img)
        if (v != 255) return false;
    return true;
}

}  // namespace

UTEST(libstb_font_tests, test_metrics) {
    const stb::font_metrics m = load().metrics(100);
    ASSERT_EQ(80.0f, m.ascent);
    ASSERT_EQ(-20.0f, m.descent);
    ASSERT_EQ(0.0f, m.line_gap);
    ASSERT_EQ(100.0f, m.line_height());
}

UTEST(libstb_font_tests, test_glyph_lookup_advance_and_kerning) {
    const stb::font f = load();
    ASSERT_TRUE(f.has_glyph(U'A'));
    ASSERT_TRUE(f.has_glyph(0xE9));
    ASSERT_TRUE(f.has_glyph(0x1F600));
    ASSERT_FALSE(f.has_glyph(U'Z'));
    ASSERT_EQ(60.0f, f.advance(U'A', 100));
    ASSERT_EQ(50.0f, f.advance(U'B', 100));
    ASSERT_EQ(30.0f, f.advance(U' ', 100));
    ASSERT_EQ(-10.0f, f.kerning(U'A', U'B', 100));
    ASSERT_EQ(0.0f, f.kerning(U'B', U'A', 100));
}

UTEST(libstb_font_tests, test_render_glyph_is_an_exact_rectangle) {
    const stb::glyph a = load().render_glyph(U'A', 100);
    ASSERT_EQ(40, a.bitmap.width());
    ASSERT_EQ(70, a.bitmap.height());
    ASSERT_EQ(1, a.bitmap.channels());
    ASSERT_TRUE(all_255(a.bitmap));
    ASSERT_EQ(10, a.x_offset);
    ASSERT_EQ(-70, a.y_offset);
    ASSERT_EQ(60.0f, a.advance);

    const stb::glyph b = load().render_glyph(U'B', 100);
    ASSERT_EQ(30, b.bitmap.width());
    ASSERT_EQ(35, b.bitmap.height());
    ASSERT_EQ(-35, b.y_offset);
}

UTEST(libstb_font_tests, test_blank_glyph_has_no_bitmap) {
    const stb::glyph sp = load().render_glyph(U' ', 100);
    ASSERT_TRUE(sp.bitmap.empty());
    ASSERT_EQ(30.0f, sp.advance);
}

UTEST(libstb_font_tests, test_missing_glyph_falls_back_to_notdef) {
    const stb::glyph z = load().render_glyph(U'Z', 100);  // not in the font
    ASSERT_EQ(40, z.bitmap.width());                          // .notdef ink is 50..450 units
    ASSERT_EQ(50.0f, z.advance);
}

UTEST(libstb_font_tests, test_measure) {
    const stb::font f = load();
    const stb::text_size ab = f.measure("AB", 100);
    ASSERT_EQ(100.0f, ab.width);  // 60 - 10 (kern) + 50
    ASSERT_EQ(100.0f, ab.height);
    ASSERT_EQ(1, ab.lines);
    const stb::text_size two = f.measure("A\nAB", 100);
    ASSERT_EQ(100.0f, two.width);
    ASSERT_EQ(200.0f, two.height);
    ASSERT_EQ(2, two.lines);
    ASSERT_EQ(40.0f, f.measure("\xC3\xA9", 100).width);      // é: 2-byte UTF-8
    ASSERT_EQ(70.0f, f.measure("\xF0\x9F\x98\x80", 100).width);  // 😀: 4-byte UTF-8
}

UTEST(libstb_font_tests, test_render_places_ink_exactly) {
    const stb::text_bitmap t = load().render("AB", 100);
    const stb::image& im = t.bitmap;
    ASSERT_EQ(100, im.width());
    ASSERT_EQ(100, im.height());
    ASSERT_EQ(0, t.origin_x);
    ASSERT_EQ(0, t.origin_y);
    // A: x 10..49, y 10..79
    ASSERT_EQ(255, im(10, 10));
    ASSERT_EQ(255, im(49, 79));
    ASSERT_EQ(0, im(9, 10));
    ASSERT_EQ(0, im(50, 79));
    ASSERT_EQ(0, im(10, 9));
    // B: pen 50 (60 - 10 kern) + 10 = x 60..89, y 45..79
    ASSERT_EQ(255, im(60, 45));
    ASSERT_EQ(255, im(89, 79));
    ASSERT_EQ(0, im(59, 45));
    ASSERT_EQ(0, im(60, 44));
}

UTEST(libstb_font_tests, test_render_multiline) {
    const stb::text_bitmap t = load().render("A\nA", 100);
    ASSERT_EQ(200, t.bitmap.height());
    ASSERT_EQ(255, t.bitmap(10, 10));    // first line
    ASSERT_EQ(255, t.bitmap(10, 110));   // second line: one line_height (100) lower
    ASSERT_EQ(0, t.bitmap(10, 100));
}

UTEST(libstb_font_tests, test_render_errors) {
    const stb::font f = load();
    ASSERT_THROWS(f.render("", 100), std::invalid_argument);
    ASSERT_THROWS(f.render("\xFF", 100), std::invalid_argument);   // malformed UTF-8
    ASSERT_THROWS(f.render("A", 100, 10), stb::limit_error);    // 60x100 > 10 bytes
}

UTEST(libstb_font_tests, test_pixel_height_is_validated) {
    const stb::font f = load();
    for (float bad : {0.0f, -1.0f, 3000.0f, std::nanf(""), INFINITY}) {
        ASSERT_THROWS(f.metrics(bad), std::invalid_argument);
        ASSERT_THROWS(f.render_glyph(U'A', bad), std::invalid_argument);
        ASSERT_THROWS(f.measure("A", bad), std::invalid_argument);
    }
}

UTEST(libstb_font_tests, test_atlas) {
    const stb::atlas a = load().make_atlas(U"AAB", 100, 128, 128);  // duplicate 'A' ignored
    ASSERT_EQ(2u, a.glyphs().size());
    ASSERT_EQ(128, a.bitmap().width());
    ASSERT_EQ(1, a.bitmap().channels());

    const stb::atlas_glyph* g = a.find(U'A');
    ASSERT_TRUE(g != nullptr);
    ASSERT_EQ(40, g->x1 - g->x0);
    ASSERT_EQ(70, g->y1 - g->y0);
    ASSERT_EQ(10.0f, g->xoff);
    ASSERT_EQ(-70.0f, g->yoff);
    ASSERT_EQ(60.0f, g->advance);
    for (int y = g->y0; y < g->y1; ++y)
        for (int x = g->x0; x < g->x1; ++x) ASSERT_EQ(255, a.bitmap()(x, y));
    ASSERT_TRUE(a.find(U'B') != nullptr);
    ASSERT_TRUE(a.find(U'Z') == nullptr);
}

UTEST(libstb_font_tests, test_atlas_errors) {
    const stb::font f = load();
    ASSERT_THROWS(f.make_atlas(U"AB", 100, 16, 16), stb::limit_error);  // does not fit
    ASSERT_THROWS(f.make_atlas(U"", 100, 64, 64), std::invalid_argument);
    ASSERT_THROWS(f.make_atlas(U"A", 100, 0, 64), std::invalid_argument);
    ASSERT_THROWS(f.make_atlas(U"A", 100, 64, 64, -1), std::invalid_argument);
}

UTEST(libstb_font_tests, test_loading_errors) {
    const std::string junk = "definitely not a font";
    ASSERT_THROWS(stb::font::from_memory({junk.begin(), junk.end()}), stb::decode_error);
    ASSERT_THROWS(stb::font::from_memory({}), stb::decode_error);
    ASSERT_THROWS(stb::font::from_memory({junk.begin(), junk.end()}, -1), std::invalid_argument);
    ASSERT_THROWS(stb::font::open("/definitely/missing.ttf"), stb::io_error);
    // a single-face file has no face #1
    ASSERT_THROWS(stb::font::open(std::string(LIBSTB_TEST_DATA_DIR) + "/libstb-test.ttf", 1), stb::decode_error);
}

UTEST(libstb_font_tests, test_copies_share_the_font_and_outlive_the_original) {
    stb::font copy = [] {
        stb::font original = load();
        return original;  // original destroyed here
    }();
    ASSERT_EQ(60.0f, copy.advance(U'A', 100));
}

UTEST(libstb_font_tests, test_concurrent_rendering) {
    const stb::font f = load();
    const stb::text_bitmap ref = f.render("AB\nBA", 100);
    std::atomic<int> bad{0};
    std::vector<std::thread> ts;
    for (int t = 0; t < 8; ++t)
        ts.emplace_back([&] {
            for (int i = 0; i < 200; ++i)
                if (!testutil::same(f.render("AB\nBA", 100).bitmap, ref.bitmap)) ++bad;
        });
    for (auto& th : ts) th.join();
    ASSERT_EQ(0, bad.load());
}

// ---------------------------------------------------------------- estimates
// Widths are 1/2048 em from the Liberation tables. For sans, ascent - descent is 2288 units, so at
// pixel_height = 100 one unit is 100 / 2288 px (the same scale font::measure uses).

UTEST(libstb_font_estimate_tests, test_sans_widths_are_exact_table_values) {
    // 'i' = 455 units, 'W' = 1933 units, ' ' = 569 units
    const float s = 100.0f / 2288.0f;
    ASSERT_NEAR(455 * s, stb::estimate_text("i", 100).width, 1e-3f);
    ASSERT_NEAR((1933 + 455 + 569) * s, stb::estimate_text("Wi ", 100).width, 1e-3f);
}

UTEST(libstb_font_estimate_tests, test_mono_is_fixed_pitch) {
    const float one = stb::estimate_text("i", 50, stb::font_family::mono).width;
    ASSERT_NEAR(one, stb::estimate_text("W", 50, stb::font_family::mono).width, 1e-4f);
    ASSERT_NEAR(one * 5, stb::estimate_text("hello", 50, stb::font_family::mono).width, 1e-3f);
}

UTEST(libstb_font_estimate_tests, test_lines_height_and_metrics) {
    const stb::font_metrics m = stb::estimate_metrics(100);
    const stb::text_size two = stb::estimate_text("ab\r\nabcd", 100);
    ASSERT_EQ(2, two.lines);
    ASSERT_NEAR(2 * m.line_height(), two.height, 1e-3f);
    ASSERT_NEAR(stb::estimate_text("abcd", 100).width, two.width, 1e-4f);  // widest line, '\r' ignored
    ASSERT_NEAR(100.0f, m.ascent - m.descent, 1e-3f);                       // em height = pixel_height
    ASSERT_EQ(1, stb::estimate_text("", 100).lines);
    ASSERT_EQ(0.0f, stb::estimate_text("", 100).width);
}

UTEST(libstb_font_estimate_tests, test_non_latin_rules) {
    const float em = 100.0f * 2048.0f / 2288.0f;  // 1 em = 2048 units
    ASSERT_NEAR(em, stb::estimate_text("\xE4\xB8\xAD", 100).width, 1e-3f);          // CJK: 1 em
    ASSERT_NEAR(em, stb::estimate_text("\xF0\x9F\x98\x80", 100).width, 1e-3f);      // emoji: 1 em
    ASSERT_EQ(0.0f, stb::estimate_text("\xCC\x81", 100).width);                     // combining acute: 0
    ASSERT_TRUE(stb::estimate_text("\xD0\x96", 100).width > 0.0f);                  // Cyrillic: average
    ASSERT_NEAR(stb::estimate_text("\xE2\x80\x94", 100).width, 100.0f * 2048 / 2288, 1e-2f);  // em dash
}

UTEST(libstb_font_estimate_tests, test_errors) {
    ASSERT_THROWS(stb::estimate_text("\xFF", 16), std::invalid_argument);       // malformed UTF-8
    for (float bad : {0.0f, -1.0f, 3000.0f, std::nanf(""), INFINITY}) {
        ASSERT_THROWS(stb::estimate_text("A", bad), std::invalid_argument);
        ASSERT_THROWS(stb::estimate_metrics(bad), std::invalid_argument);
    }
}

// --- draw_text: at 100 px the test font's "A" is a solid rectangle, x 10..49 and y 10..79 of the box.

namespace {
stb::image filled(int w, int h, int c, std::uint8_t v) {
    return stb::image(w, h, testutil::fmt(c), std::vector<std::uint8_t>(std::size_t(w) * std::size_t(h) * std::size_t(c), v));
}
const std::uint8_t* px(const stb::image& im, int x, int y) {
    return im.data() + std::size_t(y) * im.stride() + std::size_t(x) * std::size_t(im.channels());
}
}  // namespace

UTEST(libstb_font_tests, test_draw_text_paints_the_glyph_where_asked) {
    const stb::image white = filled(200, 200, 3, 255);
    const stb::image out = load().draw_text(white, "A", 100, 20, 30, stb::color(255, 0, 0));
    ASSERT_EQ(3, out.channels());
    // The glyph covers x 30..69, y 40..109.
    ASSERT_EQ(255, px(out, 30, 40)[0]);
    ASSERT_EQ(0, px(out, 30, 40)[1]);
    ASSERT_EQ(0, px(out, 69, 109)[2]);
    ASSERT_EQ(255, px(out, 29, 40)[1]);   // untouched around it
    ASSERT_EQ(255, px(out, 30, 39)[1]);
    ASSERT_EQ(255, px(out, 70, 109)[1]);
    ASSERT_EQ(255, px(white, 30, 40)[1]);  // the source is not modified
}

UTEST(libstb_font_tests, test_draw_text_alpha_scales_the_coverage) {
    const stb::image out = load().draw_text(filled(100, 100, 3, 0), "A", 100, 0, 0, stb::color(200, 200, 200, 128));
    ASSERT_EQ(100, px(out, 10, 10)[0]);   // 200 * 128 / 255 over black
}

UTEST(libstb_font_tests, test_draw_text_gray_and_rgba_destinations) {
    const stb::font f = load();
    const stb::image gray = f.draw_text(filled(100, 100, 1, 0), "A", 100, 0, 0, stb::color(255, 255, 255));
    ASSERT_EQ(1, gray.channels());
    ASSERT_EQ(255, gray(10, 10));
    ASSERT_EQ(0, gray(9, 10));
    const stb::image rgba = f.draw_text(filled(100, 100, 4, 0), "A", 100, 0, 0, stb::color(10, 20, 30));
    ASSERT_EQ(4, rgba.channels());
    ASSERT_EQ(30, px(rgba, 10, 10)[2]);
    ASSERT_EQ(255, px(rgba, 10, 10)[3]);  // opaque text on transparent black
    ASSERT_EQ(0, px(rgba, 9, 10)[3]);
}

UTEST(libstb_font_tests, test_draw_text_is_clipped_at_the_edges) {
    const stb::font f = load();
    const stb::image white = filled(50, 50, 1, 255);
    const stb::image part = f.draw_text(white, "A", 100, -30, -10, stb::color());
    ASSERT_EQ(0, part(0, 0));      // glyph x -20..19, y 0..69: its right part lands in the image
    ASSERT_EQ(0, part(19, 49));
    ASSERT_EQ(255, part(20, 0));
    const stb::image away = f.draw_text(white, "A", 100, 500, 500, stb::color());
    ASSERT_EQ(255, away(25, 25));  // fully outside: an unchanged copy
}

UTEST(libstb_font_tests, test_draw_text_errors) {
    const stb::font f = load();
    ASSERT_THROWS(f.draw_text(filled(10, 10, 3, 0), "", 100, 0, 0), std::invalid_argument);
    ASSERT_THROWS(f.draw_text(stb::image(), "A", 100, 0, 0), std::invalid_argument);
    ASSERT_THROWS(f.draw_text(filled(10, 10, 3, 0), "A", 0, 0, 0), std::invalid_argument);
}

UTEST(libstb_font_tests, test_draw_text_takes_named_and_hex_colors) {
    const stb::font f = load();
    using namespace stb::color_literals;
    const stb::image a = f.draw_text(filled(100, 100, 3, 0), "A", 100, 0, 0, "red"_c);
    ASSERT_EQ(255, px(a, 10, 10)[0]);
    ASSERT_EQ(0, px(a, 10, 10)[1]);
    const stb::image b = f.draw_text(filled(100, 100, 3, 0), "A", 100, 0, 0, stb::color("#0a141e"));
    ASSERT_EQ(10, px(b, 10, 10)[0]);
    ASSERT_EQ(30, px(b, 10, 10)[2]);
}

UTEST(libstb_font_tests, test_canvas_draws_many_texts_on_one_copy) {
    const stb::image white = filled(300, 100, 3, 255);
    stb::canvas c(white);
    c.set_font(load(), 100).set_color("red");
    c.add_text("A", 0, 0);
    c.add_text("A", 100, 0).color(stb::color(0, 0, 255));      // this text only
    c.add_text("A", 200, 0);
    const stb::image out = c.finish();
    ASSERT_EQ(300, out.width());
    ASSERT_EQ(255, px(out, 10, 10)[0]);                              // red
    ASSERT_EQ(0, px(out, 10, 10)[1]);
    ASSERT_EQ(255, px(out, 110, 10)[2]);                             // blue
    ASSERT_EQ(0, px(out, 110, 10)[0]);
    ASSERT_EQ(0, px(out, 210, 10)[1]);                               // back to red
    ASSERT_EQ(255, px(white, 10, 10)[1]);                            // the input image is untouched
}

UTEST(libstb_font_tests, test_canvas_text_takes_the_defaults_when_it_is_added) {
    const stb::image white = filled(200, 100, 3, 255);
    stb::canvas c(white);
    c.set_font(load(), 100).set_color("red");
    c.add_text("A", 0, 0);
    c.set_color("blue");                                             // later: must not touch the first text
    c.add_text("A", 100, 0);
    const stb::image out = c.finish();
    ASSERT_EQ(255, px(out, 10, 10)[0]);
    ASSERT_EQ(0, px(out, 10, 10)[2]);
    ASSERT_EQ(255, px(out, 110, 10)[2]);
    ASSERT_EQ(0, px(out, 110, 10)[0]);
}

UTEST(libstb_font_tests, test_canvas_matches_draw_text_and_needs_a_font) {
    const stb::image white = filled(100, 100, 3, 255);
    {
        stb::canvas c(white);
        c.add_text("A", 0, 0);
        ASSERT_THROWS(c.finish(), std::invalid_argument);   // no font anywhere
    }
    stb::canvas c(white);
    c.set_font(load(), 100).add_text("A", 5, 7).color(stb::color(10, 20, 30, 200));
    const stb::image got = c.finish();
    const stb::image once = load().draw_text(white, "A", 100, 5, 7, stb::color(10, 20, 30, 200));
    ASSERT_TRUE(std::memcmp(got.data(), once.data(), std::size_t(once.stride()) * once.height()) == 0);
    // a text can bring its own font instead of the canvas default
    stb::canvas d(white);
    d.add_text("A", 5, 7).font(load(), 100).color(stb::color(10, 20, 30, 200));
    const stb::image own = d.finish();
    ASSERT_TRUE(std::memcmp(own.data(), once.data(), std::size_t(once.stride()) * once.height()) == 0);
}

UTEST(libstb_font_tests, test_canvas_set_size_and_order) {
    const stb::image white = filled(200, 200, 1, 255);
    stb::canvas c(white);
    c.set_font(load(), 100);
    c.add_text("A", 0, 0).size(40);
    const stb::image at_40 = load().draw_text(white, "A", 40, 0, 0);
    stb::image out = c.finish();
    ASSERT_TRUE(std::memcmp(out.data(), at_40.data(), std::size_t(at_40.stride()) * at_40.height()) == 0);
    // drawn in the order added: the later text is on top (opaque white over opaque black)
    stb::canvas d(white);
    d.set_font(load(), 100);
    d.add_text("A", 0, 0).color(stb::color(0, 0, 0));
    d.add_text("A", 0, 0).color(stb::color(255, 255, 255));
    const stb::image top = d.finish();
    ASSERT_EQ(255, top(10, 10));
}

UTEST(libstb_font_tests, test_blend_changes_the_image_it_is_called_on_and_a_copy_keeps_the_source) {
    const stb::image base = filled(20, 20, 3, 100);
    const stb::image over(4, 4, stb::pixel_format::rgba, std::vector<std::uint8_t>(64, 200));
    stb::image a = base.copy();
    a.blend(over, 18, -2);
    const stb::image b = base.copy().blend(over, 18, -2);
    ASSERT_TRUE(std::memcmp(a.data(), b.data(), std::size_t(b.stride()) * b.height()) == 0);
    ASSERT_EQ(100, px(base, 19, 0)[0]);              // the copy was blended, base was left alone
    ASSERT_NE(100, px(a, 19, 0)[0]);
}

UTEST(libstb_font_tests, test_draw_text_align_puts_x_at_the_centre_or_right_edge) {
    const stb::font f = load();
    const stb::image white = filled(400, 100, 1, 255);
    const float w = f.measure("A", 100).width;
    const stb::color black;
    // The glyph's ink starts 10 px into the layout box (see above).
    const int centre0 = 200 - int(std::lround(w * 0.5f)) + 10;
    const stb::image c = f.draw_text(white, "A", 100, 200, 0, black, stb::text_align::center);
    ASSERT_EQ(0, c(centre0, 10));
    ASSERT_EQ(255, c(centre0 - 1, 10));
    const int right0 = 300 - int(std::lround(w)) + 10;
    const stb::image r = f.draw_text(white, "A", 100, 300, 0, black, stb::text_align::right);
    ASSERT_EQ(0, r(right0, 10));
    ASSERT_EQ(255, r(right0 - 1, 10));
    // left is the default
    const stb::image l = f.draw_text(white, "A", 100, 50, 0, black, stb::text_align::left);
    const stb::image d = f.draw_text(white, "A", 100, 50, 0);
    ASSERT_TRUE(std::memcmp(l.data(), d.data(), std::size_t(d.stride()) * d.height()) == 0);
}

UTEST(libstb_font_tests, test_draw_text_align_centres_every_line_on_x) {
    const stb::font f = load();
    const stb::image white = filled(400, 400, 1, 255);
    const stb::text_size all = f.measure("A\nAAA", 100);
    const float pitch = all.height / float(all.lines);
    const int row2 = int(std::lround(pitch)) + 10;
    const stb::image img = f.draw_text(white, "A\nAAA", 100, 200, 0, stb::color(), stb::text_align::center);
    const int a0 = 200 - int(std::lround(f.measure("A", 100).width * 0.5f)) + 10;
    const int a1 = 200 - int(std::lround(f.measure("AAA", 100).width * 0.5f)) + 10;
    ASSERT_TRUE(a1 < a0);                 // the longer line starts further left
    ASSERT_EQ(0, img(a0, 10));
    ASSERT_EQ(255, img(a0 - 1, 10));
    ASSERT_EQ(0, img(a1, row2));
    ASSERT_EQ(255, img(a1 - 1, row2));
    ASSERT_EQ(255, img(a1, 10));          // line 1 is not wide enough to reach there
    // a blank line only moves the next one down
    const stb::image gap = f.draw_text(white, "A\n\nA", 100, 200, 0, stb::color(), stb::text_align::center);
    ASSERT_EQ(0, gap(a0, int(std::lround(2 * f.measure("A\n\nA", 100).height / 3)) + 10));
}

UTEST(libstb_font_tests, test_canvas_align) {
    const stb::font f = load();
    stb::canvas c(filled(400, 100, 1, 255));
    c.set_font(f, 100).set_align(stb::text_align::right);
    c.add_text("A", 300, 0);                                         // the canvas default
    c.add_text("A", 100, 0).align(stb::text_align::left);        // this text only
    const stb::image out = c.finish();
    const int right0 = 300 - int(std::lround(f.measure("A", 100).width)) + 10;
    ASSERT_EQ(0, out(right0, 10));
    ASSERT_EQ(0, out(110, 10));
}


UTEST(libstb_font_tests, test_canvas_background_box_and_padding) {
    const stb::font f = load();
    const stb::text_size s = f.measure("A", 100);
    const int w = int(std::lround(s.width)), h = int(std::lround(s.height));
    stb::canvas c(filled(300, 300, 3, 255));
    c.set_font(f, 100);
    c.add_text("A", 50, 60).bg_color("red").padding(10).color(stb::color(0, 0, 255));
    const stb::image out = c.finish();
    // the box is the layout box grown by 10 on every side, in red; outside it the image is white
    ASSERT_EQ(255, px(out, 50 - 10, 60 - 10)[0]);
    ASSERT_EQ(0, px(out, 50 - 10, 60 - 10)[1]);
    ASSERT_EQ(0, px(out, 50 + w + 9, 60 + h + 9)[1]);
    ASSERT_EQ(255, px(out, 50 - 11, 60 + 5)[1]);
    ASSERT_EQ(255, px(out, 50 + w + 10, 60 + 5)[1]);
    ASSERT_EQ(255, px(out, 50 + 5, 60 - 11)[1]);
    ASSERT_EQ(255, px(out, 50 + 5, 60 + h + 10)[1]);
    // the text itself is drawn over the background
    ASSERT_EQ(255, px(out, 60, 70)[2]);
    ASSERT_EQ(0, px(out, 60, 70)[0]);
}

UTEST(libstb_font_tests, test_canvas_background_follows_align_and_clips) {
    const stb::font f = load();
    const int w = int(std::lround(f.measure("A", 100).width));
    stb::canvas c(filled(400, 200, 1, 255));
    c.set_font(f, 100);
    c.add_text("A", 300, 0).align(stb::text_align::right).bg_color(stb::color(0, 0, 0)).padding(5);
    c.add_text("A", 0, 0).bg_color(stb::color(0, 0, 0)).padding(1000).color(stb::color(0, 0, 0));  // clipped, no huge allocation
    const stb::image out = c.finish();
    ASSERT_EQ(0, out(0, 0));
    ASSERT_EQ(0, out(399, 199));
    stb::canvas d(filled(400, 200, 1, 255));
    d.set_font(f, 100);
    d.add_text("A", 300, 20).align(stb::text_align::right).bg_color(stb::color(0, 0, 0)).padding(5).color(stb::color(255, 255, 255));
    const stb::image r = d.finish();
    ASSERT_EQ(0, r(300 - w - 5, 20 - 5));
    ASSERT_EQ(255, r(300 - w - 6, 20 + 3));
    ASSERT_EQ(0, r(300 + 4, 20 + 3));
    ASSERT_EQ(255, r(300 + 5, 20 + 3));
}

UTEST(libstb_font_tests, test_canvas_font_without_size_keeps_the_size_and_finish_is_final) {
    const stb::image white = filled(100, 100, 3, 255);
    stb::canvas c(white);
    c.set_size(100);
    c.add_text("A", 5, 7).font(load());                    // size from the canvas
    auto& kept = c.add_text("B", 0, 0);
    ASSERT_THROWS(kept.padding(-1), std::invalid_argument);
    stb::canvas c2(white);
    c2.set_font(load(), 100).add_text("A", 5, 7);
    const stb::image once = load().draw_text(white, "A", 100, 5, 7);
    stb::image a = c2.finish();
    ASSERT_TRUE(std::memcmp(a.data(), once.data(), std::size_t(once.stride()) * once.height()) == 0);
    ASSERT_THROWS(c2.add_text("A", 0, 0), std::invalid_argument);
    ASSERT_THROWS(c2.set_color("red"), std::invalid_argument);
    ASSERT_THROWS(c2.finish(), std::invalid_argument);
    ASSERT_TRUE(c2.finished());
}

// The same scene is built by test_canvas_matches_the_cpp_golden_hash in tests/python/test_font.py:
// both must reach this value, so C++ and Python draw byte-identical pixels.
UTEST(libstb_font_tests, test_canvas_matches_the_python_golden_hash) {
    const stb::font f = load();
    stb::canvas c(filled(200, 120, 3, 128));
    c.set_font(f, 40).set_color("white");
    c.add_text("AA", 10, 5);
    c.add_text("A\nAAA", 100, 5).align(stb::text_align::center).color("#ffcc00").bg_color("#222").padding(6);
    c.add_text("AA", 190, 70).align(stb::text_align::right).color({255, 255, 255, 120}).bg_color({0, 0, 0, 90}).padding(4).size(24);
    c.add_text("A", 5, 80).font(f).size(30).color("red");
    const stb::image out = c.finish();
    std::uint64_t h = 0xCBF29CE484222325ull;
    for (int row = 0; row < out.height(); ++row) {
        const std::uint8_t* p = out.data() + std::size_t(row) * out.stride();
        for (int i = 0; i < out.width() * out.channels(); ++i) h = (h ^ p[i]) * 0x100000001B3ull;
    }
    ASSERT_TRUE(h == 0xd7f088b011c4d0ddull);
}

// ---- shapes on a canvas ----

static bool is_color(const stb::image& im, int x, int y, int r, int g, int b) {
    const std::uint8_t* p = px(im, x, y);
    return p[0] == r && p[1] == g && p[2] == b;
}

UTEST(libstb_shape_tests, test_rect_has_sharp_edges_and_defaults_to_the_canvas_colour) {
    stb::canvas c(filled(30, 30, 3, 255));
    c.set_color("blue");
    c.add_rect(5, 5, 10, 8);                                   // filled with the canvas colour
    c.add_rect(20, 20, 5, 5).fill("red");
    const stb::image out = c.finish();
    ASSERT_TRUE(is_color(out, 5, 5, 0, 0, 255) && is_color(out, 14, 12, 0, 0, 255));
    ASSERT_TRUE(is_color(out, 4, 5, 255, 255, 255) && is_color(out, 15, 5, 255, 255, 255));
    ASSERT_TRUE(is_color(out, 5, 4, 255, 255, 255) && is_color(out, 5, 13, 255, 255, 255));
    ASSERT_TRUE(is_color(out, 20, 20, 255, 0, 0) && is_color(out, 24, 24, 255, 0, 0));
}

UTEST(libstb_shape_tests, test_stroke_is_drawn_inside_the_box) {
    stb::canvas c(filled(30, 30, 3, 255));
    c.add_rect(0, 0, 20, 20).no_fill().stroke(3, "black");
    const stb::image out = c.finish();
    ASSERT_TRUE(is_color(out, 0, 10, 0, 0, 0) && is_color(out, 2, 10, 0, 0, 0));
    ASSERT_TRUE(is_color(out, 3, 10, 255, 255, 255) && is_color(out, 10, 10, 255, 255, 255));   // not filled
    ASSERT_TRUE(is_color(out, 19, 10, 0, 0, 0) && is_color(out, 20, 10, 255, 255, 255));        // not outside the box
    ASSERT_TRUE(is_color(out, 10, 0, 0, 0, 0) && is_color(out, 10, 19, 0, 0, 0));
}

UTEST(libstb_shape_tests, test_rounded_corners_and_circle_area) {
    stb::canvas c(filled(40, 40, 3, 255));
    c.set_color("black");
    c.add_rect(0, 0, 20, 20).radius(10);                       // a circle
    c.add_ellipse(20, 0, 20, 20);
    const stb::image out = c.finish();
    ASSERT_TRUE(is_color(out, 0, 0, 255, 255, 255));            // the corner is cut away
    ASSERT_TRUE(is_color(out, 10, 10, 0, 0, 0));
    bool soft = false;
    double rounded = 0, ellipse = 0;
    for (int y = 0; y < 20; ++y) {
        for (int x = 0; x < 20; ++x) {
            const int a = px(out, x, y)[0], b = px(out, x + 20, y)[0];
            soft = soft || (a > 10 && a < 245);
            rounded += (255 - a) / 255.0;
            ellipse += (255 - b) / 255.0;
        }
    }
    ASSERT_TRUE(soft);                                          // edge pixels are partly covered
    const double area = 3.14159265358979 * 10 * 10;
    ASSERT_TRUE(std::fabs(rounded - area) < 2.0);               // the soft edge keeps the area right
    ASSERT_TRUE(std::fabs(ellipse - area) < 2.0);
}

UTEST(libstb_shape_tests, test_line_width_alpha_clipping_and_order) {
    stb::canvas c(filled(20, 12, 3, 255));
    c.set_color("black");
    c.add_line(2, 5, 17, 5);                                    // width 1: exactly row 5
    c.add_line(2, 8, 17, 8).stroke(3, stb::color(0, 0, 0, 128));
    const stb::image out = c.finish();
    ASSERT_TRUE(is_color(out, 2, 5, 0, 0, 0) && is_color(out, 17, 5, 0, 0, 0));
    ASSERT_TRUE(is_color(out, 1, 5, 255, 255, 255) && is_color(out, 18, 5, 255, 255, 255));
    ASSERT_TRUE(is_color(out, 10, 4, 255, 255, 255) && is_color(out, 10, 6, 255, 255, 255));
    for (int row = 7; row <= 9; ++row) {                                    // translucent, 3 px wide: rows 7 to 9
        ASSERT_TRUE(px(out, 10, row)[0] >= 126 && px(out, 10, row)[0] <= 128);
    }
    ASSERT_TRUE(is_color(out, 10, 6, 255, 255, 255) && is_color(out, 10, 10, 255, 255, 255));
    // an even width straddles pixel rows: width 2 at row 8 covers half of rows 7 and 9
    stb::canvas two(filled(20, 12, 3, 255));
    two.add_line(2, 8, 17, 8).stroke(2, "black");
    const stb::image t = two.finish();
    ASSERT_TRUE(is_color(t, 10, 8, 0, 0, 0));
    ASSERT_TRUE(px(t, 10, 7)[0] >= 126 && px(t, 10, 7)[0] <= 129 && px(t, 10, 9)[0] >= 126 && px(t, 10, 9)[0] <= 129);

    stb::canvas d(filled(20, 20, 3, 255));
    d.add_rect(-1000000, -1000000, 2000000, 2000000).fill("black");   // clipped, no giant layer
    d.add_rect(5, 5, 5, 5).fill("red");                                // later = on top
    const stb::image big = d.finish();
    ASSERT_TRUE(is_color(big, 0, 0, 0, 0, 0) && is_color(big, 19, 19, 0, 0, 0));
    ASSERT_TRUE(is_color(big, 5, 5, 255, 0, 0));
    stb::canvas e(filled(20, 20, 3, 255));
    e.add_rect(100, 100, 5, 5);                                         // entirely outside: nothing happens
    ASSERT_TRUE(is_color(e.finish(), 0, 0, 255, 255, 255));
}

UTEST(libstb_shape_tests, test_shapes_and_texts_are_drawn_in_the_order_added_and_need_no_font) {
    const stb::font f = load();
    stb::canvas c(filled(100, 100, 3, 255));
    c.set_font(f, 100).set_color("black");
    c.add_text("A", 0, 0);
    c.add_rect(0, 0, 100, 100).fill("white");                           // covers the text
    ASSERT_TRUE(is_color(c.finish(), 10, 10, 255, 255, 255));
    stb::canvas d(filled(10, 10, 3, 255));
    d.add_rect(0, 0, 5, 5);                                             // no font needed for shapes
    ASSERT_TRUE(is_color(d.finish(), 0, 0, 0, 0, 0));                   // black: the default canvas colour
}

UTEST(libstb_shape_tests, test_errors) {
    stb::canvas c(filled(20, 20, 3, 255));
    ASSERT_THROWS(c.add_rect(0, 0, 0, 5), std::invalid_argument);
    ASSERT_THROWS(c.add_ellipse(0, 0, 5, -1), std::invalid_argument);
    auto& e = c.add_ellipse(0, 0, 5, 5);
    ASSERT_THROWS(e.radius(2), std::invalid_argument);
    ASSERT_THROWS(e.stroke(0), std::invalid_argument);
    ASSERT_THROWS(e.stroke(-1, "red"), std::invalid_argument);
    auto& r = c.add_rect(0, 0, 5, 5);
    ASSERT_THROWS(r.radius(-1), std::invalid_argument);
    auto& l = c.add_line(0, 0, 5, 5);
    ASSERT_THROWS(l.fill("red"), std::invalid_argument);
    ASSERT_THROWS(l.no_fill(), std::invalid_argument);
    ASSERT_THROWS(l.radius(1), std::invalid_argument);
    c.finish();
    ASSERT_THROWS(c.add_rect(0, 0, 5, 5), std::invalid_argument);
    ASSERT_THROWS(r.fill("red"), std::invalid_argument);
}

// Shapes and texts together; test_canvas_shapes_match_the_cpp_golden_hash in tests/python/test_font.py
// builds the same scene and must reach the same value.
UTEST(libstb_shape_tests, test_canvas_shapes_match_the_python_golden_hash) {
    const stb::font f = load();
    stb::canvas c(filled(200, 120, 3, 128));
    c.set_font(f, 30).set_color("white");
    c.add_rect(10, 10, 80, 50).fill("#224488").radius(12).stroke(3, "white");
    c.add_ellipse(100, 10, 90, 50).fill({255, 200, 0, 160}).stroke(2, {0, 0, 0, 200});
    c.add_line(5, 100, 195, 70).stroke(3, "red");
    c.add_line(5, 110, 195, 110);
    c.add_rect(60, 75, 70, 36).no_fill().stroke(2, "black");
    c.add_text("AA", 70, 80).color("black");
    const stb::image out = c.finish();
    std::uint64_t h = 0xCBF29CE484222325ull;
    for (int row = 0; row < out.height(); ++row) {
        const std::uint8_t* p = out.data() + std::size_t(row) * out.stride();
        for (int i = 0; i < out.width() * out.channels(); ++i) h = (h ^ p[i]) * 0x100000001B3ull;
    }
    ASSERT_TRUE(h == 0x49444ac71d1c9d17ull);
}

// ---- right-to-left text: shape_for_display (no font needed: every form is assumed present) ----

static std::u32string shaped(const std::u32string& s) { return stb::shape_for_display(s); }

UTEST(libstb_shaping_tests, test_left_to_right_text_is_returned_unchanged) {
    ASSERT_TRUE(shaped(U"Hello, world 123") == U"Hello, world 123");
    ASSERT_TRUE(shaped(U"line one\nline two\n") == U"line one\nline two\n");
    ASSERT_TRUE(shaped(U"") == U"");
    ASSERT_FALSE(stb::has_rtl(U"Hello"));
    ASSERT_TRUE(stb::has_rtl(U"a \u0633"));
}

UTEST(libstb_shaping_tests, test_letters_take_their_joined_forms_and_the_line_is_reversed) {
    // seen lam alef meem: seen initial, lam-alef final ligature joined to it, then meem isolated.
    // Logical order seen, lam, alef, meem. Shaped: seen(initial) lam-alef(final) meem(isolated).
    // Displayed right to left, so the visual string is reversed: meem, lam-alef, seen.
    ASSERT_TRUE(shaped(U"\u0633\u0644\u0627\u0645") == U"\uFEE1\uFEFC\uFEB3");
    // a lone letter is isolated
    ASSERT_TRUE(shaped(U"\u0633") == U"\uFEB1");
    // dual joining letter between two others is medial: ba ba ba -> initial, medial, final
    ASSERT_TRUE(shaped(U"\u0628\u0628\u0628") == U"\uFE90\uFE92\uFE91");
    // a right-joining letter (alef) does not join the letter after it: ba alef ba -> ba(initial) alef(final) ba(isolated) in logical order, reversed for display
    ASSERT_TRUE(shaped(U"\u0628\u0627\u0628") == U"\uFE8F\uFE8E\uFE91");
}

UTEST(libstb_shaping_tests, test_persian_letters_and_the_non_joiner) {
    // peh (U+067E) has its own forms: initial FB58, final FB57
    ASSERT_TRUE(shaped(U"\u067E\u067E") == U"\uFB57\uFB58");
    // a zero width non-joiner stops the joining and is not drawn: ba ZWNJ ba -> two isolated letters
    // (nothing joins across the ZWNJ and neither ba has a joining neighbour on its other side).
    ASSERT_TRUE(shaped(U"\u0628\u200C\u0628") == U"\uFE8F\uFE8F");
    // a zero width joiner forces the join
    ASSERT_TRUE(shaped(U"\u0628\u200D") == U"\uFE91");
    ASSERT_TRUE(shaped(U"\u0628\u200D").find(U'\u200D') == std::u32string::npos);
}

UTEST(libstb_shaping_tests, test_marks_stay_after_their_letter_and_do_not_break_joining) {
    // ba, fatha, ba: the fatha is transparent, so the two letters still join; marks follow their letter
    // after reordering. Shaped logical: ba(initial) fatha ba(final); visual (reversed clusters): ba(final) ba(initial) fatha.
    const std::u32string v = shaped(U"\u0628\u064E\u0628");
    ASSERT_EQ(3u, v.size());
    ASSERT_TRUE(v[0] == U'\uFE90' && v[1] == U'\uFE91' && v[2] == U'\u064E');
}

UTEST(libstb_shaping_tests, test_bidirectional_order_of_mixed_text) {
    // Arabic paragraph: "ab" stays in order inside it, whole line is mirrored around it.
    // logical: seen space a b space seen   -> visual: seen(iso) space a b space seen(iso)  (seen,space,ab,space,seen palindromic)
    ASSERT_TRUE(shaped(U"\u0633 ab \u0633") == U"\uFEB1 ab \uFEB1");
    // logical: alef ba then Latin "xy": RTL paragraph, Latin run goes to the left of the Arabic word.
    // alef joins only to its right, so ba after it is isolated (FE8F) and alef is isolated (FE8D).
    ASSERT_TRUE(shaped(U"\u0627\u0628 xy") == U"xy \uFE8F\uFE8D");
    // Latin paragraph with an Arabic word inside: the word is reversed in place
    ASSERT_TRUE(shaped(U"go \u0627\u0628 go") == U"go \uFE8F\uFE8D go");
    // digits keep their order inside right-to-left text
    ASSERT_TRUE(shaped(U"\u0627 123 \u0627") == U"\uFE8D 123 \uFE8D");
    ASSERT_TRUE(shaped(U"\u0627\u06F1\u06F2\u06F3") == U"\u06F1\u06F2\u06F3\uFE8D");
    // brackets are mirrored in right-to-left text
    ASSERT_TRUE(shaped(U"(\u0627)") == U"(\uFE8D)");
}

UTEST(libstb_shaping_tests, test_lines_are_independent_and_trailing_space_stays_put) {
    ASSERT_TRUE(shaped(U"\u0633\n\u0633") == U"\uFEB1\n\uFEB1");
    ASSERT_TRUE(shaped(U"abc\n\u0627\u0628") == U"abc\n\uFE8F\uFE8D");
    // trailing whitespace stays at the end of the line, which is the visual left in a right-to-left paragraph
    const std::u32string t = shaped(U"\u0627\u0628 ");
    ASSERT_TRUE(t == U" \uFE8F\uFE8D");
    ASSERT_TRUE(shaped(U"a\r\n\u0627") == U"a\r\n\uFE8D");  // CR only matters in lines that are shaped
}

UTEST(libstb_shaping_tests, test_a_missing_form_falls_back_to_the_plain_letter) {
    auto only_plain = [](char32_t cp) { return cp < 0xFB00; };  // a font with no presentation forms
    ASSERT_TRUE(stb::shape_for_display(U"\u0633\u0644\u0627\u0645", only_plain) == U"\u0645\u0627\u0644\u0633");
    auto no_ligature = [](char32_t cp) { return cp != 0xFEFB && cp != 0xFEFC; };
    // without the lam-alef glyph the letters are shaped one by one: lam initial, alef final
    ASSERT_TRUE(stb::shape_for_display(U"\u0644\u0627", no_ligature) == U"\uFE8E\uFEDF");
}

UTEST(libstb_shaping_tests, test_lam_alef_forms) {
    ASSERT_TRUE(shaped(U"\u0644\u0627") == U"\uFEFB");                       // isolated ligature
    ASSERT_TRUE(shaped(U"\u0628\u0644\u0627") == U"\uFEFC\uFE91");           // after a joining letter: final ligature
    ASSERT_TRUE(shaped(U"\u0644\u0623") == U"\uFEF7");                       // lam + alef with hamza above
}

// ---- right-to-left text drawn with a real font (Vazirmatn subset, SIL OFL 1.1: tests/data/make_persian_font.py) ----

// test_persian_canvas_matches_the_cpp_golden_hash in tests/python/test_font.py builds the same scene and must reach
// the same value. Whether the shaped result is also right was checked by eye and against Pillow with raqm (the
// ink of every line overlaps it as much as plain Latin text does), not by this hash: the hash only pins the pixels.
UTEST(libstb_shaping_tests, test_persian_canvas_matches_the_cpp_golden_hash) {
    const stb::font f = stb::font::open(std::string(LIBSTB_TEST_DATA_DIR) + "/libstb-fa-test.ttf");
    stb::canvas c(filled(320, 200, 3, 255));
    c.set_font(f, 32).set_color("black");
    c.add_text("\u0633\u0644\u0627\u0645 \u062F\u0646\u06CC\u0627", 10, 5);
    c.add_text("\u0633\u0644\u0627\u0645 hello \u06F1\u06F2\u06F3", 10, 45);
    c.add_text("\u0645\u06CC\u200C\u062E\u0648\u0627\u0647\u0645 (\u0644\u0627)", 310, 85).align(stb::text_align::right);
    c.add_text("\u067E\u0698\u0648\u0647\u0634 \u06AF\u0686\n\u062E\u0637 \u062F\u0648\u0645", 160, 120)
        .align(stb::text_align::center)
        .color("#224488");
    const stb::image out = c.finish();
    std::uint64_t h = 0xCBF29CE484222325ull;
    for (int row = 0; row < out.height(); ++row) {
        const std::uint8_t* p = out.data() + std::size_t(row) * out.stride();
        for (int i = 0; i < out.width() * out.channels(); ++i) h = (h ^ p[i]) * 0x100000001B3ull;
    }
    ASSERT_TRUE(h == 0x6defa776040b3afcull);
}

// ---- marks (harakat) are placed over or under their letter without a GPOS table ----

namespace {
struct ink_rows {
    int top, bottom;  // relative to the top of the line box, y grows downward
};
ink_rows ink_of(const stb::font& f, const char* utf8) {
    const stb::text_bitmap r = f.render(utf8, 40.0f);
    int top = 1 << 20, bottom = -(1 << 20);
    for (int y = 0; y < r.bitmap.height(); ++y) {
        const std::uint8_t* row = r.bitmap.data() + std::size_t(y) * r.bitmap.stride();
        for (int x = 0; x < r.bitmap.width(); ++x)
            if (row[x]) {
                top = STB_MIN(top, y - r.origin_y);  // STB_MIN/MAX: windows.h defines min and max
                bottom = STB_MAX(bottom, y - r.origin_y);
                break;
            }
    }
    return {top, bottom};
}
}  // namespace

UTEST(libstb_shaping_tests, test_marks_take_no_room_and_sit_over_or_under_the_letter) {
    const stb::font f = stb::font::open(std::string(LIBSTB_TEST_DATA_DIR) + "/libstb-fa-test.ttf");
    const char* ba = "\u0628";
    const char* ba_fatha = "\u0628\u064E";
    const char* ba_kasra = "\u0628\u0650";
    const char* ba_shadda_fatha = "\u0628\u0651\u064E";
    // a mark adds no width
    ASSERT_TRUE(f.measure(ba_fatha, 40.0f).width == f.measure(ba, 40.0f).width);
    ASSERT_TRUE(f.measure(ba_shadda_fatha, 40.0f).width == f.measure(ba, 40.0f).width);
    const ink_rows plain = ink_of(f, ba);
    // fatha is above the letter, kasra below it, and the letter itself does not move
    const ink_rows above = ink_of(f, ba_fatha);
    ASSERT_TRUE(above.top < plain.top);
    ASSERT_TRUE(above.bottom == plain.bottom);
    const ink_rows below = ink_of(f, ba_kasra);
    ASSERT_TRUE(below.bottom > plain.bottom);
    ASSERT_TRUE(below.top == plain.top);
    // shadda and fatha stack: higher than the fatha alone, in either typing order
    const ink_rows stacked = ink_of(f, ba_shadda_fatha);
    ASSERT_TRUE(stacked.top < above.top);
    ASSERT_TRUE(ink_of(f, "\u0628\u064E\u0651").top == stacked.top);
}

// ---- font-driven shaping (GSUB), checked against HarfBuzz ----

// The glyph ids below are what HarfBuzz (uharfbuzz 0.x, script Arab, direction rtl, kern/mark/mkmk/curs
// off) returns for the same strings with tests/data/libstb-fa-gsub-test.ttf; tests/python/test_font.py
// compares against HarfBuzz itself on thousands of random strings when it is installed. This font has no
// presentation forms in its cmap, so every letter shape here comes from the font's GSUB table.
UTEST(libstb_shaping_tests, test_gsub_font_shapes_like_harfbuzz) {
    const stb::font f = stb::font::open(std::string(LIBSTB_TEST_DATA_DIR) + "/libstb-fa-gsub-test.ttf");
    using G = std::vector<std::uint32_t>;
    ASSERT_TRUE(f.shape_glyphs("\u0633\u0644\u0627\u0645") == (G{138, 362, 295}));  // init, lam-alef (rlig), isolated
    ASSERT_TRUE(f.shape_glyphs("\u0627\u0644\u0644\u0647") == (G{240}));            // the one Allah glyph (liga)
    ASSERT_TRUE(f.shape_glyphs("\u0644\u0627") == (G{361}));
    ASSERT_TRUE(f.shape_glyphs("\u0628\u0633\u0645 \u0627\u0644\u0644\u0647") == (G{240, 98, 330, 296, 264}));
    ASSERT_TRUE(f.shape_glyphs("\u067E\u0698\u0648\u0647\u0634 \u06AF\u0686") == (G{215, 223, 98, 297, 339, 141, 218, 206}));
    ASSERT_TRUE(f.shape_glyphs("\u0628") == (G{114}));
    ASSERT_TRUE(f.shape_glyphs("\u0626") == (G{112}));
    // text without right-to-left letters is one glyph per character, a new line is a 0
    ASSERT_TRUE(f.shape_glyphs("a\nb").size() == 3);
    ASSERT_TRUE(f.shape_glyphs("a\nb")[1] == 0);
}

UTEST(libstb_shaping_tests, test_gsub_font_and_presentation_form_font_make_the_same_choices) {
    // The same text gives the same number of glyphs with the GSUB font and with the presentation-form
    // font: both join the letters and form the lam-alef ligature (their outlines and advances differ a
    // little, so the widths are not compared).
    const stb::font g = stb::font::open(std::string(LIBSTB_TEST_DATA_DIR) + "/libstb-fa-gsub-test.ttf");
    const stb::font p = stb::font::open(std::string(LIBSTB_TEST_DATA_DIR) + "/libstb-fa-test.ttf");
    for (const char* text : {"\u0633\u0644\u0627\u0645 \u062F\u0646\u06CC\u0627", "\u067E\u0698\u0648\u0647\u0634 \u06AF\u0686",
                             "\u0645\u06CC\u200C\u062E\u0648\u0627\u0647\u0645", "\u0644\u0627 \u0644\u0644\u0647"}) {
        ASSERT_TRUE(g.shape_glyphs(text).size() == p.shape_glyphs(text).size());
    }
}

// font::codepoints() walks the cmap; has_glyph() asks one code point at a time. They must agree on every font the tests
// ship (cmap formats 4 and 12, a CFF font, a Persian font).
UTEST(libstb_font_tests, test_codepoints_are_exactly_the_code_points_with_a_glyph) {
    for (const char* name : {"libstb-test.ttf", "libstb-latin-test.ttf", "libstb-cff-test.otf", "libstb-fa-test.ttf",
                             "libstb-curves-test.ttf"}) {
        const stb::font f = stb::font::open(std::string(LIBSTB_TEST_DATA_DIR) + "/" + name);
        const std::vector<char32_t> got = f.codepoints();
        std::vector<char32_t> expected;
        for (std::uint32_t cp = 0; cp <= 0x10FFFFu; ++cp)
            if (!(cp >= 0xD800u && cp <= 0xDFFFu) && f.has_glyph(static_cast<char32_t>(cp)))
                expected.push_back(static_cast<char32_t>(cp));
        ASSERT_FALSE(expected.empty());
        ASSERT_TRUE(got == expected);
    }
}

// --- wrap: lines break at spaces only, and a word is never cut.
UTEST(libstb_font_tests, test_wrap_breaks_at_spaces_and_keeps_long_words) {
    const stb::font f = load();
    const float two = f.measure("AB AB", 100).width;
    ASSERT_TRUE(f.wrap("AB AB AB", 100, two) == "AB AB\nAB");
    ASSERT_TRUE(f.wrap("AB   AB", 100, two - 1) == "AB\nAB");  // the spaces at a break are dropped
    ASSERT_TRUE(f.wrap("ABABAB A", 100, 1) == "ABABAB\nA");    // too wide: whole, on its own line
    ASSERT_TRUE(f.wrap("A\n\nA", 100, 1000) == "A\n\nA");
    ASSERT_TRUE(f.wrap("AB AB", 100, 0) == "AB AB");
    ASSERT_EQ(2, f.measure("AB AB AB", 100, two).lines);
    ASSERT_THROWS(f.wrap("A", 100, -1), std::invalid_argument);
}

UTEST(libstb_font_tests, test_a_wrapped_line_keeps_the_direction_of_its_paragraph) {
    const stb::font f = load();
    ASSERT_TRUE(f.wrap("\xD8\xB3 AB", 100, 1) == "\xD8\xB3\n\xE2\x80\x8F" "AB");  // RLM
    ASSERT_TRUE(f.wrap("AB \xD8\xB3", 100, 1) == "AB\n\xE2\x80\x8E\xD8\xB3");     // LRM
    // the mark is only an instruction: it has no glyph and no width
    ASSERT_EQ(f.measure("AB", 100).width, f.measure("\xE2\x80\x8F" "AB", 100).width);
}

UTEST(libstb_font_tests, test_canvas_wraps_and_spaces_lines) {
    const stb::font f = load();
    const stb::image white(300, 400, stb::pixel_format::rgb, std::vector<std::uint8_t>(300 * 400 * 3, 255));
    const float one = f.measure("A", 100).width;
    const float pitch = f.measure("A\nA", 100).height / 2;
    stb::canvas got(white), want(white);
    got.add_text("A A", 5, 5).font(f, 100).max_width(one).line_spacing(1.5f);
    want.add_text("A", 5, 5).font(f, 100);
    want.add_text("A", 5, 5 + int(std::lround(pitch * 1.5f))).font(f, 100);
    const stb::image a = got.finish(), b = want.finish();
    ASSERT_TRUE(std::equal(a.data(), a.data() + a.size(), b.data()));
}

UTEST(libstb_font_tests, test_drawing_wraps_at_the_edge_of_the_picture_unless_told_not_to) {
    const stb::font f = load();
    const float one = f.measure("A", 100).width;
    const int w = int(one * 1.5f) + 1;
    const stb::image white(w, 400, stb::pixel_format::rgb, std::vector<std::uint8_t>(std::size_t(w) * 400 * 3, 255));
    const auto same = [](const stb::image& a, const stb::image& b) {
        return std::equal(a.data(), a.data() + a.size(), b.data());
    };
    const stb::image wrapped = f.draw_text(white, "A A", 100, 0, 0);
    ASSERT_TRUE(same(wrapped, f.draw_text(white, "A\nA", 100, 0, 0)));
    stb::canvas c(white), off(white);
    c.add_text("A A", 0, 0).font(f, 100);
    off.add_text("A A", 0, 0).font(f, 100).wrap(false);
    ASSERT_TRUE(same(c.finish(), wrapped));
    ASSERT_TRUE(same(off.finish(), f.draw_text(white, "A A", 100, 0, 0, stb::color(), stb::text_align::left, false)));
}

// --- fallback fonts. latin-test has A V e f i (A is 70 wide), test has A B (A 60, B 50, no Arabic), fa-test has
// ASCII and Arabic with proportional widths.
namespace {
stb::font data_font(const char* name) { return stb::font::open(std::string(LIBSTB_TEST_DATA_DIR) + "/" + name); }
}  // namespace

UTEST(libstb_font_tests, test_fallback_draws_each_character_with_the_first_font_that_has_it) {
    const stb::font latin = data_font("libstb-latin-test.ttf"), fa = data_font("libstb-fa-test.ttf");
    const stb::font f = latin.with_fallback(fa);
    ASSERT_EQ(latin.measure("A", 100).width + fa.measure("B", 100).width, f.measure("AB", 100).width);
    ASSERT_EQ(fa.measure("Z", 100).width, f.measure("Z", 100).width);
    ASSERT_EQ(latin.measure("A A", 100).width, f.measure("A A", 100).width);  // the space stays with the A
    ASSERT_EQ(latin.metrics(100).ascent, f.metrics(100).ascent);
    // nothing has U+4E00: the first font's .notdef
    ASSERT_EQ(latin.measure("\xE4\xB8\x80", 100).width, f.measure("\xE4\xB8\x80", 100).width);
}

UTEST(libstb_font_tests, test_text_the_first_font_covers_is_laid_out_as_before) {
    const stb::font latin = data_font("libstb-latin-test.ttf");
    const stb::font f = latin.with_fallback(data_font("libstb-fa-test.ttf"));
    const stb::text_bitmap a = latin.render("AVe fi\nAA", 40), b = f.render("AVe fi\nAA", 40);
    ASSERT_EQ(a.origin_x, b.origin_x);
    ASSERT_TRUE(std::equal(a.bitmap.data(), a.bitmap.data() + a.bitmap.size(), b.bitmap.data()));
}

UTEST(libstb_font_tests, test_fallback_chain_is_flat_kept_by_variation_and_bounded) {
    const stb::font a = data_font("libstb-latin-test.ttf"), b = data_font("libstb-test.ttf"), c = data_font("libstb-fa-test.ttf");
    const stb::font chain = a.with_fallback(b.with_fallback(c));
    ASSERT_EQ(b.measure("B", 100).width, chain.measure("B", 100).width);  // b comes before c in the chain
    ASSERT_TRUE(b.measure("B", 100).width != c.measure("B", 100).width);
    ASSERT_EQ(c.measure("Z", 100).width, chain.measure("Z", 100).width);
    ASSERT_EQ(chain.measure("Z", 100).width, chain.with_weight(700).measure("Z", 100).width);
    stb::font many = a;
    for (std::size_t i = 0; i < stb::font::max_fallbacks; ++i) many = many.with_fallback(b);
    ASSERT_THROWS(many.with_fallback(b), std::invalid_argument);
    ASSERT_EQ(50.0f, b.measure("Z", 100).width);  // with_fallback left the fonts it was given alone
}

UTEST(libstb_font_tests, test_fallback_keeps_the_order_of_mixed_direction_text) {
    const stb::font latin = data_font("libstb-latin-test.ttf"), fa = data_font("libstb-fa-test.ttf");
    const stb::font f = latin.with_fallback(fa);
    const std::string seen = "\xD8\xB3";  // U+0633
    // A left-to-right paragraph: A, then the Arabic letter, then B.
    const stb::text_bitmap ltr = f.render("A " + seen + " B", 60);
    const stb::text_bitmap one_a = latin.render("A", 60);
    // A is the first thing on the line
    for (int y = 0; y < one_a.bitmap.height(); ++y)
        for (int x = 0; x < one_a.bitmap.width(); ++x)
            ASSERT_EQ(int(one_a.bitmap.data()[y * one_a.bitmap.stride() + x]),
                      int(ltr.bitmap.data()[(y - one_a.origin_y + ltr.origin_y) * ltr.bitmap.stride() + x - one_a.origin_x + ltr.origin_x]));
    // a right-to-left paragraph shows the same pieces the other way round: the widths are the same
    const stb::text_bitmap rtl = f.render(seen + " A " + seen, 60);
    ASSERT_EQ(f.measure(seen + " A " + seen, 60).lines, 1);
    ASSERT_TRUE(rtl.bitmap.width() > 0);
    ASSERT_EQ(f.measure("A " + seen + " B", 60).width,
              latin.measure("A ", 60).width + fa.measure(seen + " B", 60).width);
}

UTEST(libstb_font_tests, test_wrap_and_lines_use_the_fallback_fonts) {
    const stb::font f = data_font("libstb-latin-test.ttf").with_fallback(data_font("libstb-fa-test.ttf"));
    const float ab = f.measure("AB", 100).width;
    ASSERT_TRUE(f.wrap("AB AB", 100, ab) == "AB\nAB");
    ASSERT_EQ(2, f.measure("AB AB", 100, ab).lines);
}
