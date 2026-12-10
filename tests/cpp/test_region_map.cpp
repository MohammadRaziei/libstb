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
