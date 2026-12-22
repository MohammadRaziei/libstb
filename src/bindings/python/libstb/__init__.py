"""libstb: Python bindings for the stb single-header libraries.

No system dependencies: `pip install libstb` is all you need.

    img = libstb.Image.open("photo.png")   # object API
    img.write("photo.jpg")                  # format from the extension
    img.write_jpg("photo.jpg", quality=80) # or pick the format and its settings
    small = img.resize(320, 240)
    libstb.Font.open("font.ttf").render("Hi", 32).bitmap.write("hi.png")
    pixels = libstb.imread("photo.png")    # or: just the ndarray
    libstb.imwrite("out.jpg", pixels, quality=80)
"""

import os as _os

# The C++ SDK (headers, the native core and its CMake package) is an install prefix inside the
# package, libstb/sdk/. The core is a shared library in libstb/sdk/lib (libstb.so, libstb.dylib:
# found through the extension's rpath). Windows has no rpath and does not search PATH for the DLLs
# of an extension module, so the directory is added by hand, before the first import of the
# extension below. os.add_dll_directory exists only there: asking for the function, not the
# platform, is the check.
_sdk_dir = _os.path.join(_os.path.dirname(__file__), "sdk")
_lib_dir = _os.path.join(_sdk_dir, "lib")
if hasattr(_os, "add_dll_directory") and _os.path.isdir(_lib_dir):  # pragma: no cover (Windows only)
    _dll_directory = _os.add_dll_directory(_lib_dir)  # kept: it stays registered for the process

try:
    # Version is derived from include/stb.h at build time - never
    # hardcoded here, so it cannot drift from the real release.
    from importlib.metadata import version as _pkg_version

    __version__ = _pkg_version("libstb")
except Exception:  # pragma: no cover
    __version__ = "0.0.0+unknown"

from .image import DEFAULT_MAX_BYTES, Image, ImageInfo, PixelFormat
from .font import (Atlas, AtlasGlyph, DesignMetrics, Font, FontAxis, FontCacheSettings, FontEmbedding, FontFaceInfo, FontMetrics, FontSubset, Glyph, GlyphMetrics, RenderedText,
                   ShapedGlyph, SystemFont, TextSize, estimate_metrics, estimate_text)
from .compress import DEFAULT_ZLIB_LEVEL, DEFAULT_ZLIB_MAX_BYTES, zlib_compress, zlib_decompress
from .libstb_py import (Align, BlendMode, PremultipliedImage, CompositeOp, Canvas, CanvasImage, CanvasOutline, CanvasRegions, CanvasShape, CanvasText, DecodeError, EncodeError,
                        Error, LimitError, Loader, Matrix, Outline, Resizer)
from .libstb_py import Color, InvalidColorError
from .libstb_py import _SimdContext, _ThreadsContext, set_simd, simd_backends, simd_name
from .libstb_py import logging_bridge, set_threads, thread_count
from .libstb_py import (EdgeMode, RegionEdge, RegionMap, RegionStyle, SuperpixelMethod, box_blur, convolve, gaussian_blur, gaussian_kernel, magnitude, sobel,
                        superpixels, cast)
from .libstb_py import (Homography, InterpolationMethod, warp_affine, warp_perspective)
from .libstb_py import (
    equalize_inplace, auto_contrast_inplace, match_histogram_inplace, clahe_inplace, gamma_inplace, levels_inplace, convert_color_inplace, pixelize_inplace,
    unsharp_mask_inplace, erode_inplace, dilate_inplace, morph_open_inplace, morph_close_inplace, morph_gradient_inplace, top_hat_inplace, black_hat_inplace,
)
from .libstb_py import (ToneMode, apply_lut, auto_contrast, clahe, equalize, gamma, gamma_lut, histogram, levels, levels_lut, match_histogram)
from .libstb_py import (ColorSpace, bilateral_filter, bm3d, convert_color, guided_filter, mae, median_filter, mse, pixelize, psnr, ssim, ssim_map, unsharp_mask)
from .libstb_py import (AdaptiveMethod, ComponentStat, Components, Connectivity, MorphShape, adaptive_threshold, black_hat, canny, connected_components,
                        dilate, erode, morph_close, morph_gradient, morph_open, otsu_threshold, scharr, structuring_element,
                        threshold, top_hat)


def simd(name):
    """Use one SIMD backend for the calling thread inside a `with` block:

        with libstb.simd("scalar"):
            out = img.convert("gray")  # runs the scalar kernels, on this thread only

    Unlike set_simd (the whole process), other threads are not affected and the previous
    backend comes back on exit; blocks nest. `name` is one of simd_backends() or "auto"
    (the best one); ValueError for anything else. Enter and leave the block on the same
    thread.
    """
    return _SimdContext(name)


def threads(n):
    """Allow at most `n` threads for the calling thread inside a `with` block:

        with libstb.threads(1):
            small = img.resize(800, 600)  # on this thread alone, whatever the process setting

    n == 0 is automatic, 1 never uses another thread. A ceiling, not a demand: a call with
    little work never starts a thread. Unlike set_threads (the whole process), other threads
    are not affected and the previous ceiling comes back on exit; blocks nest. ValueError
    for a negative n. Enter and leave the block on the same thread.
    """
    return _ThreadsContext(n)


def _is_bytes_like(source):
    return isinstance(source, (bytes, bytearray, memoryview))


def iminfo(source):
    """Shortcut for ImageInfo.read_file(path) / ImageInfo.read_bytes(data), by the type of `source`:
    (width, height, format, orientation), header only."""
    return ImageInfo.read_bytes(source) if _is_bytes_like(source) else ImageInfo.read_file(source)


def imread(source, *, format=None, flip=False, max_bytes=DEFAULT_MAX_BYTES, exif_orient=False):
    """Decode an image file (path) or encoded bytes straight to a uint8 ndarray
    of shape (height, width, channels). Needs numpy; use Image.open without it.

    Same settings as Image.open: format (None keeps the file's), flip, max_bytes, exif_orient
    (apply the EXIF orientation). `source` is a path (Image.open) or bytes-like (Image.decode).
    """
    load = Image.decode if _is_bytes_like(source) else Image.open
    return load(source, format=format, flip=flip, max_bytes=max_bytes, exif_orient=exif_orient).numpy()


def imresize(array, width, height, resizer=None):
    """Resize a uint8 array of shape (H, W) or (H, W, 1..4) (or an Image) to `width` x `height`
    and return a new ndarray, for code that works on arrays and never touches Image.

    `resizer` is whatever Image.resize takes: None (the default Resizer), a Resizer, a
    Resizer.Filter or a filter name such as "box" or "mitchell". The result has the input's
    number of dimensions: (height, width) for a 2-D array, (height, width, channels) else.
    Needs numpy.
    """
    out = (array if isinstance(array, Image) else Image(array)).resize(width, height, resizer).numpy()
    return out[..., 0] if getattr(array, "ndim", None) == 2 else out


# extension -> (Image method, the options that format understands)
_WRITERS = {
    ".png": ("write_png", ("compression",)),
    ".jpg": ("write_jpg", ("quality",)),
    ".jpeg": ("write_jpg", ("quality",)),
    ".bmp": ("write_bmp", ()),
    ".tga": ("write_tga", ("rle",)),
}


def imwrite(path, image, *, quality=None, compression=None, rle=None):
    """Write an Image, or a uint8 array of shape (H, W) / (H, W, 1..4), to `path`.

    The format comes from the extension (.png .jpg .jpeg .bmp .tga, case-insensitive).
    Options apply to the format that has them and are a ValueError for the others:
    quality (jpg, 1..100), compression (png, 1..9), rle (tga, bool).
    """
    img = image if isinstance(image, Image) else Image(image)
    ext = _os.path.splitext(_os.fspath(path))[1].lower()
    if ext not in _WRITERS:
        raise ValueError(f"unsupported extension {ext!r}: use one of {', '.join(_WRITERS)}")
    method, allowed = _WRITERS[ext]
    given = {k: v for k, v in (("quality", quality), ("compression", compression), ("rle", rle))
             if v is not None}
    bad = [k for k in given if k not in allowed]
    if bad:
        raise ValueError(
            f"{bad[0]} is not an option for {ext} files"
            + (f" (it takes: {', '.join(allowed)})" if allowed else " (it takes no options)")
        )
    getattr(img, method)(path, **given)


def get_sdk_dir():
    """Root of the C++ SDK shipped in the package: an install prefix with include/ and lib/ in it.

    It can be used as CMAKE_PREFIX_PATH for find_package(libstb CONFIG).
    """
    return _sdk_dir


def get_include_dir():
    """Directory containing stb.h and stb/*.hpp (<sdk>/include)."""
    return _os.path.join(_sdk_dir, "include")


def get_lib_dir():
    """Directory containing the shared C++ library: libstb.so, libstb.dylib or stb.dll (<sdk>/lib)."""
    return _lib_dir


def get_cmake_dir():
    """Directory containing libstbConfig.cmake, for find_package(libstb CONFIG) (<sdk>/lib/cmake/libstb)."""
    return _os.path.join(_lib_dir, "cmake", "libstb")


__all__ = [
    "equalize_inplace", "auto_contrast_inplace", "match_histogram_inplace", "clahe_inplace", "gamma_inplace", "levels_inplace", "convert_color_inplace", "pixelize_inplace",
    "unsharp_mask_inplace", "erode_inplace", "dilate_inplace", "morph_open_inplace", "morph_close_inplace", "morph_gradient_inplace", "top_hat_inplace", "black_hat_inplace",
    "Image", "Loader", "PremultipliedImage", "ImageInfo", "PixelFormat", "DEFAULT_MAX_BYTES", "imread", "imwrite", "iminfo", "simd_name", "simd_backends", "set_simd", "simd", "thread_count", "set_threads", "threads", "logging_bridge", "imresize",
    "Resizer", "Color", "InvalidColorError",
    "EdgeMode", "SuperpixelMethod", "RegionMap", "RegionStyle", "RegionEdge", "gaussian_blur", "box_blur", "convolve", "gaussian_kernel", "sobel", "magnitude", "superpixels", "to_f32", "to_8u",
    "ToneMode", "histogram", "equalize", "auto_contrast", "clahe", "match_histogram", "gamma", "levels", "gamma_lut", "levels_lut", "apply_lut",
    "ColorSpace", "convert_color", "AdaptiveMethod", "ComponentStat", "Components", "Connectivity", "MorphShape", "adaptive_threshold",
    "black_hat", "canny", "connected_components", "dilate", "erode", "morph_close", "morph_gradient", "morph_open",
    "otsu_threshold", "scharr", "structuring_element", "threshold", "top_hat", "median_filter", "bilateral_filter", "bm3d", "guided_filter", "Homography", "InterpolationMethod", "warp_affine", "warp_perspective", "unsharp_mask", "pixelize", "mae", "mse", "psnr", "ssim", "ssim_map",
    "Font", "Canvas", "CanvasText", "CanvasShape", "CanvasImage", "CanvasOutline", "CanvasRegions", "Outline", "Matrix", "BlendMode", "CompositeOp", "Align", "FontMetrics", "FontAxis", "FontCacheSettings", "FontEmbedding", "FontSubset", "FontFaceInfo", "SystemFont", "Glyph", "GlyphMetrics", "DesignMetrics", "ShapedGlyph", "TextSize", "RenderedText", "Atlas", "AtlasGlyph",
    "estimate_text", "estimate_metrics",
    "zlib_compress", "zlib_decompress", "DEFAULT_ZLIB_LEVEL", "DEFAULT_ZLIB_MAX_BYTES",
    "Error", "DecodeError", "EncodeError", "LimitError",
    "get_sdk_dir", "get_include_dir", "get_lib_dir", "get_cmake_dir",
]
