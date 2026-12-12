"""libstb must work, and import cleanly, in an environment without numpy.

numpy is an optional extra: only `Image.numpy()`, `__array__` and `stb.imread()` need it. Each test runs in a subprocess with numpy made
unimportable (`sys.modules["numpy"] = None` makes `import numpy` raise
ImportError), so it does not matter that the rest of the test suite imports it.
"""
import subprocess
import sys
import textwrap

import pytest


def _run(body):
    code = "import sys\nsys.modules['numpy'] = None\n" + textwrap.dedent(body)
    return subprocess.run([sys.executable, "-c", code], capture_output=True, text=True)


def test_import_and_core_api_work_without_numpy():
    r = _run("""
        import libstb as stb
        raw = bytearray(range(24))
        img = stb.Image(memoryview(raw).cast("B", shape=[2, 4, 3]))   # any buffer, no numpy
        assert img.shape == (2, 4, 3)
        png = img.to_png()
        assert stb.Image.decode(png).shape == (2, 4, 3)
        assert stb.iminfo(png) == (4, 2, stb.PixelFormat.RGB, 1)
        assert img.resize(2, 1).shape == (1, 2, 3)
        assert len(img.to_jpg()) > 0
    """)
    assert r.returncode == 0, r.stderr


def test_pixels_without_numpy():
    r = _run("""
        import libstb as stb
        raw = bytearray(range(24))
        img = stb.Image(memoryview(raw).cast("B", shape=[2, 4, 3]))
        assert img.tobytes() == bytes(range(24))
        mv = memoryview(img)
        assert mv.shape == (2, 4, 3) and mv.tobytes() == bytes(range(24))
    """)
    assert r.returncode == 0, r.stderr


def test_numpy_access_raises_a_clear_import_error():
    r = _run("""
        import libstb as stb
        img = stb.Image(memoryview(bytearray(12)).cast("B", shape=[2, 2, 3]))
        for access in (lambda: img.numpy(), lambda: stb.imread(img.to_png())):
            try:
                access()
            except ImportError as e:
                assert "libstb[numpy]" in str(e), e
            else:
                raise SystemExit("expected ImportError")
    """)
    assert r.returncode == 0, r.stderr


def test_stats_of_regions_and_pieces_work_without_numpy():
    r = _run("""
        import libstb as stb
        raw = bytearray([255 if (x // 4 + y // 4) % 2 == 0 else 0 for y in range(16) for x in range(16)])
        mask = stb.Image(memoryview(raw).cast("B", shape=[16, 16, 1]))
        pieces = stb.connected_components(mask)
        assert pieces.count > 1 and len(pieces.stats) == pieces.count
        first = pieces.stats[0]
        assert isinstance(first, stb.ComponentStat) and first.area == 16 and (first.x, first.y, first.width, first.height) == (0, 0, 4, 4)
        area, x, y, width, height, cx, cy = first
        assert (area, cx, cy) == (16, 1.5, 1.5)
        regions = stb.RegionMap(pieces)
        assert len(regions.stats) == regions.count and sum(s.area for s in regions.stats) == 16 * 16
        labels = regions.labels  # a memoryview without NumPy: the same shape and values, no copy
        assert isinstance(labels, memoryview) and labels.shape == (16, 16) and labels.readonly and labels.format == 'i'
        assert labels[0, 0] == regions.region_of(0, 0) and labels[15, 15] == regions.region_of(15, 15) and labels[0, 0] != labels[0, 4]  # 0 is the background; (0, 0) is in a piece
        assert pieces.labels.shape == (16, 16) and set(pieces.labels.tolist()[0]) <= set(range(pieces.count + 1))
        means = regions.mean_colors(stb.Image(memoryview(raw).cast('B', shape=[16, 16, 1])))
        assert isinstance(means, memoryview) and means.shape == (regions.count, 1) and means.format == 'f' and means[0, 0] == 0.0 and means[1, 0] == 255.0  # the background, then the first white piece
    """)
    assert r.returncode == 0, r.stderr


def test_using_libstb_does_not_import_numpy():
    # numpy may well be installed here; the point is that libstb never pulls it in by itself.
    r = subprocess.run(
        [sys.executable, "-c",
         "import sys, libstb as stb; "
         "img = stb.Image(memoryview(bytearray(12)).cast('B', shape=[2, 2, 3])); "
         "img.to_png(); img.resize(1, 1); img.tobytes(); memoryview(img); "
         "assert 'numpy' not in sys.modules, 'libstb imported numpy eagerly'"],
        capture_output=True, text=True)
    assert r.returncode == 0, r.stderr


def test_buffer_view_is_zero_copy_and_keeps_the_image_alive():
    import gc

    np = pytest.importorskip("numpy")  # numpy is installed here on purpose: this one is about the buffer view

    import libstb as stb

    src = np.arange(24, dtype=np.uint8).reshape(2, 4, 3).copy()
    img = stb.Image(src)                        # shares src's pixels
    mv = memoryview(img)
    assert mv.shape == (2, 4, 3) and mv.format == "B" and not mv.readonly
    a = np.asarray(img)                         # numpy reads the buffer: still no copy
    assert np.shares_memory(a, src)

    opened = stb.Image.decode(stb.Image(src).to_png())
    view = memoryview(opened)
    expected = opened.tobytes()
    del opened
    gc.collect()                                # the view alone must keep the pixels alive
    assert view.tobytes() == expected


def test_imwrite_and_iminfo_work_without_numpy(tmp_path=None):
    import tempfile, os
    d = tempfile.mkdtemp()
    r = _run(f"""
        import libstb as stb
        buf = memoryview(bytearray(range(24))).cast("B", shape=[2, 4, 3])
        stb.imwrite({d!r} + "/a.png", buf)
        stb.imwrite({d!r} + "/a.jpg", stb.Image(buf), quality=50)
        assert stb.iminfo({d!r} + "/a.png") == (4, 2, stb.PixelFormat.RGB, 1)
    """)
    assert r.returncode == 0, r.stderr
