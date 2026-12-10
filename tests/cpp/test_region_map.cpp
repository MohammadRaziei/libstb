#include <cmath>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <utility>
#include <vector>

#include "stb.h"
#include "conftest.hpp"

namespace {

bool labels_equal(const stb::region_map& a, const stb::region_map& b) {
    if (a.width() != b.width() || a.height() != b.height() || a.count() != b.count()) return false;
    return std::memcmp(a.labels().data(), b.labels().data(), a.labels().size() * sizeof(std::int32_t)) == 0;
}

}  // namespace

UTEST(libstb_region_map_tests, test_the_map_checks_its_labels_and_copies_explicitly) {
    stb::mat32i labels(2, 2, 1, std::vector<std::int32_t>{0, 1, 1, 2});
    const stb::region_map ok(labels.copy(), 3);
    EXPECT_EQ(3, ok.count());
    EXPECT_EQ(2, ok.label(1, 1));
    ASSERT_THROWS(stb::region_map(labels.copy(), 2), std::invalid_argument);  // label 2 is not below 2
    ASSERT_THROWS(stb::region_map(labels.copy(), 0), std::invalid_argument);
    ASSERT_THROWS(stb::region_map(stb::mat32i(2, 2, 3), 3), std::invalid_argument);  // three channels
    const stb::region_map c = ok.copy();
    EXPECT_TRUE(c.labels().data() != ok.labels().data());
    EXPECT_TRUE(labels_equal(c, ok));
}

UTEST(libstb_region_map_tests, test_borders_and_mean_color) {
    // two regions: the left column and the right column of a 2x2 image
    const stb::region_map sp(stb::mat32i(2, 2, 1, std::vector<std::int32_t>{0, 1, 0, 1}), 2);
    const stb::image8u b = sp.borders().color(stb::color(10, 20, 30, 255)).layer();
    ASSERT_EQ(2, b.width());
    EXPECT_TRUE(b.format() == stb::pixel_format::rgba);
    EXPECT_EQ(10, int(b(0, 0, 0)));  // the left column ends a region
    EXPECT_EQ(255, int(b(0, 1, 3)));
    EXPECT_EQ(0, int(b(1, 0, 3)));   // the right column ends the image, not a region: transparent

    const stb::image8u gray(2, 2, stb::pixel_format::gray, std::vector<std::uint8_t>{10, 100, 30, 200});
    const stb::image8u ov = sp.borders().draw(gray);
    EXPECT_TRUE(ov.format() == stb::pixel_format::rgb);  // gray becomes RGB so that the colour shows
    EXPECT_EQ(255, int(ov(0, 0, 0)));
    EXPECT_EQ(0, int(ov(0, 0, 1)));
    EXPECT_EQ(100, int(ov(1, 0, 0)));  // untouched pixels are the gray value

    const stb::image8u mean = sp.mean_color(gray);
    EXPECT_EQ(20, int(mean(0, 0)));  // (10 + 30) / 2
    EXPECT_EQ(20, int(mean(0, 1)));
    EXPECT_EQ(150, int(mean(1, 0)));  // (100 + 200) / 2
    ASSERT_THROWS(sp.mean_color(stb::image8u(3, 2, stb::pixel_format::gray)), std::invalid_argument);
    ASSERT_THROWS(sp.borders().draw(stb::image8u(2, 3, stb::pixel_format::gray)), std::invalid_argument);
}

namespace {
// How many pixels of a borders().layer() are drawn.
int drawn(const stb::image8u& layer) {
    int n = 0;
    for (int y = 0; y < layer.height(); ++y)
        for (int x = 0; x < layer.width(); ++x) n += layer(x, y, 3) != 0;
    return n;
}
}  // namespace

UTEST(libstb_region_map_tests, test_the_width_is_the_width_of_the_line_centred_on_the_border) {
    // 6 x 3: the left three columns are region 0, the right three region 1; the border is between column 2 and column 3
    std::vector<std::int32_t> v;
    for (int y = 0; y < 3; ++y)
        for (int x = 0; x < 6; ++x) v.push_back(x < 3 ? 0 : 1);
    const stb::region_map sp(stb::mat32i(6, 3, 1, v), 2);
    const stb::color c(9, 8, 7, 255);
    const int want_columns[][2] = {{2, 2}, {2, 3}, {1, 3}, {1, 4}};  // width 1 .. 4: the first and the last column drawn
    for (int t = 1; t <= 4; ++t) {
        const stb::image8u b = sp.borders().color(c).width(t).layer();
        for (int y = 0; y < 3; ++y)
            for (int x = 0; x < 6; ++x) {
                const bool on = x >= want_columns[t - 1][0] && x <= want_columns[t - 1][1];
                EXPECT_EQ(on ? 255 : 0, int(b(x, y, 3)));
            }
        EXPECT_EQ(3 * t, drawn(b));
    }
    EXPECT_EQ(18, drawn(sp.borders().color(c).width(1000).layer()));  // wider than the picture: everything is drawn
    EXPECT_EQ(drawn(sp.borders().color(c).layer()), drawn(sp.borders().color(c).width(1).layer()));
    ASSERT_THROWS(sp.borders().width(0), std::invalid_argument);
    ASSERT_THROWS(sp.borders().color(c).width(-1), std::invalid_argument);
    ASSERT_THROWS(sp.borders().draw(stb::image8u(5, 3, stb::pixel_format::rgb)), std::invalid_argument);  // not the size of the map
    ASSERT_THROWS(sp.borders().draw(stb::mat8u(6, 3, 5)), std::invalid_argument);                        // five channels
}

UTEST(libstb_region_map_tests, test_a_thick_border_is_the_thin_one_grown_by_a_disk_of_that_diameter) {
    // blocks of 4 x 3 pixels with a few single pixels in them, so that the border has corners, ends and points
    const int w = 11, h = 9;
    stb::mat32i labels(w, h, 1);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) labels(x, y) = x / 4 + 3 * (y / 3);
    labels(5, 4) = 9;
    labels(9, 7) = 9;
    const stb::region_map sp(labels.copy(), 10);
    std::vector<std::pair<int, int>> thin;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if ((x + 1 < w && labels(x + 1, y) != labels(x, y)) || (y + 1 < h && labels(x, y + 1) != labels(x, y))) thin.emplace_back(x, y);
    for (int t = 1; t <= 9; ++t) {
        const int a = -((t - 1) / 2), b = a + t - 1;
        const stb::image8u layer = sp.borders().color(stb::color(1, 2, 3)).width(t).layer();
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                bool want = false;
                for (const auto& q : thin) {
                    const int dx = x - q.first, dy = y - q.second;
                    if (dx < a || dx > b || dy < a || dy > b) continue;
                    const int u = 2 * dx - (a + b), v = 2 * dy - (a + b);
                    if (u * u + v * v <= t * t) want = true;
                }
                EXPECT_EQ(want ? 1 : 0, layer(x, y, 3) != 0 ? 1 : 0);
            }
    }
}

UTEST(libstb_region_map_tests, test_draw_blends_with_the_alpha_of_the_colour_and_keeps_the_alpha_of_the_image) {
    const stb::region_map sp(stb::mat32i(2, 1, 1, std::vector<std::int32_t>{0, 1}), 2);  // the border is pixel 0
    const stb::image8u src(2, 1, stb::pixel_format::rgba, std::vector<std::uint8_t>{100, 100, 100, 77, 100, 100, 100, 200});
    const stb::image8u opaque = sp.borders().color(stb::color(200, 0, 50, 255)).draw(src);
    EXPECT_EQ(200, int(opaque(0, 0, 0)));
    EXPECT_EQ(0, int(opaque(0, 0, 1)));
    EXPECT_EQ(50, int(opaque(0, 0, 2)));
    EXPECT_EQ(77, int(opaque(0, 0, 3)));  // the alpha of the image stays
    const stb::image8u half = sp.borders().color(stb::color(200, 0, 50, 128)).draw(src);
    EXPECT_EQ(150, int(half(0, 0, 0)));  // (100 * 127 + 200 * 128 + 127) / 255
    EXPECT_EQ(50, int(half(0, 0, 1)));   // (100 * 127 +   0 * 128 + 127) / 255
    EXPECT_EQ(75, int(half(0, 0, 2)));   // (100 * 127 +  50 * 128 + 127) / 255
    EXPECT_EQ(100, int(half(1, 0, 0)));  // not on the border: untouched
    EXPECT_EQ(100, int(sp.borders().color(stb::color(200, 0, 50, 0)).draw(src)(0, 0, 0)));  // alpha 0 draws nothing
}

UTEST(libstb_region_map_tests, test_a_borders_builder_can_be_kept_changed_and_used_twice) {
    const stb::region_map sp(stb::mat32i(4, 1, 1, std::vector<std::int32_t>{0, 0, 1, 1}), 2);
    stb::region_borders b = sp.borders();  // red, one pixel wide
    const stb::image8u thin = b.layer();
    EXPECT_EQ(1, drawn(thin));
    EXPECT_EQ(255, int(thin(1, 0, 0)));
    EXPECT_EQ(0, int(thin(1, 0, 1)));
    b.color(stb::color(0, 0, 255)).width(2);  // the same builder, changed
    const stb::image8u wide = b.layer();
    EXPECT_EQ(2, drawn(wide));
    EXPECT_EQ(255, int(wide(2, 0, 2)));
    const stb::image8u gray(4, 1, stb::pixel_format::gray, std::vector<std::uint8_t>{9, 9, 9, 9});
    const stb::image8u one = b.draw(gray);
    const stb::image8u two = b.draw(gray);  // drawing does not change the builder
    EXPECT_EQ(0, std::memcmp(one.data(), two.data(), one.size()));
    EXPECT_EQ(255, int(one(1, 0, 2)));
    EXPECT_EQ(9, int(one(0, 0, 2)));
    const stb::region_map none;  // a temporary map would not compile: the builder points to it
    EXPECT_TRUE(none.borders().layer().empty());
    EXPECT_TRUE(none.borders().draw(stb::image8u()).empty());
}

UTEST(libstb_region_map_tests, test_stats_gives_size_box_and_centroid_of_every_region) {
    // 0 0 1
    // 0 2 1       (and a region 3 that has no pixel)
    const stb::region_map sp(stb::mat32i(3, 2, 1, std::vector<std::int32_t>{0, 0, 1, 0, 2, 1}), 4);
    const std::vector<stb::component_stat> st = sp.stats();
    ASSERT_EQ(std::size_t(4), st.size());
    EXPECT_EQ(3, st[0].area);
    EXPECT_EQ(0, st[0].x);
    EXPECT_EQ(0, st[0].y);
    EXPECT_EQ(2, st[0].width);
    EXPECT_EQ(2, st[0].height);
    EXPECT_NEAR(st[0].cx, 1.0f / 3.0f, 1e-6f);
    EXPECT_NEAR(st[0].cy, 1.0f / 3.0f, 1e-6f);
    EXPECT_EQ(2, st[1].area);
    EXPECT_EQ(2, st[1].x);
    EXPECT_EQ(1, st[1].width);
    EXPECT_EQ(2, st[1].height);
    EXPECT_NEAR(st[1].cx, 2.0f, 1e-6f);
    EXPECT_NEAR(st[1].cy, 0.5f, 1e-6f);
    EXPECT_EQ(1, st[2].area);
    EXPECT_EQ(1, st[2].x);
    EXPECT_EQ(1, st[2].y);
    EXPECT_EQ(1, st[2].width);
    EXPECT_EQ(1, st[2].height);
    EXPECT_EQ(0, st[3].area);  // no pixel: all zeros
    EXPECT_EQ(0, st[3].width);
    EXPECT_NEAR(st[3].cx, 0.0f, 1e-9f);
    EXPECT_EQ(std::size_t(0), stb::region_map().stats().size());
}

UTEST(libstb_region_map_tests, test_mask_marks_one_region_and_checks_the_number) {
    const stb::region_map sp(stb::mat32i(3, 2, 1, std::vector<std::int32_t>{0, 0, 1, 0, 2, 1}), 3);
    const stb::image8u m = sp.mask(1);
    ASSERT_EQ(3, m.width());
    EXPECT_TRUE(m.format() == stb::pixel_format::gray);
    const int want[2][3] = {{0, 0, 255}, {0, 0, 255}};
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 3; ++x) EXPECT_EQ(want[y][x], int(m(x, y)));
    ASSERT_THROWS(sp.mask(-1), std::out_of_range);
    ASSERT_THROWS(sp.mask(3), std::out_of_range);
    ASSERT_THROWS(stb::region_map().mask(0), std::out_of_range);
}

UTEST(libstb_region_map_tests, test_mean_colors_are_the_unrounded_means_per_region_and_channel) {
    const stb::region_map sp(stb::mat32i(3, 2, 1, std::vector<std::int32_t>{0, 0, 1, 0, 2, 1}), 4);
    const stb::image8u gray(3, 2, stb::pixel_format::gray, std::vector<std::uint8_t>{10, 20, 30, 40, 50, 60});
    const stb::mat32f m = sp.mean_colors(gray);
    ASSERT_EQ(4, m.width());
    ASSERT_EQ(1, m.height());
    ASSERT_EQ(1, m.channels());
    EXPECT_NEAR(m(0, 0), 70.0f / 3.0f, 1e-4f);  // (10 + 20 + 40) / 3
    EXPECT_NEAR(m(1, 0), 45.0f, 1e-5f);         // (30 + 60) / 2
    EXPECT_NEAR(m(2, 0), 50.0f, 1e-5f);
    EXPECT_NEAR(m(3, 0), 0.0f, 1e-9f);          // a region with no pixel
    EXPECT_EQ(int(std::lround(m(0, 0))), int(sp.mean_color(gray)(0, 0)));  // the rounded one is mean_color()
    const stb::image8u ga(3, 2, stb::pixel_format::gray_alpha, std::vector<std::uint8_t>{10, 0, 20, 0, 30, 0, 40, 0, 50, 255, 60, 0});
    const stb::mat32f two = sp.mean_colors(ga);
    ASSERT_EQ(2, two.channels());
    EXPECT_NEAR(two(2, 0, 1), 255.0f, 1e-5f);
    ASSERT_THROWS(sp.mean_colors(stb::image8u(2, 2, stb::pixel_format::gray)), std::invalid_argument);
    ASSERT_THROWS(sp.mean_colors(stb::mat8u(3, 2, 5)), std::invalid_argument);
}

UTEST(libstb_region_map_tests, test_colorize_gives_every_region_its_own_colour_and_takes_a_palette) {
    std::vector<std::int32_t> v;
    for (int i = 0; i < 20; ++i) v.push_back(i);
    const stb::region_map sp(stb::mat32i(20, 1, 1, v), 20);
    const stb::image8u pic = sp.colorize();
    ASSERT_EQ(20, pic.width());
    EXPECT_TRUE(pic.format() == stb::pixel_format::rgb);
    EXPECT_EQ(242, int(pic(0, 0, 0)));  // label 0: hue 0, saturation 0.65, value 0.95
    EXPECT_EQ(85, int(pic(0, 0, 1)));
    EXPECT_EQ(85, int(pic(0, 0, 2)));
    EXPECT_EQ(85, int(pic(1, 0, 0)));   // label 1: hue 0.618 of the circle
    EXPECT_EQ(131, int(pic(1, 0, 1)));
    EXPECT_EQ(242, int(pic(1, 0, 2)));
    for (int a = 0; a < 20; ++a)
        for (int b = a + 1; b < 20; ++b)
            EXPECT_TRUE(pic(a, 0, 0) != pic(b, 0, 0) || pic(a, 0, 1) != pic(b, 0, 1) || pic(a, 0, 2) != pic(b, 0, 2));
    const stb::image8u again = sp.colorize();
    EXPECT_EQ(0, std::memcmp(pic.data(), again.data(), pic.size()));  // always the same picture

    const stb::region_map three(stb::mat32i(3, 1, 1, std::vector<std::int32_t>{0, 1, 2}), 3);
    const stb::image8u mine = three.colorize({stb::color(1, 2, 3, 0), stb::color(4, 5, 6)});
    EXPECT_EQ(1, int(mine(0, 0, 0)));  // the alpha is ignored
    EXPECT_EQ(5, int(mine(1, 0, 1)));
    EXPECT_EQ(3, int(mine(2, 0, 2)));  // region 2 goes round to palette[0]
    ASSERT_THROWS(three.colorize(std::vector<stb::color>{}), std::invalid_argument);
    EXPECT_TRUE(stb::region_map().colorize().empty());
}

UTEST(libstb_region_map_tests, test_a_region_map_from_components_has_the_background_as_region_zero) {
    // two pieces of 1s ({0,0} and {2,1}) on a background of 0s
    stb::mat8u mask(3, 2, 1, std::vector<std::uint8_t>{255, 0, 0, 0, 0, 255});
    const stb::components c = stb::connected_components(mask);
    ASSERT_EQ(2, c.count);
    const stb::region_map r(c);  // copies the labels
    EXPECT_EQ(3, r.count());
    EXPECT_EQ(0, r.label(1, 0));
    EXPECT_EQ(1, r.label(0, 0));
    EXPECT_EQ(2, r.label(2, 1));
    EXPECT_TRUE(r.labels().data() != c.labels.data());
    const std::vector<stb::component_stat> st = r.stats();
    EXPECT_EQ(4, st[0].area);  // the background
    EXPECT_EQ(c.stats[1].area, st[2].area);  // region i is the piece c.stats[i - 1] describes
    stb::components moved = stb::connected_components(mask);
    const std::int32_t* data = moved.labels.data();
    const stb::region_map m(std::move(moved));  // takes them
    EXPECT_TRUE(m.labels().data() == data);
    EXPECT_TRUE(labels_equal(r, m));
    const stb::region_map none{stb::components{}};  // an empty result is the one background region
    EXPECT_EQ(1, none.count());
    EXPECT_TRUE(none.empty());
}

// ---- Canvas.add_regions: an 8x2 picture in two halves. Left is red 100, 200, 100, 200 (mean 150) and right is blue 40, 80, 40, 80
// (mean 60). Region 0 is the left half, region 1 the right half, so the border (the pixel whose right neighbour is in another
// region) is the column x = 3.

namespace {

stb::image halves_picture() {
    std::vector<std::uint8_t> px;
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 8; ++x) {
            const std::uint8_t v = x % 2 == 0 ? 0 : 1;
            if (x < 4) {
                px.insert(px.end(), {std::uint8_t(v ? 200 : 100), 0, 0});
            } else {
                px.insert(px.end(), {0, 0, std::uint8_t(v ? 80 : 40)});
            }
        }
    return stb::image(8, 2, stb::pixel_format::rgb, std::move(px));
}

stb::region_map halves_map() {
    std::vector<std::int32_t> labels;
    for (int y = 0; y < 2; ++y)
        for (int x = 0; x < 8; ++x) labels.push_back(x < 4 ? 0 : 1);
    return stb::region_map(stb::mat32i(8, 2, 1, std::move(labels)), 2);
}

}  // namespace

UTEST(libstb_region_map_tests, test_a_canvas_draws_the_borders_in_the_canvas_colour_by_default) {
    const stb::image pic = halves_picture();
    stb::canvas c(pic);
    c.set_color("white");
    c.add_regions(halves_map());
    const stb::image out = c.finish();
    for (int y = 0; y < 2; ++y) {
        for (int ch = 0; ch < 3; ++ch) EXPECT_EQ(255, int(out(3, y, ch)));  // the border
        EXPECT_EQ(int(pic(2, y, 0)), int(out(2, y, 0)));                       // the rest is the picture
        EXPECT_EQ(int(pic(4, y, 2)), int(out(4, y, 2)));
    }
}

UTEST(libstb_region_map_tests, test_a_canvas_region_item_takes_its_own_border_colour_and_width) {
    stb::canvas c(halves_picture());
    c.add_regions(halves_map()).borders("red", 2);
    const stb::image out = c.finish();
    int red_columns = 0;
    for (int x = 0; x < 8; ++x)
        if (out(x, 0, 0) == 255 && out(x, 0, 1) == 0 && out(x, 0, 2) == 0) ++red_columns;
    EXPECT_EQ(2, red_columns);
    EXPECT_EQ(255, int(out(3, 0, 0)));  // centred on the edge: columns 3 and 4 (the extra pixel of a width goes left or up)
    EXPECT_EQ(0, int(out(4, 0, 2)));
}

UTEST(libstb_region_map_tests, test_a_canvas_fills_every_region_with_its_mean_colour_or_a_palette) {
    stb::canvas c(halves_picture());
    c.add_regions(halves_map()).no_borders().fill_mean();
    const stb::image mean = c.finish();
    for (int y = 0; y < 2; ++y) {
        EXPECT_EQ(150, int(mean(0, y, 0)));
        EXPECT_EQ(150, int(mean(3, y, 0)));
        EXPECT_EQ(60, int(mean(4, y, 2)));
        EXPECT_EQ(60, int(mean(7, y, 2)));
    }
    stb::canvas p(halves_picture());
    p.add_regions(halves_map()).no_borders().fill_colorize(std::vector<stb::color>{"#010203", "#040506"});
    const stb::image pal = p.finish();
    EXPECT_EQ(1, int(pal(0, 0, 0)));
    EXPECT_EQ(3, int(pal(3, 1, 2)));
    EXPECT_EQ(4, int(pal(4, 0, 0)));
    stb::canvas d(halves_picture());
    d.add_regions(halves_map()).no_borders().fill_colorize();
    EXPECT_TRUE(testutil::same(d.finish(), halves_map().colorize()));
}

UTEST(libstb_region_map_tests, test_a_region_item_takes_the_mean_of_the_picture_below_it_and_keeps_the_order) {
    stb::canvas c(halves_picture());
    c.add_rect(0, 0, 8, 2).fill("white");                            // the picture below the item is white
    c.add_regions(halves_map()).no_borders().fill_mean();             // so its mean colour is white
    c.add_rect(0, 0, 2, 2).fill("red");                               // a later item is on top
    const stb::image out = c.finish();
    EXPECT_EQ(255, int(out(5, 1, 1)));
    EXPECT_EQ(255, int(out(0, 0, 0)));
    EXPECT_EQ(0, int(out(0, 0, 1)));  // red
}

UTEST(libstb_region_map_tests, test_a_region_item_opacity_scales_its_layers_and_nothing_makes_no_change) {
    const stb::image pic = halves_picture();
    stb::canvas a(pic);
    a.add_regions(halves_map()).fill_mean().opacity(0.0f);
    EXPECT_TRUE(testutil::same(a.finish(), pic));
    stb::canvas b(pic);
    b.add_regions(halves_map()).no_borders().no_fill();
    EXPECT_TRUE(testutil::same(b.finish(), pic));
    stb::canvas h(pic);
    h.add_regions(halves_map()).no_borders().fill_mean().opacity(0.5f);
    const stb::image half = h.finish();
    EXPECT_EQ(125, int(half(0, 0, 0)));  // halfway between 100 and the mean 150
}

UTEST(libstb_region_map_tests, test_a_canvas_checks_what_it_is_given_for_regions) {
    stb::canvas c(halves_picture());
    ASSERT_THROWS(c.add_regions(stb::region_map(stb::mat32i(2, 2, 1, std::vector<std::int32_t>(4, 0)), 1)),
                  std::invalid_argument);  // not the size of the picture
    ASSERT_THROWS(c.add_regions(stb::region_map()), std::invalid_argument);
    stb::canvas::regions_item& item = c.add_regions(halves_map());
    ASSERT_THROWS(item.borders("red", 0), std::invalid_argument);
    ASSERT_THROWS(item.opacity(1.5f), std::invalid_argument);
    ASSERT_THROWS(item.fill_colorize(std::vector<stb::color>{}), std::invalid_argument);
    const stb::region_map kept = halves_map();
    c.add_regions(kept);  // a copy: the map is still there and the canvas does not care
    EXPECT_EQ(2, kept.count());
    c.finish();
    ASSERT_THROWS(item.fill_mean(), std::invalid_argument);
    ASSERT_THROWS(c.add_regions(halves_map()), std::invalid_argument);
}
