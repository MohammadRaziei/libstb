#include <cmath>
#include <cstdint>
#include <cstdlib>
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

// What a canvas draws for a map on a black picture of the map's size: the borders in colour c, `width` pixels wide.
stb::image border_picture(const stb::region_map& sp, const stb::color& c, int width = 1) {
    stb::canvas cv(stb::image(sp.width(), sp.height(), stb::pixel_format::rgb));
    cv.add_regions(sp).borders(width, c);
    return cv.finish();
}

// Is the pixel of a border_picture() one that is drawn (not black)?
bool on(const stb::image& pic, int x, int y) { return pic(x, y, 0) != 0 || pic(x, y, 1) != 0 || pic(x, y, 2) != 0; }

// How many pixels of a border_picture() are drawn.
int drawn(const stb::image& pic) {
    int n = 0;
    for (int y = 0; y < pic.height(); ++y)
        for (int x = 0; x < pic.width(); ++x) n += on(pic, x, y);
    return n;
}

}  // namespace

UTEST(libstb_region_map_tests, test_the_map_checks_its_labels_and_copies_explicitly) {
    stb::mat32i labels(2, 2, 1, std::vector<std::int32_t>{0, 1, 1, 2});
    const stb::region_map ok(labels.copy(), 3);
    EXPECT_EQ(3, ok.count());
    EXPECT_EQ(2, ok.region_of(1, 1));
    ASSERT_THROWS(stb::region_map(labels.copy(), 2), std::invalid_argument);  // label 2 is not below 2
    ASSERT_THROWS(stb::region_map(labels.copy(), 0), std::invalid_argument);
    ASSERT_THROWS(stb::region_map(stb::mat32i(2, 2, 3), 3), std::invalid_argument);  // three channels
    const stb::region_map c = ok.copy();
    EXPECT_TRUE(c.labels().data() != ok.labels().data());
    EXPECT_TRUE(labels_equal(c, ok));
}

UTEST(libstb_region_map_tests, test_a_canvas_draws_the_borders_and_the_mean_colors_of_a_map) {
    // two regions: the left column and the right column of a 2x2 image
    const stb::region_map sp(stb::mat32i(2, 2, 1, std::vector<std::int32_t>{0, 1, 0, 1}), 2);
    const stb::image rgb(2, 2, stb::pixel_format::rgb, std::vector<std::uint8_t>{10, 0, 0, 100, 0, 0, 30, 0, 0, 200, 0, 0});

    stb::canvas lines(rgb);
    lines.add_regions(sp).borders(1, stb::color(7, 8, 9));
    const stb::image b = lines.finish();
    EXPECT_EQ(7, int(b(0, 0, 0)));  // the left column ends a region
    EXPECT_EQ(8, int(b(0, 1, 1)));
    EXPECT_EQ(100, int(b(1, 0, 0)));  // the right column ends the image, not a region: untouched
    EXPECT_EQ(0, int(b(1, 0, 1)));

    stb::canvas mosaic(rgb);
    mosaic.add_regions(sp).fill_mean();
    const stb::image mean = mosaic.finish();
    EXPECT_EQ(20, int(mean(0, 0, 0)));  // (10 + 30) / 2
    EXPECT_EQ(20, int(mean(0, 1, 0)));
    EXPECT_EQ(150, int(mean(1, 0, 0)));  // (100 + 200) / 2
}

UTEST(libstb_region_map_tests, test_the_width_is_the_width_of_the_line_centred_on_the_border) {
    // 6 x 3: the left three columns are region 0, the right three region 1; the border is between column 2 and column 3
    std::vector<std::int32_t> v;
    for (int y = 0; y < 3; ++y)
        for (int x = 0; x < 6; ++x) v.push_back(x < 3 ? 0 : 1);
    const stb::region_map sp(stb::mat32i(6, 3, 1, v), 2);
    const stb::color c(9, 8, 7, 255);
    const int want_columns[][2] = {{2, 2}, {2, 3}, {1, 3}, {1, 4}};  // width 1 .. 4: the first and the last column drawn
    for (int t = 1; t <= 4; ++t) {
        const stb::image b = border_picture(sp, c, t);
        for (int y = 0; y < 3; ++y)
            for (int x = 0; x < 6; ++x) {
                const bool is_on = x >= want_columns[t - 1][0] && x <= want_columns[t - 1][1];
                EXPECT_EQ(is_on ? 9 : 0, int(b(x, y, 0)));
            }
        EXPECT_EQ(3 * t, drawn(b));
    }
    EXPECT_EQ(18, drawn(border_picture(sp, c, 1000)));  // wider than the picture: everything is drawn
    EXPECT_EQ(drawn(border_picture(sp, c)), drawn(border_picture(sp, c, 1)));
    stb::canvas cv(stb::image(6, 3, stb::pixel_format::rgb));
    ASSERT_THROWS(cv.add_regions(sp).borders(0, c), std::invalid_argument);
    ASSERT_THROWS(cv.add_regions(sp).borders(-1, c), std::invalid_argument);
}

namespace {

// Three regions side by side on a black picture: columns 0-1, 2-3 and 4-5 of one row.
stb::region_map stripe_map() { return stb::region_map(stb::mat32i(6, 1, 1, std::vector<std::int32_t>{0, 0, 1, 1, 2, 2}), 3); }
stb::image stripe_picture() { return stb::image(6, 1, stb::pixel_format::rgb); }

// The first row of a finished canvas as 0 (black) or the red channel, to read what was drawn.
std::vector<int> red_of(const stb::image& pic) {
    std::vector<int> out;
    for (int x = 0; x < pic.width(); ++x) out.push_back(int(pic(x, 0, 0)));
    return out;
}

}  // namespace

UTEST(libstb_region_map_tests, test_a_region_can_be_filled_on_its_own_and_fill_region_goes_on_with_the_item) {
    stb::canvas a(stripe_picture());
    a.add_regions(stripe_map()).region(1).fill("red");
    EXPECT_TRUE(red_of(a.finish()) == (std::vector<int>{0, 0, 255, 255, 0, 0}));

    stb::canvas b(stripe_picture());
    stb::canvas::regions_item& item = b.add_regions(stripe_map());
    EXPECT_TRUE(&item.fill_region(0, stb::color(255, 0, 0)) == &item);  // the item, so that it goes on
    item.fill_region(2, "red");
    EXPECT_TRUE(red_of(b.finish()) == (std::vector<int>{255, 255, 0, 0, 255, 255}));

    stb::canvas c(stripe_picture());
    c.add_regions(stripe_map()).regions({0, 2}).fill("red");  // several regions with one style
    EXPECT_TRUE(red_of(c.finish()) == (std::vector<int>{255, 255, 0, 0, 255, 255}));

    stb::canvas d(stripe_picture());
    d.add_regions(stripe_map()).regions({}).fill("red");  // an empty list styles nothing
    EXPECT_TRUE(red_of(d.finish()) == (std::vector<int>(6, 0)));

    stb::canvas e(stripe_picture());
    e.add_regions(stripe_map()).fill_colorize({stb::color(1, 1, 1), stb::color(2, 2, 2), stb::color(3, 3, 3)}).region(1).fill("red").region(0).fill("blue");
    const stb::image out = e.finish();
    EXPECT_EQ(0, int(out(0, 0, 0)));
    EXPECT_EQ(255, int(out(0, 0, 2)));  // region 0 blue
    EXPECT_EQ(255, int(out(2, 0, 0)));  // region 1 red
    EXPECT_EQ(3, int(out(4, 0, 0)));    // region 2: its own colour of the fill
}

UTEST(libstb_region_map_tests, test_the_borders_of_a_region_are_the_edges_that_have_it_on_a_side) {
    // the edges: between columns 1 and 2, and between 3 and 4; the line is on the left one
    const auto drawn = [](const std::vector<int>& which, int width) {
        stb::canvas cv(stripe_picture());
        cv.add_regions(stripe_map()).regions(which).borders(width, "red");
        std::vector<int> cols;
        const std::vector<int> red = red_of(cv.finish());
        for (int x = 0; x < 6; ++x)
            if (red[std::size_t(x)]) cols.push_back(x);
        return cols;
    };
    EXPECT_TRUE(drawn({0}, 1) == (std::vector<int>{1}));
    EXPECT_TRUE(drawn({2}, 1) == (std::vector<int>{3}));
    EXPECT_TRUE(drawn({1}, 1) == (std::vector<int>{1, 3}));
    EXPECT_TRUE(drawn({0, 2}, 1) == (std::vector<int>{1, 3}));
    EXPECT_TRUE(drawn({1}, 3) == (std::vector<int>{0, 1, 2, 3, 4}));
    EXPECT_TRUE(drawn({0}, 3) == (std::vector<int>{0, 1, 2}));

    stb::canvas w(stripe_picture());
    w.set_color("white");
    w.add_regions(stripe_map()).region(0).borders();  // the canvas colour, as it was when the item was added
    EXPECT_EQ(255, int(w.finish()(1, 0, 1)));

    stb::canvas c(stripe_picture());
    c.add_regions(stripe_map()).region(1).borders("red").fill("blue");  // a style chains with itself
    const stb::image out = c.finish();
    EXPECT_EQ(255, int(out(1, 0, 0)));  // the border
    EXPECT_EQ(255, int(out(2, 0, 2)));  // the fill
    EXPECT_EQ(0, int(out(2, 0, 0)));
    EXPECT_EQ(255, int(out(3, 0, 0)));  // the border is on top of the fill
}

UTEST(libstb_region_map_tests, test_the_single_styles_are_drawn_in_their_order_undone_by_no_fill_and_checked) {
    stb::canvas a(stripe_picture());
    stb::canvas::regions_item& item = a.add_regions(stripe_map());
    item.region(0).borders(1, "red");  // asked first, drawn after the borders of the whole item
    item.borders(1, "white").fill_mean().region(0).fill("blue");
    const stb::image out = a.finish();
    EXPECT_EQ(255, int(out(0, 0, 2)));  // the fill of the region
    EXPECT_EQ(255, int(out(1, 0, 0)));  // pixel 1 is on both borders: the single one is on top, red
    EXPECT_EQ(0, int(out(1, 0, 1)));
    EXPECT_EQ(255, int(out(3, 0, 1)));  // pixel 3 is only on the white border of the item

    stb::canvas b(stripe_picture());
    stb::canvas::regions_item& undone = b.add_regions(stripe_map());
    undone.region(2).fill("red").borders(1, "white");
    undone.no_fill().no_borders();  // they undo the single ones too
    EXPECT_TRUE(red_of(b.finish()) == (std::vector<int>(6, 0)));

    stb::canvas c(stripe_picture());
    stb::canvas::regions_item& item2 = c.add_regions(stripe_map());
    ASSERT_THROWS(item2.region(3), std::out_of_range);
    ASSERT_THROWS(item2.region(-1), std::out_of_range);
    ASSERT_THROWS(item2.regions({0, 9}), std::out_of_range);
    ASSERT_THROWS(item2.fill_region(3, "red"), std::out_of_range);
    ASSERT_THROWS(item2.region(0).borders(0, "red"), std::invalid_argument);
    item2.opacity(0.0f).region(1).fill("red");  // the opacity of the item is that of the single fills too
    EXPECT_TRUE(red_of(c.finish()) == (std::vector<int>(6, 0)));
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
        const stb::image pic = border_picture(sp, stb::color(1, 2, 3), t);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                bool want = false;
                for (const auto& q : thin) {
                    const int dx = x - q.first, dy = y - q.second;
                    if (dx < a || dx > b || dy < a || dy > b) continue;
                    const int u = 2 * dx - (a + b), v = 2 * dy - (a + b);
                    if (u * u + v * v <= t * t) want = true;
                }
                EXPECT_EQ(want ? 1 : 0, on(pic, x, y) ? 1 : 0);
            }
    }
}

UTEST(libstb_region_map_tests, test_the_alpha_of_the_border_colour_blends_it_into_the_picture) {
    const stb::region_map sp(stb::mat32i(2, 1, 1, std::vector<std::int32_t>{0, 1}), 2);  // the border is pixel 0
    const stb::image src(2, 1, stb::pixel_format::rgb, std::vector<std::uint8_t>{100, 100, 100, 100, 100, 100});
    const auto draw = [&](const stb::color& c) {
        stb::canvas cv(src);
        cv.add_regions(sp).borders(1, c);
        return cv.finish();
    };
    const stb::image opaque = draw(stb::color(200, 0, 50, 255));
    EXPECT_EQ(200, int(opaque(0, 0, 0)));  // 255 replaces the pixel
    EXPECT_EQ(0, int(opaque(0, 0, 1)));
    EXPECT_EQ(50, int(opaque(0, 0, 2)));
    const stb::image half = draw(stb::color(200, 0, 50, 128));
    EXPECT_TRUE(std::abs(int(half(0, 0, 0)) - 150) <= 1);  // about half way between 100 and 200
    EXPECT_TRUE(std::abs(int(half(0, 0, 1)) - 50) <= 1);
    EXPECT_TRUE(std::abs(int(half(0, 0, 2)) - 75) <= 1);
    EXPECT_EQ(100, int(half(1, 0, 0)));  // not on the border: untouched
    EXPECT_EQ(100, int(draw(stb::color(200, 0, 50, 0))(0, 0, 0)));  // alpha 0 draws nothing
}

UTEST(libstb_region_map_tests, test_adjacency_gives_the_pairs_that_touch_and_the_length_of_their_border) {
    // 0 0 1
    // 0 2 1
    // 2 2 1
    const stb::region_map sp(stb::mat32i(3, 3, 1, std::vector<std::int32_t>{0, 0, 1, 0, 2, 1, 2, 2, 1}), 3);
    const std::vector<stb::region_edge>& edges = sp.adjacency();
    ASSERT_EQ(3u, edges.size());
    EXPECT_TRUE(edges[0] == (stb::region_edge{0, 1, 1}));  // one pair of pixels: the top row
    EXPECT_TRUE(edges[1] == (stb::region_edge{0, 2, 3}));  // the middle row, and two pairs of pixels one above the other
    EXPECT_TRUE(edges[2] == (stb::region_edge{1, 2, 2}));  // the middle and the bottom row
    EXPECT_TRUE(edges[0] != edges[1]);
    EXPECT_TRUE(&edges == &sp.adjacency());  // found once
    EXPECT_TRUE(sp.neighbors(0) == (std::vector<int>{1, 2}));
    EXPECT_TRUE(sp.neighbors(1) == (std::vector<int>{0, 2}));
    EXPECT_TRUE(sp.neighbors(2) == (std::vector<int>{0, 1}));

    // regions that only meet at a corner do not touch: 1 and 2 are on the diagonal
    const stb::region_map corner(stb::mat32i(2, 2, 1, std::vector<std::int32_t>{0, 1, 2, 0}), 3);
    ASSERT_EQ(2u, corner.adjacency().size());
    EXPECT_TRUE(corner.adjacency()[0] == (stb::region_edge{0, 1, 2}));
    EXPECT_TRUE(corner.adjacency()[1] == (stb::region_edge{0, 2, 2}));
    EXPECT_TRUE(corner.neighbors(1) == (std::vector<int>{0}));
    EXPECT_TRUE(corner.neighbors(2) == (std::vector<int>{0}));

    // a region with no pixel (a map of your own) touches nothing; one region alone has no pair
    const stb::region_map holes(stb::mat32i(2, 1, 1, std::vector<std::int32_t>{0, 2}), 4);
    EXPECT_TRUE(holes.neighbors(1).empty());
    EXPECT_TRUE(holes.neighbors(3).empty());
    EXPECT_TRUE(holes.neighbors(0) == (std::vector<int>{2}));
    const stb::region_map alone(stb::mat32i(2, 2, 1, std::vector<std::int32_t>{0, 0, 0, 0}), 1);
    EXPECT_TRUE(alone.adjacency().empty());
    EXPECT_TRUE(alone.neighbors(0).empty());

    ASSERT_THROWS(sp.neighbors(-1), std::out_of_range);
    ASSERT_THROWS(sp.neighbors(3), std::out_of_range);
    ASSERT_THROWS(stb::region_map().neighbors(0), std::out_of_range);
    EXPECT_TRUE(stb::region_map().adjacency().empty());

    // a copy has its own, a move takes them, and a temporary map gives a copy that does not dangle
    const stb::region_map copy = sp.copy();
    EXPECT_TRUE(copy.adjacency() == sp.adjacency());
    EXPECT_TRUE(&copy.adjacency() != &sp.adjacency());
    stb::region_map moved = sp.copy();
    const stb::region_map taken(std::move(moved));
    EXPECT_TRUE(taken.neighbors(1) == (std::vector<int>{0, 2}));
    const std::vector<int> from_temporary = sp.copy().neighbors(0);
    EXPECT_TRUE(from_temporary == (std::vector<int>{1, 2}));
    EXPECT_EQ(3u, sp.copy().adjacency().size());
}

UTEST(libstb_region_map_tests, test_stats_are_found_once_and_follow_a_copy_and_a_move) {
    const stb::region_map sp(stb::mat32i(3, 2, 1, std::vector<std::int32_t>{0, 0, 1, 0, 2, 1}), 3);
    const std::vector<stb::component_stat>& a = sp.stats();
    EXPECT_TRUE(&a == &sp.stats());  // the same vector every time: nothing is computed again
    ASSERT_EQ(3u, a.size());
    EXPECT_EQ(3, a[0].area);

    const stb::region_map copy = sp.copy();
    ASSERT_EQ(3u, copy.stats().size());
    EXPECT_EQ(3, copy.stats()[0].area);
    EXPECT_TRUE(&copy.stats() != &sp.stats());  // a copy has its own

    stb::region_map moved = sp.copy();
    const stb::region_map taken(std::move(moved));
    EXPECT_EQ(2, taken.stats()[1].area);

    const std::vector<stb::component_stat> from_temporary = sp.copy().stats();  // a temporary map gives a copy, not a dangling reference
    EXPECT_EQ(3, from_temporary[0].area);
    EXPECT_EQ(0u, stb::region_map().stats().size());  // an empty map: no regions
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
    const stb::image8u ga(3, 2, stb::pixel_format::gray_alpha, std::vector<std::uint8_t>{10, 0, 20, 0, 30, 0, 40, 0, 50, 255, 60, 0});
    const stb::mat32f two = sp.mean_colors(ga);
    ASSERT_EQ(2, two.channels());
    EXPECT_NEAR(two(2, 0, 1), 255.0f, 1e-5f);
    ASSERT_THROWS(sp.mean_colors(stb::image8u(2, 2, stb::pixel_format::gray)), std::invalid_argument);
    ASSERT_THROWS(sp.mean_colors(stb::mat8u(3, 2, 5)), std::invalid_argument);
}

UTEST(libstb_region_map_tests, test_a_canvas_colorizes_every_region_in_its_own_colour_and_takes_a_palette) {
    std::vector<std::int32_t> v;
    for (int i = 0; i < 20; ++i) v.push_back(i);
    const stb::region_map sp(stb::mat32i(20, 1, 1, v), 20);
    const auto paint = [](const stb::region_map& m) {
        stb::canvas cv(stb::image(m.width(), m.height(), stb::pixel_format::rgb));
        cv.add_regions(m).fill_colorize();
        return cv.finish();
    };
    const stb::image pic = paint(sp);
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
    const stb::image again = paint(sp);
    EXPECT_EQ(0, std::memcmp(pic.data(), again.data(), pic.size()));  // always the same picture

    const stb::region_map three(stb::mat32i(3, 1, 1, std::vector<std::int32_t>{0, 1, 2}), 3);
    stb::canvas cv(stb::image(3, 1, stb::pixel_format::rgb));
    cv.add_regions(three).fill_colorize({stb::color(1, 2, 3, 0), stb::color(4, 5, 6)});
    const stb::image mine = cv.finish();
    EXPECT_EQ(1, int(mine(0, 0, 0)));  // the alpha is ignored
    EXPECT_EQ(5, int(mine(1, 0, 1)));
    EXPECT_EQ(3, int(mine(2, 0, 2)));  // region 2 goes round to palette[0]
}

UTEST(libstb_region_map_tests, test_a_region_map_from_components_has_the_background_as_region_zero) {
    // two pieces of 1s ({0,0} and {2,1}) on a background of 0s
    stb::mat8u mask(3, 2, 1, std::vector<std::uint8_t>{255, 0, 0, 0, 0, 255});
    const stb::components c = stb::connected_components(mask);
    ASSERT_EQ(2, c.count);
    const stb::region_map r(c);  // copies the labels
    EXPECT_EQ(3, r.count());
    EXPECT_EQ(0, r.region_of(1, 0));
    EXPECT_EQ(1, r.region_of(0, 0));
    EXPECT_EQ(2, r.region_of(2, 1));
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

UTEST(libstb_region_map_tests, test_a_regions_item_draws_nothing_until_told_to_and_borders_default_to_the_canvas_colour) {
    const stb::image pic = halves_picture();
    stb::canvas none(pic);
    none.add_regions(halves_map());  // no borders and no fill at the start
    EXPECT_TRUE(testutil::same(none.finish(), pic));

    stb::canvas c(pic);
    c.set_color("white");
    c.add_regions(halves_map()).borders();  // one pixel wide, in the canvas colour
    const stb::image out = c.finish();
    for (int y = 0; y < 2; ++y) {
        for (int ch = 0; ch < 3; ++ch) EXPECT_EQ(255, int(out(3, y, ch)));  // the border
        EXPECT_EQ(int(pic(2, y, 0)), int(out(2, y, 0)));                       // the rest is the picture
        EXPECT_EQ(int(pic(4, y, 2)), int(out(4, y, 2)));
    }
}

UTEST(libstb_region_map_tests, test_borders_take_the_width_first_and_the_colour_alone_is_one_pixel) {
    const stb::image pic = halves_picture();
    const auto draw = [&](const auto& set) {
        stb::canvas c(pic);
        set(c.add_regions(halves_map()));
        return c.finish();
    };
    const stb::image only = draw([](auto& item) { item.borders("red"); });
    const stb::image full = draw([](auto& item) { item.borders(1, "red"); });
    EXPECT_TRUE(testutil::same(only, full));  // borders(c) is borders(1, c)
    EXPECT_EQ(255, int(only(3, 0, 0)));
    EXPECT_EQ(0, int(only(3, 0, 1)));
    EXPECT_EQ(int(pic(4, 0, 0)), int(only(4, 0, 0)));  // one pixel wide: column 4 is the picture

    const stb::image wide = draw([](auto& item) { item.borders(2, stb::color(255, 0, 0)); });
    EXPECT_EQ(255, int(wide(3, 0, 0)));
    EXPECT_EQ(255, int(wide(4, 0, 0)));  // two pixels wide

    const stb::image width_only = draw([](auto& item) { item.borders(2); });  // the canvas colour
    EXPECT_FALSE(testutil::same(width_only, pic));
}

UTEST(libstb_region_map_tests, test_a_canvas_region_item_takes_its_own_border_colour_and_width) {
    stb::canvas c(halves_picture());
    c.add_regions(halves_map()).borders(2, "red");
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
    c.add_regions(halves_map()).fill_mean();
    const stb::image mean = c.finish();
    for (int y = 0; y < 2; ++y) {
        EXPECT_EQ(150, int(mean(0, y, 0)));
        EXPECT_EQ(150, int(mean(3, y, 0)));
        EXPECT_EQ(60, int(mean(4, y, 2)));
        EXPECT_EQ(60, int(mean(7, y, 2)));
    }
    stb::canvas p(halves_picture());
    p.add_regions(halves_map()).fill_colorize(std::vector<stb::color>{"#010203", "#040506"});
    const stb::image pal = p.finish();
    EXPECT_EQ(1, int(pal(0, 0, 0)));
    EXPECT_EQ(3, int(pal(3, 1, 2)));
    EXPECT_EQ(4, int(pal(4, 0, 0)));
    stb::canvas d(halves_picture());
    d.add_regions(halves_map()).fill_colorize();
    const stb::image gold = d.finish();
    EXPECT_EQ(242, int(gold(0, 0, 0)));  // region 0: the first colour of the golden angle, 242, 85, 85
    EXPECT_EQ(85, int(gold(3, 1, 2)));
    EXPECT_EQ(85, int(gold(4, 0, 0)));   // region 1: 85, 131, 242
    EXPECT_EQ(242, int(gold(7, 1, 2)));
}

UTEST(libstb_region_map_tests, test_a_region_item_takes_the_mean_of_the_picture_below_it_and_keeps_the_order) {
    stb::canvas c(halves_picture());
    c.add_rect(0, 0, 8, 2).fill("white");                            // the picture below the item is white
    c.add_regions(halves_map()).fill_mean();             // so its mean colour is white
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
    b.add_regions(halves_map()).borders(3, "red").fill_mean().no_borders().no_fill();  // no_borders and no_fill undo them
    EXPECT_TRUE(testutil::same(b.finish(), pic));
    stb::canvas h(pic);
    h.add_regions(halves_map()).fill_mean().opacity(0.5f);
    const stb::image half = h.finish();
    EXPECT_EQ(125, int(half(0, 0, 0)));  // halfway between 100 and the mean 150
}

UTEST(libstb_region_map_tests, test_a_canvas_checks_what_it_is_given_for_regions) {
    stb::canvas c(halves_picture());
    ASSERT_THROWS(c.add_regions(stb::region_map(stb::mat32i(2, 2, 1, std::vector<std::int32_t>(4, 0)), 1)),
                  std::invalid_argument);  // not the size of the picture
    ASSERT_THROWS(c.add_regions(stb::region_map()), std::invalid_argument);
    stb::canvas::regions_item& item = c.add_regions(halves_map());
    ASSERT_THROWS(item.borders(0, "red"), std::invalid_argument);
    ASSERT_THROWS(item.opacity(1.5f), std::invalid_argument);
    ASSERT_THROWS(item.fill_colorize(std::vector<stb::color>{}), std::invalid_argument);
    const stb::region_map kept = halves_map();
    c.add_regions(kept);  // a copy: the map is still there and the canvas does not care
    EXPECT_EQ(2, kept.count());
    c.finish();
    ASSERT_THROWS(item.fill_mean(), std::invalid_argument);
    ASSERT_THROWS(c.add_regions(halves_map()), std::invalid_argument);
}
