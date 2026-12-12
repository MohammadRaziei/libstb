"""RegionMap: a label for every pixel, from superpixels() or from your own labels, and what is done with the regions."""

import pytest
np = pytest.importorskip("numpy")  # the tests below need numpy: without it this module is skipped

import libstb as stb


def noise(h, w, c=3, seed=0):
    return stb.Image(np.random.default_rng(seed).integers(0, 256, (h, w, c), dtype=np.uint8))


def quadrants(n=80):
    a = np.zeros((n, n, 3), np.uint8)
    a[:n // 2, :n // 2] = (200, 30, 30)
    a[:n // 2, n // 2:] = (30, 200, 30)
    a[n // 2:, :n // 2] = (30, 30, 200)
    a[n // 2:, n // 2:] = (220, 220, 40)
    return stb.Image(a)


def black(h, w):
    return stb.Image(np.zeros((h, w, 3), np.uint8))


def canvas_borders(sp, picture, color, width=1):
    """What a canvas draws for the borders of `sp` on `picture`, as an array."""
    c = stb.Canvas(picture)
    c.add_regions(sp).borders(width, color)
    return c.finish().numpy()


def canvas_fill(sp, picture, palette=None, mean=False):
    """What a canvas draws for the fill of `sp` (the mean colors, or a colour of its own) on `picture`, without borders."""
    c = stb.Canvas(picture)
    item = c.add_regions(sp)
    item.fill_mean() if mean else item.fill_colorize(palette)
    return c.finish().numpy()


def test_superpixels_give_a_region_map_and_repr_names_it():
    assert isinstance(noise(8, 8).superpixels(count=4), stb.RegionMap)
    assert repr(noise(8, 6).superpixels(count=4)).startswith("RegionMap(6x8")


def test_a_canvas_draws_the_borders_and_the_mean_colors_of_a_map():
    img = quadrants(40)
    sp = img.superpixels(count=16)
    lines = canvas_borders(sp, img, "#ffffff")
    assert lines.shape == (40, 40, 3) and (lines == 255).all(axis=2).any()
    assert canvas_fill(sp, img, mean=True).shape == (40, 40, 3)
    with pytest.raises(ValueError):
        stb.Canvas(noise(41, 40)).add_regions(sp)  # not the size of the map


def test_the_labels_view_keeps_the_map_alive():
    labels = noise(30, 30).superpixels(count=9).labels
    import gc
    gc.collect()
    assert labels.shape == (30, 30) and labels.max() >= 0


def test_label_lookup_and_repr():
    sp = noise(20, 30).superpixels(count=6)
    assert sp.region_of(0, 0) == sp.labels[0, 0] and sp.region_of(29, 19) == sp.labels[19, 29]
    assert "30x20" in repr(sp)
    with pytest.raises(IndexError):
        sp.region_of(30, 0)


def labelled(rows, count=None):
    return stb.RegionMap(np.array(rows, dtype=np.int32), count)


def test_a_map_from_your_own_labels_copies_them_and_checks_them():
    rows = np.array([[0, 0, 1], [0, 2, 1]], dtype=np.int32)
    sp = stb.RegionMap(rows)
    assert (sp.width, sp.height, sp.count) == (3, 2, 3)  # the count is the largest label + 1
    assert stb.RegionMap(rows, count=5).count == 5
    rows[0, 0] = 2
    assert sp.region_of(0, 0) == 0  # a copy
    assert (np.asarray(sp.labels) == [[0, 0, 1], [0, 2, 1]]).all()
    assert stb.RegionMap(rows.astype(np.int64)).count == 3  # another integer type is converted
    with pytest.raises(ValueError):
        stb.RegionMap(rows, count=2)  # label 2 is not below 2
    with pytest.raises(ValueError):
        stb.RegionMap(np.array([[0, -1]], dtype=np.int32))
    with pytest.raises(ValueError):
        stb.RegionMap(np.zeros((0, 3), dtype=np.int32))
    with pytest.raises(TypeError):
        stb.RegionMap(np.zeros((2, 2, 2), dtype=np.int32))


def test_width_is_the_width_of_the_line_centred_on_the_border():
    sp = labelled([[0, 0, 0, 1, 1, 1]] * 3)  # the border is between column 2 and column 3
    pic = black(3, 6)

    def columns(t):
        return np.flatnonzero(canvas_borders(sp, pic, "white", t)[0, :, 0]).tolist()

    assert columns(1) == [2] and columns(2) == [2, 3] and columns(3) == [1, 2, 3] and columns(4) == [1, 2, 3, 4]
    assert (canvas_borders(sp, pic, "white") == canvas_borders(sp, pic, "white", 1)).all()
    assert canvas_borders(sp, pic, "white", 1000)[..., 0].all()  # wider than the picture
    for bad in (0, -3):
        with pytest.raises(ValueError):
            stb.Canvas(pic).add_regions(sp).borders(bad, "white")


def test_the_alpha_of_the_border_color_blends_it_into_the_picture():
    sp = labelled([[0, 1]])
    img = stb.Image(np.full((1, 2, 3), 100, np.uint8))
    assert canvas_borders(sp, img, (200, 0, 50))[0, 0].tolist() == [200, 0, 50]  # opaque: replaced
    assert np.abs(canvas_borders(sp, img, (200, 0, 50, 128))[0, 0].astype(int) - [150, 50, 75]).max() <= 1
    assert canvas_borders(sp, img, (200, 0, 50, 0))[0, 0].tolist() == [100, 100, 100]
    assert canvas_borders(sp, img, (200, 0, 50))[0, 1].tolist() == [100, 100, 100]  # not on the border: untouched


def test_stats_gives_size_box_and_centroid_as_the_stats_of_connected_components_do():
    sp = labelled([[0, 0, 1], [0, 2, 1]], count=4)
    st = sp.stats  # one ComponentStat per region: area, x, y, width, height, cx, cy
    assert len(st) == 4 and all(isinstance(r, stb.ComponentStat) for r in st)
    assert (st[0].area, st[0].x, st[0].y, st[0].width, st[0].height) == (3, 0, 0, 2, 2) and (st[0].cx, st[0].cy) == pytest.approx((1 / 3, 1 / 3))
    assert tuple(st[1]) == (2, 2, 0, 1, 2, 2.0, 0.5)
    assert tuple(st[2]) == (1, 1, 1, 1, 1, 1.0, 1.0)
    assert tuple(st[3]) == (0,) * 7  # no pixel: all zeros
    big = noise(40, 30).superpixels(count=12)
    assert sum(r.area for r in big.stats) == 40 * 30
    assert [r.area for r in big.stats] == np.bincount(np.asarray(big.labels).ravel(), minlength=big.count).tolist()


def test_mask_marks_one_region_and_checks_the_number():
    sp = labelled([[0, 0, 1], [0, 2, 1]])
    assert (np.asarray(sp.mask(1)).reshape(2, 3) == [[0, 0, 255], [0, 0, 255]]).all()
    assert sp.mask(1).width == 3 and sp.mask(1).height == 2
    for bad in (-1, 3):
        with pytest.raises(IndexError):
            sp.mask(bad)


def test_mean_colors_are_unrounded_per_region_and_channel():
    sp = labelled([[0, 0, 1], [0, 2, 1]], count=4)
    gray = stb.Image(np.array([[10, 20, 30], [40, 50, 60]], np.uint8).reshape(2, 3, 1))
    m = sp.mean_colors(gray)
    assert m.dtype == np.float32 and m.shape == (4, 1)
    assert m[:, 0] == pytest.approx([70 / 3, 45, 50, 0])
    rgb = noise(20, 30)
    sp2 = rgb.superpixels(count=6)
    m2 = sp2.mean_colors(rgb)
    assert m2.shape == (sp2.count, 3)
    assert (np.rint(m2).astype(np.uint8)[np.asarray(sp2.labels)] == canvas_fill(sp2, rgb, mean=True)).all()
    with pytest.raises(ValueError):
        sp.mean_colors(noise(2, 2))


def test_a_canvas_colorizes_every_region_in_its_own_color_and_takes_a_palette():
    sp = labelled([list(range(20))])
    pic = canvas_fill(sp, black(1, 20))
    assert pic.shape == (1, 20, 3)
    assert pic[0, 0].tolist() == [242, 85, 85] and pic[0, 1].tolist() == [85, 131, 242]
    assert len({tuple(c) for c in pic[0].tolist()}) == 20
    assert (canvas_fill(sp, black(1, 20)) == pic).all()  # always the same picture
    three = labelled([[0, 1, 2]])
    mine = canvas_fill(three, black(1, 3), ["#010203", (4, 5, 6)])
    assert mine[0].tolist() == [[1, 2, 3], [4, 5, 6], [1, 2, 3]]  # region 2 goes round to palette[0]
    with pytest.raises(ValueError):
        stb.Canvas(black(1, 3)).add_regions(three).fill_colorize([])


def test_a_region_map_from_components_has_the_background_as_region_zero():
    mask = np.array([[255, 0, 0], [0, 0, 255]], np.uint8)
    pieces = stb.connected_components(stb.Image(mask[:, :, None]))  # an Image is a mask, an int32 array is a map of labels
    regions = stb.RegionMap(pieces)
    assert regions.count == pieces.count + 1 == 3
    assert np.asarray(regions.labels).tolist() == [[1, 0, 0], [0, 0, 2]]
    assert regions.region_of(1, 0) == 0 and regions.region_of(2, 1) == 2
    assert regions.stats[0].area == 4  # the background is region 0
    assert regions.stats[1:] == pieces.stats  # region i is the piece stats[i - 1]
    assert canvas_borders(regions, black(2, 3), "red").shape == (2, 3, 3)  # all that is done with regions works on it


# ---- Canvas.add_regions: an 8x2 picture in two halves. Left is red 100, 200, 100, 200 (mean 150), right is blue 40, 80, 40, 80
# (mean 60). The border (the pixel whose right neighbour is in another region) is the column x = 3.


def halves():
    a = np.zeros((2, 8, 3), np.uint8)
    a[:, 0:4:2, 0], a[:, 1:4:2, 0] = 100, 200
    a[:, 4:8:2, 2], a[:, 5:8:2, 2] = 40, 80
    return stb.Image(a), labelled([[0] * 4 + [1] * 4] * 2)


def test_a_regions_item_draws_nothing_until_told_to_and_borders_default_to_the_canvas_colour():
    pic, regions = halves()
    c = stb.Canvas(pic)
    c.add_regions(regions)  # no borders and no fill at the start
    assert (c.finish().numpy() == pic.numpy()).all()
    c = stb.Canvas(pic)
    c.set_color("white")
    c.add_regions(regions).borders()  # one pixel wide, in the canvas colour
    out = c.finish().numpy()
    assert out[:, 3].tolist() == [[255, 255, 255]] * 2
    assert (out[:, :3] == pic.numpy()[:, :3]).all() and (out[:, 4:] == pic.numpy()[:, 4:]).all()
    c = stb.Canvas(pic)
    item = c.add_regions(regions).borders(2, "red")
    assert isinstance(item, stb.CanvasRegions)
    out = c.finish().numpy()
    assert [out[0, x].tolist() for x in (3, 4)] == [[255, 0, 0]] * 2
    assert out[0, 2].tolist() == [100, 0, 0]


def test_borders_take_the_width_first_like_stroke_and_the_color_is_optional():
    pic, regions = halves()
    c = stb.Canvas(pic)
    c.set_color("white")
    c.add_regions(regions).borders(2)  # the width alone: the canvas colour
    out = c.finish().numpy()
    assert [out[0, x].tolist() for x in (3, 4)] == [[255, 255, 255]] * 2
    c = stb.Canvas(pic)
    c.add_regions(regions).borders(color="red")  # the color alone: one pixel wide
    out = c.finish().numpy()
    assert out[0, 3].tolist() == [255, 0, 0] and out[0, 4].tolist() == pic.numpy()[0, 4].tolist()
    # a number is never a color for borders (it would be taken for the width), not even as a gray level
    for bad in ((1, 77), (2, 0.5), (2.5,)):  # (77,) is not here: borders(77) is a width of 77 pixels
        with pytest.raises(TypeError):
            stb.Canvas(pic).add_regions(regions).borders(*bad)
    # only the color, as a name or as a tuple: one pixel wide, the same as borders(1, color)
    for color in ("red", (255, 0, 0), "#ff0000"):
        c = stb.Canvas(pic)
        c.add_regions(regions).borders(color)
        assert (c.finish().numpy() == canvas_borders(regions, pic, color)).all()
        assert canvas_borders(regions, pic, color)[0, 3].tolist() == [255, 0, 0]
    # the old order, color first, is an error and not a gray level or a width
    with pytest.raises(TypeError):
        stb.Canvas(pic).add_regions(regions).borders("red", 3)


def strip(out):
    """The pixels of the first row of an array as a list of [r, g, b]."""
    return out[0].tolist()


RED, BLUE, BLACK = [255, 0, 0], [0, 0, 255], [0, 0, 0]


def stripes():
    """Three regions side by side on a black picture: columns 0-1, 2-3 and 4-5 of one row."""
    return black(1, 6), labelled([[0, 0, 1, 1, 2, 2]])


def test_a_region_can_be_filled_on_its_own_and_fill_region_goes_on_with_the_item():
    pic, regions = stripes()
    c = stb.Canvas(pic)
    item = c.add_regions(regions)
    style = item.region(1)
    assert isinstance(style, stb.RegionStyle) and style.fill("red") is style
    assert strip(c.finish().numpy()) == [BLACK, BLACK, RED, RED, BLACK, BLACK]

    c = stb.Canvas(pic)
    item = c.add_regions(regions)
    assert item.fill_region(0, "red") is item  # the item, so that it goes on
    item.fill_region(2, (0, 0, 255)).fill_region(1, stb.Color(77))  # a gray level is a Color(gray)
    assert strip(c.finish().numpy()) == [RED, RED, [77] * 3, [77] * 3, BLUE, BLUE]


def test_several_regions_share_a_style_and_a_later_fill_is_on_top_of_the_whole_fill():
    pic, regions = stripes()
    for which in ([0, 2], (0, 2), range(0, 3, 2)):
        c = stb.Canvas(pic)
        c.add_regions(regions).regions(which).fill("red")
        assert strip(c.finish().numpy()) == [RED, RED, BLACK, BLACK, RED, RED]
    c = stb.Canvas(pic)
    c.add_regions(regions).regions([]).fill("red")  # an empty list styles nothing
    assert strip(c.finish().numpy()) == [BLACK] * 6
    c = stb.Canvas(pic)
    c.add_regions(regions).fill_colorize([(1, 1, 1), (2, 2, 2), (3, 3, 3)]).region(1).fill("red").region(0).fill("blue")  # the style goes from region to region
    assert strip(c.finish().numpy()) == [BLUE, BLUE, RED, RED, [3, 3, 3], [3, 3, 3]]
    c = stb.Canvas(pic)
    item = c.add_regions(regions).fill_colorize([(1, 1, 1)])
    item.region(1).fill("red").fill("blue")  # the last one is on top
    assert strip(c.finish().numpy()) == [[1] * 3] * 2 + [BLUE] * 2 + [[1] * 3] * 2


def test_the_borders_of_a_region_are_the_edges_that_have_it_on_a_side():
    pic, regions = stripes()  # the edges: between columns 1 and 2, and between 3 and 4; the line is on the left one

    def drawn(*which, **style):
        c = stb.Canvas(pic)
        c.add_regions(regions).regions(list(which)).borders(**style)
        return [i for i, px in enumerate(strip(c.finish().numpy())) if px != BLACK]

    assert drawn(0, color="red") == [1] and drawn(2, color="red") == [3]
    assert drawn(1, color="red") == [1, 3] and drawn(0, 2, color="red") == [1, 3] and drawn(0, 1, color="red") == [1, 3]
    assert drawn(1, width=3, color="red") == [0, 1, 2, 3, 4] and drawn(0, width=3, color="red") == [0, 1, 2]
    c = stb.Canvas(pic)
    c.set_color("white")
    c.add_regions(regions).region(0).borders()  # the canvas color, as it was when the item was added
    assert strip(c.finish().numpy())[1] == [255] * 3
    c = stb.Canvas(pic)
    c.add_regions(regions).region(1).borders("red").fill("blue")  # a style chains with itself
    assert strip(c.finish().numpy()) == [BLACK, RED, BLUE, RED, BLACK, BLACK]


def test_the_order_is_the_fill_then_the_single_fills_then_the_borders_then_the_single_borders():
    pic, regions = stripes()
    c = stb.Canvas(pic)
    item = c.add_regions(regions)
    item.region(0).borders(1, "red")  # asked first, drawn last
    item.borders(1, "white").fill_mean().region(0).fill("blue")
    out = strip(c.finish().numpy())
    assert out[0] == BLUE and out[1] == RED and out[3] == [255] * 3  # pixel 1 is on both borders: the single one wins
    c = stb.Canvas(pic)
    item = c.add_regions(regions)
    item.region(2).fill("red").borders(1, "white")
    item.no_fill().no_borders()  # no_fill and no_borders undo the single ones too
    assert strip(c.finish().numpy()) == [BLACK] * 6


def test_a_region_style_checks_its_arguments_and_keeps_the_item_alive():
    pic, regions = stripes()
    c = stb.Canvas(pic)
    item = c.add_regions(regions)
    for bad in (-1, 3):
        with pytest.raises(IndexError):
            item.region(bad)
        with pytest.raises(IndexError):
            item.fill_region(bad, "red")
    with pytest.raises(IndexError):
        item.regions([0, 9])
    style = item.region(1)
    for width in (0, -2):
        with pytest.raises(ValueError):
            style.borders(width, "red")
    for bad in ((1, 77), (2, 0.5), (2.5,)):  # a number is never a border color, as for the item
        with pytest.raises(TypeError):
            style.borders(*bad)
    with pytest.raises(IndexError):
        style.region(5)
    style.region(2).borders("red")  # still works after the errors
    del item
    assert style.fill("blue") is style  # the item stays alive for the style
    c.finish()
    with pytest.raises(ValueError):
        style.fill("red")  # a finished canvas
    with pytest.raises(ValueError):
        c.add_regions(regions)
    lone = stb.Canvas(pic).add_regions(regions).region(0)  # the canvas and the item are not named: the style keeps them
    assert lone.fill("red") is lone


def test_opacity_and_the_blend_of_the_item_are_those_of_the_single_regions_too():
    pic, regions = stripes()
    c = stb.Canvas(pic)
    c.add_regions(regions).region(1).fill("red").region(0).borders("red")
    item = c.add_regions(regions).opacity(0.0)
    item.region(1).fill("red")
    out = strip(c.finish().numpy())
    assert out[2] == RED and out[1] == RED  # the first item at full opacity
    pic2 = stb.Image(np.full((1, 6, 3), 100, np.uint8))
    c = stb.Canvas(pic2)
    c.add_regions(regions).region(1).fill((200, 0, 50, 128))  # the alpha of the color blends it in
    out = np.array(strip(c.finish().numpy()))
    assert np.abs(out[2] - [150, 50, 75]).max() <= 1 and out[0].tolist() == [100] * 3


def test_neighbors_and_adjacency_tell_which_regions_touch():
    regions = labelled([[0, 0, 1], [0, 2, 1], [2, 2, 1]])
    assert regions.neighbors(0) == [1, 2] and regions.neighbors(1) == [0, 2] and regions.neighbors(2) == [0, 1]
    edges = regions.adjacency
    assert isinstance(edges, list) and all(isinstance(e, stb.RegionEdge) for e in edges)
    assert [tuple(e) for e in edges] == [(0, 1, 1), (0, 2, 3), (1, 2, 2)]  # (a, b, length), by (a, b)
    a, b, length = edges[1]  # it unpacks like a tuple
    assert (a, b, length) == (0, 2, 3) and (edges[1].a, edges[1].b, edges[1].length) == (0, 2, 3) and len(edges[1]) == 3
    assert edges[0] == regions.adjacency[0] and edges[0] != edges[1] and "length=1" in repr(edges[0])
    assert sum(e.length for e in edges) == 6  # the pairs of side-by-side pixels in two regions
    # a corner is not a side: 1 and 2 are on the diagonal
    corner = labelled([[0, 1], [2, 0]])
    assert corner.neighbors(1) == [0] and corner.neighbors(2) == [0] and [tuple(e) for e in corner.adjacency] == [(0, 1, 2), (0, 2, 2)]
    # a region with no pixel touches nothing, and one region alone has no pair
    assert labelled([[0, 2]], count=4).neighbors(1) == [] and labelled([[0, 2]], count=4).neighbors(0) == [2]
    assert labelled([[0, 0], [0, 0]]).adjacency == [] and labelled([[0, 0], [0, 0]]).neighbors(0) == []
    for bad in (-1, 3):
        with pytest.raises(IndexError):
            regions.neighbors(bad)
    # the superpixels of a picture: every pair is a < b, the lists agree with the edges, and a region touches at least one other
    sp = noise(40, 30).superpixels(count=12)
    pairs = {(e.a, e.b) for e in sp.adjacency}
    assert all(e.a < e.b and e.length > 0 for e in sp.adjacency) and pairs == {(a, b) for a in range(sp.count) for b in sp.neighbors(a) if a < b}
    assert all(sp.neighbors(r) == sorted(sp.neighbors(r)) and sp.neighbors(r) for r in range(sp.count))


def test_the_neighbors_of_a_region_can_be_drawn_with_regions():
    pic, regions = stripes()
    c = stb.Canvas(pic)
    item = c.add_regions(regions)
    item.regions(regions.neighbors(1)).fill("red")  # the neighbors of the middle stripe, a list of ints
    item.fill_region(1, "blue")
    assert strip(c.finish().numpy()) == [RED, RED, BLUE, BLUE, RED, RED]


def test_a_canvas_fills_regions_with_the_mean_colour_or_a_palette():
    pic, regions = halves()
    c = stb.Canvas(pic)
    c.add_regions(regions).fill_mean()
    out = c.finish().numpy()
    assert (out[:, :4] == [150, 0, 0]).all() and (out[:, 4:] == [0, 0, 60]).all()
    c = stb.Canvas(pic)
    c.add_regions(regions).fill_colorize(["#010203", (4, 5, 6)])
    out = c.finish().numpy()
    assert out[1, 3].tolist() == [1, 2, 3] and out[0, 4].tolist() == [4, 5, 6]
    c = stb.Canvas(pic)
    c.add_regions(regions).fill_colorize()
    gold = c.finish().numpy()
    assert gold[0, 0].tolist() == [242, 85, 85] and gold[1, 7].tolist() == [85, 131, 242]  # the golden-angle colors of regions 0 and 1


def test_the_mean_is_of_the_picture_below_the_item_and_a_later_item_is_on_top():
    pic, regions = halves()
    c = stb.Canvas(pic)
    c.add_rect(0, 0, 8, 2).fill("white")
    c.add_regions(regions).fill_mean()
    c.add_rect(0, 0, 2, 2).fill("red")
    out = c.finish().numpy()
    assert out[1, 5].tolist() == [255, 255, 255] and out[0, 0].tolist() == [255, 0, 0]


def test_opacity_and_no_fill_no_borders_on_a_canvas_region_item():
    pic, regions = halves()
    c = stb.Canvas(pic)
    c.add_regions(regions).fill_mean().opacity(0.0)
    assert (c.finish().numpy() == pic.numpy()).all()
    c = stb.Canvas(pic)
    c.add_regions(regions).borders(3, "red").fill_mean().no_borders().no_fill()  # no_borders and no_fill undo them
    assert (c.finish().numpy() == pic.numpy()).all()
    c = stb.Canvas(pic)
    c.add_regions(regions).fill_mean().opacity(0.5)
    assert c.finish().numpy()[0, 0, 0] == 125  # halfway between 100 and the mean 150


def test_a_canvas_checks_what_it_is_given_for_regions():
    pic, regions = halves()
    c = stb.Canvas(pic)
    with pytest.raises(ValueError):
        c.add_regions(labelled([[0, 0], [0, 0]]))  # not the size of the picture
    item = c.add_regions(regions)
    with pytest.raises(ValueError):
        item.borders(0, "red")
    with pytest.raises(ValueError):
        item.opacity(1.5)
    with pytest.raises(ValueError):
        item.fill_colorize([])
    c.finish()
    with pytest.raises(ValueError):
        item.fill_mean()
    with pytest.raises(ValueError):
        c.add_regions(regions)
