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


def test_superpixels_give_a_region_map_and_repr_names_it():
    assert isinstance(noise(8, 8).superpixels(count=4), stb.RegionMap)
    assert repr(noise(8, 6).superpixels(count=4)).startswith("RegionMap(6x8")


def test_borders_and_mean_color():
    img = quadrants(40)
    sp = img.superpixels(count=16)
    b = np.asarray(sp.borders((10, 20, 30, 255)).layer())
    assert b.shape == (40, 40, 4) and set(np.unique(b[..., 3])) <= {0, 255}
    ov = np.asarray(sp.borders("#ffffff").draw(img))
    assert ov.shape == (40, 40, 3) and (ov == 255).all(axis=2).any()
    gray = stb.Image(np.arange(1600, dtype=np.uint8).reshape(40, 40, 1))
    assert np.asarray(sp.borders().draw(gray)).shape == (40, 40, 3)  # gray becomes RGB so that the colour shows
    assert np.asarray(sp.mean_color(gray)).shape == (40, 40, 1)
    with pytest.raises(ValueError):
        sp.mean_color(noise(41, 40))


def test_the_labels_view_keeps_the_map_alive():
    labels = noise(30, 30).superpixels(count=9).labels
    import gc
    gc.collect()
    assert labels.shape == (30, 30) and labels.max() >= 0


def test_label_lookup_and_repr():
    sp = noise(20, 30).superpixels(count=6)
    assert sp.label(0, 0) == sp.labels[0, 0] and sp.label(29, 19) == sp.labels[19, 29]
    assert "30x20" in repr(sp)
    with pytest.raises(IndexError):
        sp.label(30, 0)


def labelled(rows, count=None):
    return stb.RegionMap(np.array(rows, dtype=np.int32), count)


def test_a_map_from_your_own_labels_copies_them_and_checks_them():
    rows = np.array([[0, 0, 1], [0, 2, 1]], dtype=np.int32)
    sp = stb.RegionMap(rows)
    assert (sp.width, sp.height, sp.count) == (3, 2, 3)  # the count is the largest label + 1
    assert stb.RegionMap(rows, count=5).count == 5
    rows[0, 0] = 2
    assert sp.label(0, 0) == 0  # a copy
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

    def columns(t):
        return np.flatnonzero(np.asarray(sp.borders("white", t).layer())[0, :, 3]).tolist()

    assert columns(1) == [2] and columns(2) == [2, 3] and columns(3) == [1, 2, 3] and columns(4) == [1, 2, 3, 4]
    assert (np.asarray(sp.borders("white").layer()) == np.asarray(sp.borders("white", 1).layer())).all()
    assert np.asarray(sp.borders("white", 1000).layer())[..., 3].all()  # wider than the picture
    gray = stb.Image(np.zeros((3, 6, 1), np.uint8))
    wide = np.asarray(sp.borders((255, 255, 255), width=2).draw(gray))
    assert np.flatnonzero(wide[0, :, 0]).tolist() == [2, 3]
    for bad in (0, -3):
        with pytest.raises(ValueError):
            sp.borders("white", bad)
    with pytest.raises(ValueError):
        sp.borders().draw(noise(5, 3))  # not the size of the map
        with pytest.raises(ValueError):
            sp.borders(width=bad)


def test_draw_blends_with_the_alpha_of_the_color():
    sp = labelled([[0, 1]])
    img = stb.Image(np.array([[[100, 100, 100, 77], [100, 100, 100, 200]]], np.uint8))
    assert np.asarray(sp.borders((200, 0, 50)).draw(img))[0, 0].tolist() == [200, 0, 50, 77]  # opaque: replaced, alpha kept
    assert np.asarray(sp.borders((200, 0, 50, 128)).draw(img))[0, 0].tolist() == [150, 50, 75, 77]
    assert np.asarray(sp.borders((200, 0, 50, 0)).draw(img))[0, 0].tolist() == [100, 100, 100, 77]


def test_a_borders_object_keeps_its_map_alive_and_can_be_used_twice():
    import gc
    b = labelled([[0, 0, 1, 1]]).borders((0, 0, 255), width=2)  # the map is a temporary
    gc.collect()
    layer = np.asarray(b.layer())
    assert layer[0, :, 3].tolist() == [0, 255, 255, 0] and layer[0, 1].tolist() == [0, 0, 255, 255]
    gray = stb.Image(np.full((1, 4, 1), 9, np.uint8))
    assert (np.asarray(b.draw(gray)) == np.asarray(b.draw(gray))).all()
    assert isinstance(b, stb.RegionBorders)


def test_stats_gives_size_box_and_centroid_as_the_stats_of_connected_components_do():
    sp = labelled([[0, 0, 1], [0, 2, 1]], count=4)
    st = sp.stats()  # one ComponentStat per region: area, x, y, width, height, cx, cy
    assert len(st) == 4 and all(isinstance(r, stb.ComponentStat) for r in st)
    assert (st[0].area, st[0].x, st[0].y, st[0].width, st[0].height) == (3, 0, 0, 2, 2) and (st[0].cx, st[0].cy) == pytest.approx((1 / 3, 1 / 3))
    assert tuple(st[1]) == (2, 2, 0, 1, 2, 2.0, 0.5)
    assert tuple(st[2]) == (1, 1, 1, 1, 1, 1.0, 1.0)
    assert tuple(st[3]) == (0,) * 7  # no pixel: all zeros
    big = noise(40, 30).superpixels(count=12)
    assert sum(r.area for r in big.stats()) == 40 * 30
    assert [r.area for r in big.stats()] == np.bincount(np.asarray(big.labels).ravel(), minlength=big.count).tolist()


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
    assert (np.rint(m2).astype(np.uint8)[np.asarray(sp2.labels)] == np.asarray(sp2.mean_color(rgb))).all()
    with pytest.raises(ValueError):
        sp.mean_colors(noise(2, 2))


def test_colorize_gives_every_region_its_own_color_and_takes_a_palette():
    sp = labelled([list(range(20))])
    pic = np.asarray(sp.colorize())
    assert pic.shape == (1, 20, 3)
    assert pic[0, 0].tolist() == [242, 85, 85] and pic[0, 1].tolist() == [85, 131, 242]
    assert len({tuple(c) for c in pic[0].tolist()}) == 20
    assert (np.asarray(sp.colorize()) == pic).all()
    three = labelled([[0, 1, 2]])
    mine = np.asarray(three.colorize(["#010203", (4, 5, 6)]))
    assert mine[0].tolist() == [[1, 2, 3], [4, 5, 6], [1, 2, 3]]  # region 2 goes round to palette[0]
    with pytest.raises(ValueError):
        three.colorize([])


def test_a_region_map_from_components_has_the_background_as_region_zero():
    mask = np.array([[255, 0, 0], [0, 0, 255]], np.uint8)
    pieces = stb.connected_components(stb.Image(mask[:, :, None]))  # an Image is a mask, an int32 array is a map of labels
    regions = stb.RegionMap(pieces)
    assert regions.count == pieces.count + 1 == 3
    assert np.asarray(regions.labels).tolist() == [[1, 0, 0], [0, 0, 2]]
    assert regions.label(1, 0) == 0 and regions.label(2, 1) == 2
    assert regions.stats()[0].area == 4  # the background is region 0
    assert regions.stats()[1:] == pieces.stats  # region i is the piece stats[i - 1]
    assert np.asarray(regions.borders().layer()).shape == (2, 3, 4)  # all that is done with regions works on it


# ---- Canvas.add_regions: an 8x2 picture in two halves. Left is red 100, 200, 100, 200 (mean 150), right is blue 40, 80, 40, 80
# (mean 60). The border (the pixel whose right neighbour is in another region) is the column x = 3.


def halves():
    a = np.zeros((2, 8, 3), np.uint8)
    a[:, 0:4:2, 0], a[:, 1:4:2, 0] = 100, 200
    a[:, 4:8:2, 2], a[:, 5:8:2, 2] = 40, 80
    return stb.Image(a), labelled([[0] * 4 + [1] * 4] * 2)


def test_a_canvas_draws_borders_in_the_canvas_colour_unless_told_otherwise():
    pic, regions = halves()
    c = stb.Canvas(pic)
    c.set_color("white")
    c.add_regions(regions)
    out = c.finish().numpy()
    assert out[:, 3].tolist() == [[255, 255, 255]] * 2
    assert (out[:, :3] == pic.numpy()[:, :3]).all() and (out[:, 4:] == pic.numpy()[:, 4:]).all()
    c = stb.Canvas(pic)
    item = c.add_regions(regions).borders("red", 2)
    assert isinstance(item, stb.CanvasRegions)
    out = c.finish().numpy()
    assert [out[0, x].tolist() for x in (3, 4)] == [[255, 0, 0]] * 2
    assert out[0, 2].tolist() == [100, 0, 0]


def test_a_canvas_fills_regions_with_the_mean_colour_or_a_palette():
    pic, regions = halves()
    c = stb.Canvas(pic)
    c.add_regions(regions).no_borders().fill_mean()
    out = c.finish().numpy()
    assert (out[:, :4] == [150, 0, 0]).all() and (out[:, 4:] == [0, 0, 60]).all()
    c = stb.Canvas(pic)
    c.add_regions(regions).no_borders().fill_colorize(["#010203", (4, 5, 6)])
    out = c.finish().numpy()
    assert out[1, 3].tolist() == [1, 2, 3] and out[0, 4].tolist() == [4, 5, 6]
    c = stb.Canvas(pic)
    c.add_regions(regions).no_borders().fill_colorize()
    assert (c.finish().numpy() == regions.colorize().numpy()).all()


def test_the_mean_is_of_the_picture_below_the_item_and_a_later_item_is_on_top():
    pic, regions = halves()
    c = stb.Canvas(pic)
    c.add_rect(0, 0, 8, 2).fill("white")
    c.add_regions(regions).no_borders().fill_mean()
    c.add_rect(0, 0, 2, 2).fill("red")
    out = c.finish().numpy()
    assert out[1, 5].tolist() == [255, 255, 255] and out[0, 0].tolist() == [255, 0, 0]


def test_opacity_and_no_fill_no_borders_on_a_canvas_region_item():
    pic, regions = halves()
    c = stb.Canvas(pic)
    c.add_regions(regions).fill_mean().opacity(0.0)
    assert (c.finish().numpy() == pic.numpy()).all()
    c = stb.Canvas(pic)
    c.add_regions(regions).no_borders().no_fill()
    assert (c.finish().numpy() == pic.numpy()).all()
    c = stb.Canvas(pic)
    c.add_regions(regions).no_borders().fill_mean().opacity(0.5)
    assert c.finish().numpy()[0, 0, 0] == 125  # halfway between 100 and the mean 150


def test_a_canvas_checks_what_it_is_given_for_regions():
    pic, regions = halves()
    c = stb.Canvas(pic)
    with pytest.raises(ValueError):
        c.add_regions(labelled([[0, 0], [0, 0]]))  # not the size of the picture
    item = c.add_regions(regions)
    with pytest.raises(ValueError):
        item.borders("red", 0)
    with pytest.raises(ValueError):
        item.opacity(1.5)
    with pytest.raises(ValueError):
        item.fill_colorize([])
    c.finish()
    with pytest.raises(ValueError):
        item.fill_mean()
    with pytest.raises(ValueError):
        c.add_regions(regions)
