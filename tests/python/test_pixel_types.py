"""The 16 and 32-bit and float64 arrays: every function that takes a uint8 or a float32 array takes them too and keeps the dtype.
An unsigned level is read as level / max (as a float is as it is); 32 bits and float64 are computed in double, so nothing goes
through a float32. Here the results are compared with the float32 ones and with numpy; the C++ tests work out the small cases."""

import math

import pytest

np = pytest.importorskip("numpy")  # the tests below need numpy: without it this module is skipped

import libstb as stb

WIDE = [np.uint16, np.uint32, np.float64]
ALL = [np.uint8, np.uint16, np.uint32, np.float32, np.float64]

# name, arguments after the data (the tone functions per channel, so that no luma sum can move a value across a bin edge)
FUNCTIONS = [
    ("equalize", ("per_channel",)),
    ("auto_contrast", (1.0, "per_channel")),
    ("clahe", (2.0, 3, 2, "per_channel")),
    ("gamma", (1.7,)),
    ("levels", (0.1, 0.9, 1.3, 0.05, 0.95)),
    ("median_filter", (2,)),
    ("convert_color", ("rgb", "ycbcr")),
    ("pixelize", (3,)),
    ("unsharp_mask", (1.0, 1.2, 0.01)),
]
IDS = [f[0] for f in FUNCTIONS]


def unit(h, w, c, seed):
    """Random values in [0, 1) as float64."""
    return np.random.default_rng(seed).random((h, w, c))


def as_dtype(u, dtype):
    """The array of `dtype` that holds the values u in [0, 1]: levels rounded for an integer type."""
    if np.issubdtype(dtype, np.integer):
        return np.round(u * np.iinfo(dtype).max).astype(dtype)
    return u.astype(dtype)


def as_unit(a):
    """What the values of an array are, as float64 in [0, 1]."""
    if np.issubdtype(a.dtype, np.integer):
        return a.astype(np.float64) / np.iinfo(a.dtype).max
    return a.astype(np.float64)


@pytest.mark.parametrize("dtype", ALL)
@pytest.mark.parametrize("name,args", FUNCTIONS, ids=IDS)
def test_every_function_keeps_the_dtype_and_the_shape(name, args, dtype):
    arr = as_dtype(unit(15, 19, 3, seed=1), dtype)
    keep = arr.copy()
    out = getattr(stb, name)(arr, *args)
    assert isinstance(out, np.ndarray) and out.dtype == dtype and out.shape == arr.shape
    assert np.array_equal(arr, keep) and not np.shares_memory(out, arr)


# 8 and 16 bits are tone-mapped with an exact histogram of the levels, and floats with 256 bins and interpolation: for equalize
# and auto_contrast they give close but not the same values (the 8-bit ones are tested apart), so 16 bits is compared for the rest.
SAME_AS_FLOAT = [(n, a, d) for n, a in FUNCTIONS for d in (np.uint16, np.float64)
                 if not (d == np.uint16 and n in ("equalize", "auto_contrast"))]


@pytest.mark.parametrize("name,args,dtype", SAME_AS_FLOAT, ids=[f"{n}-{d.__name__}" for n, _, d in SAME_AS_FLOAT])
def test_a_wide_array_gives_what_the_float32_array_of_the_same_values_gives(name, args, dtype):
    arr = as_dtype(unit(15, 19, 3, seed=2), dtype)
    same = as_unit(arr).astype(np.float32)  # the very values the levels stand for
    got = as_unit(getattr(stb, name)(arr, *args))
    want = getattr(stb, name)(same, *args).astype(np.float64)
    assert np.abs(got - want).max() <= (1.5 / 65535 + 1e-5 if dtype == np.uint16 else 1e-5)


def test_equalize_of_16_bits_and_of_float32_spread_the_values_alike():
    arr = as_dtype(unit(30, 30, 1, seed=11) ** 3, np.uint16)  # a skewed histogram
    got = as_unit(stb.equalize(arr, "per_channel"))
    want = stb.equalize(as_unit(arr).astype(np.float32), "per_channel").astype(np.float64)
    assert np.corrcoef(got.ravel(), want.ravel())[0, 1] > 0.99  # the same order, nearly the same values
    for spread in (got, want):  # and both are really equalized: a skewed picture came out spread over 0 to 1
        assert spread.max() > 0.9 and abs(spread.mean() - 0.5) < 0.1


def test_32_bit_levels_a_float32_would_merge_pass_gamma_and_levels_unchanged():
    arr = np.array([[[4000000000], [4000000001], [4000000002], [4294967295], [1]]], dtype=np.uint32)
    assert np.array_equal(stb.gamma(arr, 1.0), arr)
    assert np.array_equal(stb.levels(arr, 0.0, 1.0, 1.0, 0.0, 1.0), arr)
    spread = np.array([[[4000000000], [4000000004], [4000000008]]], dtype=np.uint32)
    want = np.sqrt(spread.astype(np.float64) / 4294967295.0) * 4294967295.0
    assert np.abs(stb.gamma(spread, 2.0).astype(np.float64) - want).max() <= 1.0


@pytest.mark.parametrize("name", ["gamma", "equalize"])
def test_the_inplace_forms_change_a_wide_array_and_give_it_back(name):
    args = (2.0,) if name == "gamma" else ("per_channel",)
    arr = as_dtype(unit(12, 14, 3, seed=3), np.uint16)
    want = getattr(stb, name)(arr, *args)
    out = getattr(stb, name + "_inplace")(arr, *args)
    assert out is arr and np.array_equal(arr, want)


# ---- metrics

@pytest.mark.parametrize("dtype", [np.uint16, np.uint32])
def test_metrics_of_unsigned_arrays_are_in_levels_of_the_type(dtype):
    top = np.iinfo(dtype).max
    a = as_dtype(unit(14, 13, 3, seed=4), dtype)
    b = as_dtype(unit(14, 13, 3, seed=5), dtype)
    d = a.astype(np.int64) - b.astype(np.int64)
    assert stb.mae(a, b) == pytest.approx(np.abs(d).mean(), rel=1e-12)
    assert stb.mse(a, b) == pytest.approx((d.astype(np.float64) ** 2).mean(), rel=1e-12)
    assert stb.psnr(a, b) == pytest.approx(10 * math.log10(float(top) ** 2 / stb.mse(a, b)), rel=1e-12)
    assert stb.psnr(a, a) == math.inf


def test_metrics_of_float64_arrays_are_in_value_units_and_see_what_float32_cannot():
    a = unit(12, 12, 1, seed=6)
    b = a.copy()
    b[0, 0, 0] += 1e-12
    assert stb.mae(a, b) == pytest.approx(1e-12 / a.size, rel=1e-3)
    assert stb.mae(a.astype(np.float32), b.astype(np.float32)) == 0.0
    assert stb.mse(a, a) == 0.0


def test_32_bit_arrays_one_level_apart_are_one_level_apart():
    a = np.full((12, 12, 1), 4000000000, dtype=np.uint32)
    assert stb.mae(a, a + np.uint32(1)) == 1.0


@pytest.mark.parametrize("dtype,map_dtype", [(np.uint8, np.float32), (np.uint16, np.float32), (np.uint32, np.float64),
                                             (np.float32, np.float32), (np.float64, np.float64)])
def test_ssim_is_one_for_equal_arrays_and_the_map_has_the_compute_dtype(dtype, map_dtype):
    a = as_dtype(unit(20, 18, 1, seed=7), dtype)
    b = as_dtype(unit(20, 18, 1, seed=8), dtype)
    assert stb.ssim(a, a) == pytest.approx(1.0, abs=1e-6)
    assert stb.ssim(a, b) < 0.5
    m = stb.ssim_map(a, b)
    assert m.dtype == map_dtype and m.shape == (10, 8, 1)
    assert float(m.mean()) == pytest.approx(stb.ssim(a, b), abs=1e-5)


# ---- gradients, canny

def test_sobel_and_canny_read_wide_arrays_like_the_float32_ones():
    arr = as_dtype(unit(20, 22, 1, seed=9), np.uint16)
    same = as_unit(arr).astype(np.float32)
    dx, dy = stb.sobel(arr)
    fx, fy = stb.sobel(same)
    assert dx.dtype == np.float32 and np.abs(dx - fx).max() <= 1e-4 and np.abs(dy - fy).max() <= 1e-4
    edges = stb.canny(arr)
    assert edges.dtype == np.uint8 and edges.shape == arr.shape
    assert np.array_equal(edges, stb.canny(same))


# ---- nothing is converted silently

def test_two_arrays_of_different_dtypes_and_unsupported_dtypes_are_refused():
    a16 = as_dtype(unit(12, 12, 1, seed=10), np.uint16)
    with pytest.raises(TypeError):
        stb.mae(a16, a16.astype(np.uint32))
    with pytest.raises(TypeError):
        stb.mae(a16, a16.astype(np.float64))
    for bad in (a16.astype(np.int16), a16.astype(np.int32), a16.astype(np.uint64), a16.astype(np.float16)):
        with pytest.raises(TypeError):
            stb.equalize(bad)
