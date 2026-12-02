"""The reductions, matrix norms and comparisons of an Image, checked against numpy (numpy.linalg.norm and svd for each channel)."""
import pytest

import libstb as stb

np = pytest.importorskip("numpy")  # the tests below need numpy: without it this module is skipped


def make(shape, seed=1, high=256):
    rng = np.random.default_rng(seed)
    return rng.integers(0, high, size=shape, dtype=np.uint8)


@pytest.mark.parametrize("shape", [(5, 7, 1), (6, 4, 3), (3, 3, 4), (1, 9, 1), (9, 1, 3)])
def test_the_sums_and_extremes_are_numpys(shape):
    a = make(shape)
    img = stb.Image(a)
    assert img.sum() == int(a.sum(dtype=np.uint64))
    assert img.mean() == pytest.approx(float(a.mean(dtype=np.float64)), rel=1e-12)
    assert img.min() == int(a.min())
    assert img.max() == int(a.max())
    assert img.abs_sum() == int(a.sum(dtype=np.uint64))
    assert img.abs_max() == float(a.max())
    assert img.norm_sq() == pytest.approx(float((a.astype(np.float64) ** 2).sum()), rel=1e-12)


@pytest.mark.parametrize("shape", [(5, 7, 1), (6, 4, 3), (40, 45, 2), (50, 12, 4), (12, 50, 3)])
def test_the_matrix_norms_are_numpys_for_each_channel(shape):
    a = make(shape, seed=3)
    img = stb.Image(a)
    channels = shape[2]
    expected = {
        "norm1": [np.linalg.norm(a[:, :, k].astype(np.float64), 1) for k in range(channels)],
        "norm_inf": [np.linalg.norm(a[:, :, k].astype(np.float64), np.inf) for k in range(channels)],
        "norm_fro": [np.linalg.norm(a[:, :, k].astype(np.float64), "fro") for k in range(channels)],
        "norm2": [np.linalg.norm(a[:, :, k].astype(np.float64), 2) for k in range(channels)],
        "norm_nuc": [np.linalg.norm(a[:, :, k].astype(np.float64), "nuc") for k in range(channels)],
    }
    for name, values in expected.items():
        got = getattr(img, name)()
        got = [got] if channels == 1 else list(got)
        assert len(got) == channels
        assert got == pytest.approx(values, rel=1e-9), name


def test_the_singular_values_are_numpys_largest_first():
    a = make((13, 9, 3), seed=5)
    img = stb.Image(a)
    for k in range(3):
        expected = np.linalg.svd(a[:, :, k].astype(np.float64), compute_uv=False)
        assert img.singular_values(k) == pytest.approx(list(expected), rel=1e-9, abs=1e-9)
    assert img.singular_values() == img.singular_values(0)
    with pytest.raises(ValueError):
        img.singular_values(3)


def test_equal_allclose_and_diff_inf():
    a = make((6, 5, 3), seed=7)
    b = a.copy()
    img_a, img_b = stb.Image(a), stb.Image(b)
    assert img_a.equal(img_b)
    assert img_a.allclose(img_b)
    assert img_a.diff_inf(img_b) == 0.0
    b[2, 3, 1] = (int(b[2, 3, 1]) + 40) % 256
    img_b = stb.Image(b)
    assert not img_a.equal(img_b)
    assert img_a.diff_inf(img_b) == float(np.abs(a.astype(int) - b.astype(int)).max())
    assert not img_a.allclose(img_b)
    assert img_a.allclose(img_b, atol=255.0)
    other_shape = stb.Image(make((5, 6, 3), seed=7))
    assert not img_a.equal(other_shape)
    assert not img_a.allclose(other_shape)
    with pytest.raises(ValueError):
        img_a.diff_inf(other_shape)
