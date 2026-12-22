# Changelog

All notable changes to libstb are listed here, newest first. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/). Dates are commit dates.

This file was generated from the git history (61 commits, tags `v0.3.0`, `v0.4.0`, `v0.5.0`, `v0.6.0`, `v0.7.0`); 0.8.0 was written by hand from the 26 commits after `v0.7.0`.

## [Unreleased]

### Added
- **`stb::bm3d(src, sigma)` (Python `bm3d`): BM3D denoising, the fast profile** (the hard-threshold stage: 8 x 8 blocks matched in a 25 x 25 window around every fourth block, stacks of up to 16, DCT and Haar, weighted aggregation with a Kaiser window). Gray, gray + alpha, RGB and RGBA (blocks matched on an orthonormal opponent-space luma, the same stacks for every channel), every pixel type, `sigma` in units of the full range. Parallel, with the same result on every number of threads. New header `<stb/denoise.hpp>`.
- **`font::with_fallback()` (Python `Font.with_fallback`): a font that draws each character with the first font of a chain that has a glyph for it** (Persian with Latin, CJK, emoji...). It is an ordinary `font`, so `measure`, `wrap`, `render`, `draw_text` and the canvas use the fallbacks; spaces, digits, marks and joiners stay with the font before them, each run is shaped by its own font, and the runs are put in bidirectional order. Text the first font covers is laid out exactly as before; `shape()`, `outline()` and the other per-glyph calls use the first font only.
- **Line wrapping: `font::wrap()`, a `max_width` argument of `font::measure()`, and `max_width()` / `line_spacing()` on a canvas text** (Python `Font.wrap`, `Font.measure`, `CanvasText`). Lines break at spaces only, so joined letters are never cut.
- **Changed: `draw_text()` and canvas text now wrap by default at the edge of the image** instead of clipping there; `wrap=False` / `.wrap(false)` restores the old behaviour.
- **`<stb/interop/eigen.hpp>`: `from_eigen()` / `to_eigen()` copy and `wrap_eigen()` / `view_eigen()` share the pixels of gray images** (ADR-0007). Optional header.
- **`<stb/interop/opencv.hpp>`: `from_mat()` / `to_mat()` copy between `cv::Mat` and `stb::image` and swap red and blue; `wrap_mat()` / `view_mat()` share the pixels without swapping** (ADR-0007). Optional header, needs only `opencv_core`.
- **`image8u::permute()`, `permute_channels()`, `swap_red_blue()`, `from_pixels()` and `copy_to()`: the core of the bridges to other libraries** (ADR-0007, which also fixes the rules the bridges follow). `permute({2, 1, 0})` gives a new image whose channel k is channel `order[k]` (BGR, ARGB, gray to RGB, drop the alpha...), `swap_red_blue()` is the common case (RGB <-> BGR, RGBA <-> BGRA), and `permute_channels()` does it on raw buffers with strides, in place when `dst == src`, on every SIMD backend with the same bytes (about 3 to 4 times a plain loop on AVX2, 4 -> 3 channels with a byte shuffle). `image8u::from_pixels(width, height, format, data, stride)` copies memory whose rows are `stride` bytes apart (a padded row, a DIB, a `cv::Mat` that is not continuous) and `copy_to(dst, stride)` writes the pixels back that way, leaving the bytes between the rows alone. C++ only for now.

## [0.12.3] - 2026-12-13

### Added
- **`<stb/nanobind/logging.hpp>`: `stb::nanobind::logging_bridge(enabled, name)`, the bridge from `stb::logging` to Python's `logging`, for a Python extension built on libstb.** It is the code `libstb.logging_bridge` had in its own module, now part of the installed SDK (as `stb/nanobind/path.hpp` is), with the same name and arguments, and `libstb.logging_bridge` is a call of it. A library bridges its own tree from its own module (`stb::nanobind::logging_bridge(true, "novasvg")` at module initialization): the records of a logger are in the registry of the libstb the extension is linked with, and a handler is only seen there. `libstb.logging_bridge(True, "novasvg")` could not do that on musllinux, where `libstb_py` has its own static copy of the core (so it listened to a registry no other module logs to).
- **`stb::path` converts implicitly from a `std::filesystem::path`** (amends ADR-0005), so `image::open(fs_path)` and `img.write(fs_path)` need no `.string()`. It is a constructor template for any type with `generic_u8string()`, so libstb still includes no `<filesystem>`; the name goes in as UTF-8 with `/` (`generic_u8string()`, not `string()`, which loses a non-ASCII name on Windows).

### Changed
- **`libstb.logging_bridge` is for the tree of the libstb module.** Its docstring no longer sends a library to call it for its own tree.

## [0.12.2] - 2026-12-13

### Added
- **`region_map` tells which regions touch: `neighbors(r)` and `adjacency()`.** Two regions touch when a pixel of one has a pixel of the other at its right or below it (the sides the borders are drawn on, so regions that only meet at a corner do not). `neighbors(r)` is the sorted list of the regions that touch `r` (`out_of_range` unless `0 <= r < count()`), and `adjacency()` every pair that touches once, as a `region_edge` (`a < b`, and `length`, the number of pairs of side-by-side pixels along their common border), by `(a, b)`: the graph of the regions. Both are found once, when the map is made, and are references (a copy on a temporary map). Python: `RegionMap.neighbors(r)` (a list of ints, `IndexError` out of range) and `RegionMap.adjacency` (a list of `RegionEdge`, which unpacks like a tuple `(a, b, length)`). `item.regions(regions.neighbors(r))` draws them. The superpixels example and its page have a step for them.
- **Python: the named colours of `libstb.Color` are read-only class attributes, `Color.red`, not `Color.red()`.** All 20 (`black` to `transparent`); each read builds a new `Color`, so changing one (`Color.red.r = 0`) never changes what `Color.red` is. The tests of the Python API now pass `Color(gray)` where they passed a bare int, which is not a colour.
- **A canvas item for regions can style one region, or a few, on its own.** `item.region(r)` (and `item.regions(list)`) gives a style with `fill(color)` and `borders(width, color)` (the lines around the region: every edge that has it on a side), which goes on with itself and moves to other regions with `region()` / `regions()`; `item.fill_region(r, color)` is the shorthand of `region(r).fill(color)` that gives the item back (`fill_mean().fill_region(4, color)`). In Python the style is a `RegionStyle` and keeps its item alive. The order of drawing is the fill of every region, the fills of single regions, the borders, the borders of single regions, each in the order they were asked for; `no_fill()` and `no_borders()` undo the single ones too, and a region out of range throws `out_of_range` (`IndexError`). The superpixels example highlights the largest region.

### Changed
- **The Superpixels page of the docs is a tutorial, and its example is the tour it follows.** It goes step by step (open the picture, cut it, draw the borders and change their color and width, fill the regions, look at one region, change the method, `compactness` and `count`), with the code in both languages, the text the program prints and the picture it writes for every step, and ends with a table of pictures that compares the four methods. `examples/superpixels` writes about thirty pictures and prints one line for each number the page quotes; `Grid` can hold pictures in its cells (`![what it shows](img/examples/topic/name.png)`); and a test checks that every line of code, every printed output and every number of the table of the page is really in the example.
- **A `region_map` is drawn on a canvas and nowhere else.** `canvas.add_regions(map)` (Python `Canvas.add_regions`) already drew the borders, the mean colors and a color for every region; it is now the only way, so the same things are no longer on the map itself. Removed from `region_map`: `borders()` and the `region_borders` builder it returned (Python `RegionMap.borders` and `RegionBorders`: `draw(src)` and `layer()`), `mean_color(src)` and `colorize()` / `colorize(palette)`. What is left on the map is data: `count`, `label`, `labels`, `copy`, `stats`, `mask` and `mean_colors`. To move over: `map.borders().color(c).width(n).draw(img)` is `canvas cv(img); cv.add_regions(map).borders(n, c); cv.finish()` (Python `cv = stb.Canvas(img); cv.add_regions(map).borders(n, c); cv.finish()`), `map.mean_color(img)` is `.fill_mean()` on the item and `map.colorize(palette)` is `.fill_colorize(palette)`. The line of `borders` is the same (red and one pixel wide at first; the alpha of the color blends it in), except that the alpha channel of the picture is no longer kept apart from the color: the border is blended into the picture like any other canvas item. The superpixels example and the Regions page of the docs draw with a canvas.
- **Python: `RegionMap.stats` is a property, like `Components.stats`, and `labels` and `mean_colors` no longer need NumPy.** `regions.stats()` is `regions.stats` (a list of `ComponentStat`; a new list at every access, so keep it in a variable). In C++ `region_map::stats()` finds the statistics once, when the map is made, and gives a const reference (a copy on a temporary map). `RegionMap.labels`, `Components.labels` and `RegionMap.mean_colors` give a NumPy array if NumPy is installed, as before, and a read-only `memoryview` (same shape, format `i` or `f`, no copy) if it is not, so `labels[y, x]`, `.shape` and `.tolist()` work without it and `np.asarray(...)` takes either.
- **A canvas item for regions starts with no borders and no fill, and `borders` takes the width first, like `stroke`.** `add_regions(map)` draws nothing until `borders(...)` or a `fill_*` is called, as the shape and outline items start without a stroke; before, it started with the borders in the canvas color, one pixel wide, so `add_regions(map).fill_mean()` needed `.no_borders()` to show the mosaic alone. `borders(width = 1, color = the canvas color)` has the same shape as `stroke(width, color)` of the shapes; it was `borders(color, width = 1)`, so `borders("red", 3)` is now `borders(3, "red")`; the old order is an error in Python (`TypeError`), not a gray level. `borders("red")`, with only a color, is still the one pixel line, and `borders(3)`, with only a width, takes the canvas color; in Python the first argument is the width when it is an int and the color otherwise, and a number is never a color for `borders` (`TypeError`, not even a gray level), so that it cannot be taken for the width.
- **`region_map::label(x, y)` is now `region_of(x, y)`** (Python `RegionMap.label` is `RegionMap.region_of`): it gives the region of a pixel, and `label` did not say that, next to `count`, `mask(region)` and `stats()`. `labels` (the label of every pixel) is unchanged.

## [0.12.1] - 2026-12-11

### Added
- **The nanobind caster for `stb::path` is part of the installed SDK: `#include <stb/nanobind/path.hpp>`.** A Python binding built on libstb (novasvg) includes it and does not keep a copy of it, so a fix to the caster reaches every binding with the next libstb. It takes a `str`, `bytes` or `os.PathLike` and gives a `pathlib.Path`, as the bindings of libstb do; the including project provides nanobind's headers. It was `src/bindings/python/path_caster.hpp`, which was not installed.
- **`region_map`: a map of regions that is not tied to superpixels, with borders of any width and a description of every region.** `superpixel(...).run()` gives a `region_map` (`stb/region_map.hpp`, Python `RegionMap`): a label for every pixel and the number of regions, which you can also build from any array of labels (`region_map(labels, count)`, `RegionMap(labels, count=None)` from an `int32` array of shape `(H, W)`, copied). The older names `superpixel_map` and `SuperpixelMap` are gone: use `region_map` and `RegionMap`. It has a page of its own in the docs (Regions). A map can also be made from the pieces of `connected_components`: `region_map(components)`, `RegionMap(components)` (region 0 is the background). `canvas.add_regions(map)` (Python `Canvas.add_regions`, a `CanvasRegions`) draws a map on a canvas: `borders(color, width)`, `no_borders()`, `fill_mean()`, `fill_colorize(palette)`, `no_fill()`, `blend`, `composite` and `opacity`; the item is drawn in order with the texts, shapes and images, and the canvas keeps its own copy of the map. Everything that is done with regions is on it: `label`, `count`, `labels`, `copy`, `mean_color`, and what is new: `borders()` returns a builder, `region_borders` (the same shape as `superpixel`: `color(c)` and `width(pixels)` chain in any order, `draw(src)` and `layer()` do the work; `width < 1` throws at the call that gives it, and a temporary map is refused at compile time). It replaces `boundaries(color)` and `overlay(src, color)`, which are removed: `sp.overlay(img, c)` is now `sp.borders().color(c).draw(img)` and `sp.boundaries(c)` is `sp.borders().color(c).layer()`. The default is the line that was always drawn, red and one pixel wide (a pixel whose right or lower neighbour is in another region); a larger `width` is that line grown by a disk of that diameter, so it is centred on the edge and has round ends. `draw` also blends the border with the alpha of the color now (255, the default, replaces the pixel as before; the alpha of the image is kept). Also new: `stats()` (the `component_stat` of every region, the same description as the pieces of `connected_components`: area, bounding box and centroid, in one pass), `mask(region)` (a gray image, 255 inside the region; `out_of_range` for a bad number), `mean_colors(src)` (the unrounded mean of every region as a `mat32f` `count` pixels wide, where `mean_color` gives the picture) and `colorize()` / `colorize(palette)` (an RGB image with a color for every region: by default the golden angle round the hue circle, so close labels differ and the picture is always the same; with a palette, region `r` gets `palette[r % size]`). Python: `borders(color=None, width=1)` returns a `RegionBorders` with `draw(src)` and `layer()`, `stats()` (a list of `ComponentStat`, the same as the `stats` of `connected_components`: `area`, `x`, `y`, `width`, `height`, `cx`, `cy`, no NumPy needed), `mask`, `mean_colors` (a float32 array `(count, channels)`) and `colorize(palette=None)`. The superpixels example shows them and its docs page has a section on borders.
- **`stb::str_cat`, `stb::str_cat_to` and `stb::print` join pieces into text, with no format string** (ADR-0006, copied from httpp's ADR-0118). `str_cat("took ", ms, " ms, ok=", ok)` returns a `std::string`, `str_cat_to(out, ...)` appends to one, and `print(...)` writes the pieces and one newline to stdout with a single `fwrite`. Strings, `char`, `bool` (`true` or `false`), integers, floating point (the shortest `%g` text that reads back as the same value), `nullptr` and anything with an `operator<<` are accepted; wide characters and types with no conversion do not compile. `#define STB_NO_PRINT` before the include leaves `print` out, for a program with its own `print` or `std::print`. Header only (`stb/str_cat.hpp`, in `stb.h`); no Python binding.

### Changed
- **Python `stats` no longer needs NumPy: `Components.stats` and `RegionMap.stats()` give a list of `ComponentStat`** (`area`, `x`, `y`, `width`, `height`, `cx`, `cy`; the same struct as `stb::component_stat`, and it unpacks like a tuple of those seven values) instead of a float64 array `(count, 7)`. `stats[i]` replaces `stats[i, k]`: `[s.area for s in pieces.stats]` replaces `pieces.stats[:, 0]`.
- **The C++ examples and the README snippets use `stb::print` instead of `std::cout`.** A number that was shown with `std::fixed` and `std::setprecision` is made with `stb::sformat` and passed to `print`.

## [0.12.0] - 2026-12-08

### Added
- **`path::symlink_to(target)` makes a symbolic link** (pathlib's `symlink_to`). A relative target is relative to the folder of the link, as on disk; it is `false` when the link cannot be made (it exists, its folder does not, or on Windows there is no privilege nor developer mode). On Windows it asks for a folder link or a file link by what the target is, writes the target with `\`, which Windows needs to follow it, and allows a link without administrator rights.
- **`font::system_fonts()` keeps what it learned from the font files, so that the next run of a program does not read them all again.** For every font file it writes, to a file of its own (`fonts.index` in the user's cache folder: `$XDG_CACHE_HOME` or `~/.cache` plus `libstb` on Linux, `~/Library/Caches/libstb` on macOS, `%LOCALAPPDATA%\libstb\cache` on Windows), the faces in it and the size and modification time the file had; a later run reads again only the files that are new or changed and asks the others for their size and time, one `stat` each. The index is written with `path::write_text_atomic`, so another process reads the old index or the new one; a damaged index, or one of another version of libstb, is ignored and written again; and a cache that cannot be read or written is never an error. Only the form without folders uses it. The setting is one for the whole process, in the way `set_threads` is: `font_cache_settings {enabled, directory}`, `font::cache_settings()`, `font::set_cache_settings()`, `font::cache_file()`, `font::clear_cache()`; Python `Font.cache_settings()`, `Font.set_cache(enabled=, directory=)`, `Font.cache_file()`, `Font.clear_cache()`, `FontCacheSettings`. On 1,500 font files: 22 ms without it and 12 ms with it on a warm disk; the saving is larger on a cold one, where it does not read the files at all.

### Fixed
- **On Windows, `path::lstat()` sees links and `path::stat()` follows them.** Both were the same call, which describes a link itself and never set `link`, so a link to a font file was listed as a second font by `font::system_fonts()` (under its own name, not the real path of the file). `lstat()` now reports a symbolic link or a junction as `kind::other` with `link = true`, as on POSIX; `stat()` opens a link to learn what it points to, and a link to nothing is `kind::missing`. Other reparse points (a cloud placeholder, a deduplicated file) are files and folders like the rest.
- **On Windows, `path::rename()` replaces a file that others have open.** It renames with POSIX semantics (`FileRenameInfoEx`, Windows 10 1809 and later, NTFS): the target is replaced at once, as `rename(2)` does, where `MoveFileEx` left the old file "delete pending" and failed with `ACCESS_DENIED` while another thread had it open. That is what `write_text_atomic` needs when a reader and a writer meet. Where it is not available (an older Windows, FAT, a share) it falls back to `MoveFileEx`, retried for about a second on a sharing violation.
- **The Python build works with nanobind 2.x** (the wheels for Python 3.9 get it): the `stb::path` caster used `import_cache`, which only nanobind 3 has. The requirement is `nanobind>=2.11.0`.

### Changed
- **The public API takes `stb::path` instead of `std::filesystem::path`** (ADR-0005). `stb::path` is httpp's pathlib-shaped path: UTF-8 text, `/` on every platform, `name`, `stem`, `suffix`, `parent`, `exists`, `mkdirs`, `iterdir`, `glob`, `read_text`, `rmtree` and `stb::path::temp_dir()`. A `std::string` or `const char*` converts to it; there is no constructor from `std::filesystem::path`, so a caller that has one writes `.string()`. libstb includes no `<filesystem>` any more. Python is unchanged: it takes `str`, `bytes` or `os.PathLike` and returns `pathlib.Path`.
- **`font::system_fonts` is faster, for the first text of a program.** novasvg reads the installed fonts when it first draws text, and on a machine with a few thousand font files that was more than the rendering of a whole diagram (about 0.2 s, most of it system calls). The files are scanned on as many threads as `stb::thread_count()` and the size of the job allow, and put together in the order of the sorted paths. And the real path of a font file is now the real path of its folder (found once per folder) and its name, where it was resolved link by link for every file: `readlink` calls went from four per file to none, and all system calls of the walk from eleven per file to five (a file that is itself a link is resolved as before). The list, the paths and the order are the same as before (compared with the previous release on trees with links to files and to folders); the first scan of 1,500 font files took 21 ms and now takes 12 ms on one core.
- **`font::system_fonts` scans the font files on several threads.** It mapped and read the files of every system font folder one after the other; the files are independent, so they are now scanned on as many threads as `stb::thread_count()` and the size of the job allow (a few files stay on one thread), and put together in the order of the sorted paths, so the list is the same as before. It is the cost that a program pays at its first text: novasvg reads the installed fonts then, and on a machine with a few thousand font files that was more than the rendering of a whole diagram. A test compares the list of one thread with the list of eight.

## [0.11.2] - 2026-12-05

### Fixed
- **`try_base64_decode` (and `base64_decode`) is twice as fast.** It wrote every byte with `push_back` and went back through the "clean group" test for each four characters; it now writes through a pointer into a buffer of the right size and runs through all clean groups of four in a row. Same results on every input (a fuzz of 300,000 inputs against the old decoder, white space and padding included), and a new test for the places where a long clean run ends. It showed in novasvg, which decodes the `@font-face` of an SVG with it: loading an SVG with a 548 KB embedded font went from 3.65 ms to 1.92 ms.

### Added
- **Python: every function that took a uint8 or a float32 array takes `uint16`, `uint32` and `float64` arrays too, and keeps the dtype.** `stb_kinds` is every pixel type (`Image`, `mat8u`, `mat32f`, `mat<uint16_t>`, `mat<uint32_t>`, `mat<double>`): the tone functions, the filters, `convert_color`, `canny`, `sobel`, `threshold` and the rest, and their `_inplace` forms. `mae`, `mse`, `psnr` and `ssim` are dispatched like the others (they were defined by hand for an `Image` and a float32 array), so they are methods of `Image` too like `ssim_map`; the metrics are in levels of the type, and `ssim_map` is float32 (float64 for `uint32` and `float64`). Two arrays of different dtypes, and a dtype that is not a pixel type (`int16`, `int32`, `uint64`, `float16`), are refused with a `TypeError`: nothing is converted silently.
- **`equalize`, `auto_contrast`, `match_histogram`, `clahe`, `gamma`, `levels` and `histogram` are written once for every pixel type and take a `mat<double>`; `median_filter` and `canny` too.** 32 bits, float and double are read as 0 to 1 and mapped in `traits::compute_t<T>` (double for 32 bits and double), so a 32-bit level is no longer rounded through a float; 8 and 16 bits keep their table of levels and their exact integer results, and the float results are unchanged. `median_filter` is an order statistic on the values themselves (exact for 32 bits) and `canny` works in float. The detour for wide pixels is gone: `traits::is_native_pixel_v`, `is_emulated_pixel_v`, `is_continuous_pixel_v` and `detail::via_float_inplace` are removed.
- **`mae`, `mse`, `psnr`, `ssim` and `ssim_map` are written once for every pixel type, and take a `mat<double>` too.** They no longer go through a float copy: a 32-bit level or a double difference below the float resolution counts. `mae` and `mse` are in levels of the type (0 to 65535 for 16 bits, as 0 to 255 for 8 bits; they were in 0 to 1 units for 16 and 32 bits), the peak of `psnr` is the largest level of the type (1 for float and double), `ssim` reads `level / max`. The sums are exact integers for 8 bits and added in double in a fixed order for the rest, and `ssim_map` gives a `mat<traits::compute_t<T>>` (`mat32f` up to 16 bits and for float, `mat<double>` for 32 bits and double). The `cast<float>` overloads for wide images are gone.
- **`convert_color` and `convert_color_inplace` are written once for every pixel type, and take a `mat<double>` too.** The maths (HSV, HSL, YCbCr) runs in `traits::compute_t<T>`: float up to 24 bits, double for 32 bits and for double, so no 16 or 32-bit level is lost through a float copy. A level of an unsigned type is `level / max`, the hue included (it wraps, and the top level is red again); 8 bits keeps its own 256 steps for the turn, and the 8-bit and float results are unchanged. The `via_float_inplace` overload for wide images is gone.
- **`warp_affine` and `warp_perspective` are written once for every pixel type, and take a `mat<double>` too.** The taps of the three kernels (nearest, bilinear, bicubic) are mixed in `traits::compute_t<T>`: float up to 16 bits and for float, double for 32 bits and for double, so a 32-bit picture is warped with no loss (a float holds 24 bits, so 32-bit values that differ by 1 near 4e9 were merged) and a `mat<double>` keeps its precision. 8 bits, 16 bits and float do the same operations as before (the float of 16 bits is no longer a copy of the picture divided by 65535). An integer result is rounded and clamped to the range of its type, a float one is not. **Breaking (internal):** `detail::warp_core<T>` is built for `uint8_t`, `uint16_t`, `uint32_t`, `float` and `double`, `detail::warp_any` is gone, and the public functions take any `mat` of those (`traits::if_pixel_mat_t`).
- **`threshold`, `otsu_threshold` and `adaptive_threshold` are written once for every pixel type, and take a `mat<double>` too.** `threshold` compares the values themselves, in the type of the picture, so 32-bit values that differ by 1 near 4e9 are told apart (through float they were merged). `otsu_threshold` of at most 16 bits (`traits::is_tabled_pixel_v`) is the best split of the `histogram` of `stb/tone.hpp`, one bin for each level, so a 16-bit picture gives the 8-bit answer level for level (it used 256 bins through float before); 32 bits, float and double have 256 bins between the smallest and the largest finite value, computed in double, and the 32-bit result is the centre of the bin rounded to a level. `adaptive_threshold` computes the local level in `traits::compute_t<T>` (double for 32 bits and double). The results for 8 bits and float are unchanged. **Breaking (internal):** `detail::threshold_mat<T>`, `otsu_threshold_mat<T>` and `adaptive_threshold_mat<T>` are built for `uint8_t`, `uint16_t`, `uint32_t`, `float` and `double`, and the public functions take any `mat` of those (`traits::if_pixel_mat_t`); `otsu_threshold` of at most 16 bits throws `invalid_argument` for more than 2^31 - 1 values (the limit of the 32-bit counts of `histogram`).
- **The morphology functions (`erode`, `dilate`, `morph_open`, `morph_close`, `morph_gradient`, `top_hat`, `black_hat`) work on every pixel type, and take a `mat<double>` too.** They were already written once over the element type (a minimum, a maximum and a saturating difference of the values themselves), so a 16 or 32-bit picture no longer goes through a float copy: the result is exact for every type (through float, 32-bit values that differ by less than 256 near 4e9 were merged) and a 16-bit picture gives the 8-bit answer level for level. **Breaking (internal):** `detail::*_inplace_mat<T>` are built for `uint8_t`, `uint16_t`, `uint32_t`, `float` and `double`; new trait `traits::if_pixel_value_t<T>`.
- **`unsharp_mask` and `pixelize` are written once for every pixel type, and take a `mat<double>` too.** `unsharp_mask` works in `traits::compute_t<T>` (double for 32 bits: no value is lost through float; it makes a copy in that type only when the pixel type is not it). `pixelize` sums in 64-bit integers while a product of two values cannot overflow (up to 16 bits: exact) and in double beyond (a 32-bit alpha-weighted sum reaches 7e19, more than a `uint64_t` holds, which overflowed through float before); a half rounds up. **Breaking (internal):** `detail::unsharp_mask_inplace_mat<T>` and `pixelize_inplace_mat<T>` are built for `uint8_t`, `uint16_t`, `uint32_t`, `float` and `double`, and the public functions take any `mat` of those (`traits::if_pixel_mat_mutable_t`, `if_pixel_mat_rvalue_t`).
- **`mat<T>` has reductions, matrix norms and comparisons.** Over all the values (every channel, the raw values, not `level / max`): `sum()` (exact: `uint64_t` for an unsigned type, `int64_t` for a signed one, `double` for a float type), `mean()`, `min()`, `max()` (NaNs ignored; they throw `invalid_argument` on an empty mat), `abs_sum()`, `abs_max()` and `norm_sq()`. The matrix norms, one number for each channel (a channel is a height x width matrix), as `numpy.linalg.norm`: `norm1()` (the largest column sum), `norm_inf()` (the largest row sum), `norm_fro()`, `norm2()` (the spectral norm: exact by the Jacobi method when the smaller side is at most 32, else a power iteration from a fixed start), `norm_nuc()` (the nuclear norm) and `singular_values(channel = 0)` (all of them, largest first, one-sided Jacobi). Comparison: `equal(other)`, `allclose(other, atol = 1e-8, rtol = 1e-5)` (as `numpy.allclose`) and `diff_inf(other)`; there is no `operator==`. Every result is the same for any number of threads (blocks of a fixed size, combined in order). Built for `uint8_t`, `uint16_t`, `uint32_t`, `int16_t`, `int32_t`, `float` and `double`; `Image` has them in Python under the same names (a norm gives a float for one channel and a tuple of floats for more, so numpy is not needed). `src/image/reduce.cpp`.
- **`guided_filter` is written once for every pixel type, and takes a `mat<double>` too** (with a guide, which is a mat of the same pixel type, and without). The algorithm is written once over `traits::compute_t<T>` (double for 32 bits, so no value is lost through float); a type that is not its compute type goes through a copy in it, as for `box_blur`. 8 bits is unchanged. **Breaking (internal):** the four overloads for `mat32f` and `mat8u` are two function templates (the same calls work, and the guide must have the pixel type of the image); `detail::guided_mat<T>` is the exported one.
- **`bilateral_filter` is written once for every pixel type, and takes a `mat<double>` too.** The sums are made in `traits::compute_t<T>` (double for a 32-bit picture, so no value is lost through float) and the squared colour distance of an integer type is an exact 64-bit integer while it cannot overflow (up to 30 bits) and a double beyond (a 32-bit distance reaches 1.8e19). 8 bits is unchanged, with its table of range weights; 16 and 32 bits no longer go through a float copy of the image. **Breaking (internal):** the overloads `bilateral_filter(const mat32f&)` and `bilateral_filter(const mat8u&)` are one function template (the same calls work) and `detail::bilateral_mat<T>` is the exported one.

## [0.11.1] - 2026-11-29

### Added
- **`convolve`, `gaussian_blur`, `box_blur`, `sobel` and `scharr` are written once for every pixel type, and take a `mat<double>` too.** The arithmetic is done in `traits::compute_t<T>`: `float` for 8 and 16 bits and for float, `double` for 32 bits and for double, so a 32-bit picture is filtered with no loss (through float, values that differ by 1 near 4e9 were merged) and a `mat<double>` keeps its precision. The numeric row kernels (`src/image/math_kernels.hpp`: the conversions, the FIR passes, `add`, `magnitude`) are templates over the compute type, so the width of a register is whatever the compiler picks from `sizeof` and nothing is written for one type only; a backend (baseline, AVX2, scalar) is those templates built for one instruction set, and `row_math<F>()` / `convert_math<T, F>()` replace the float-only `math_kernels` table. The result of an 8-bit input is still an `image8u`, bit for bit as before. New traits: `traits::compute_t`, `is_float_pixel_v`, `is_pixel_v`, `is_pixel_mat_v`. **Breaking (internal):** the per-type overloads `convolve(const mat32f&)`, `convolve(const mat8u&)`, ... are now one function template each (the same calls work); `detail::*_mat<T>` are the exported instantiations.
- **`stb/traits.hpp`: all the type traits in one header.** `traits::is_mat_v` and `mat_value_t` (they were in `mat.hpp`), `is_image_input_v`, `is_pixel_input_v`, the `if_image_t` and `if_pixel_t` drop-out types and the pixel-type traits (`is_unsigned_pixel_v`, `is_tabled_pixel_v`, `is_continuous_pixel_v`, ...) (they were in `image.hpp`) now live in `include/stb/traits.hpp`, which needs nothing but the standard library (`mat` is only declared there); `mat.hpp` and `image.hpp` include it, so every spelling `stb::traits::...` is unchanged. `detail::is_mat_probe` moved with them (now `traits`-internal).
- **`median_filter` of a 16 or 32-bit `mat<T>` is taken on the values themselves,** not through float: a median is an order statistic, so it is exact whatever the width (a float holds 24 bits, so through float 32-bit values that differ by 1 could not be told apart). 8 bits keeps its sliding histogram, which is only a faster way to the same answer.
- **One code for 8 and 16 bits, and one `histogram` for every unsigned type.** `equalize`, `auto_contrast`, `match_histogram`, `clahe`, `gamma`, `levels` and the look-up tables are written once for the integer types of at most 16 bits (`traits::is_tabled_pixel_v`: a table with one entry for each level, the max of the type in the formulas instead of 255), so a `mat<std::uint16_t>` has the exact integer arithmetic of an 8-bit image; a 32-bit one (`traits::is_continuous_pixel_v`) goes through float. `clahe` has 256 bins on every type, so `clip_limit` means the same at every depth (above 8 bits the map is interpolated between the bin edges, as for floats). `histogram(src, bins)` is one template for `uint8`, `uint16`, `uint32` and float: an integer level goes to bin `floor(level * bins / 2^digits)`, and the default is one bin for each level (256 on 8 bits, 65536 on 16 and 32 bits). **Breaking:** `histogram` of a 16 or 32-bit mat without `bins` gives 65536 bins (it gave 256 in the same release cycle); `gamma_lut` and `levels_lut` are `template <class T = std::uint8_t>` (`gamma_lut<std::uint16_t>(g)` is a 65536 x 1 table); `apply_lut` has an overload for `mat<std::uint16_t>`. The names `traits::is_wide_pixel_v` and `detail::is_wide_v` do not exist any more (`traits::is_unsigned_pixel_v`, `is_native_pixel_v`, `is_emulated_pixel_v`).
- **Wide pixels: the algorithms take every unsigned integer type, not only 8 bits and float.** A `mat<std::uint16_t>` or a `mat<std::uint32_t>` is accepted by the same functions as a `mat8u` and gives back the same type: `equalize`, `auto_contrast`, `clahe`, `match_histogram`, `gamma`, `levels`, `convert_color`, `erode`, `dilate`, `morph_open`, `morph_close`, `morph_gradient`, `top_hat`, `black_hat`, `unsharp_mask`, `pixelize`, `threshold`, `otsu_threshold`, `adaptive_threshold`, `canny`, `warp_affine` and `warp_perspective` (and their `*_inplace` forms). A wide image goes through float: `cast<float>` (value / max), the float algorithm, `cast<T>` back with the rounding and clamping of the type, so no code is written for each width; the 8-bit and float code (and its SIMD kernels) is untouched. A level (the `t` of `threshold`, the offset of `adaptive_threshold`) is in levels of the type. `stb::traits::is_pixel_input_v<M>` says what is accepted; a signed integer is not a picture and only `cast` takes it. The filters (`gaussian_blur`, `box_blur`, `convolve` in both forms, `sobel`, `scharr`, `median_filter`, `bilateral_filter`, `guided_filter` with and without a guide) take them too, and give a `mat<T>` of the type (`sobel` and `scharr` give the float `gradients`, as for 8 bits); `histogram(src, bins)` has `bins` equal bins over the whole range of the type (the last includes `max`), and `mae`, `mse`, `psnr`, `ssim_map` and `ssim` read both pictures as value / max, so their results are in units of the range (the peak of `psnr` is 1). The Python binding still takes a uint16 or uint32 array only in `cast`.

### Changed
- **The README said the Linux wheel is under 1 MB; the 0.11.0 wheel is 1.5 MB.** Corrected.
- **The documentation site is written: 8 chapters, 41 topics** (Image, Font, Canvas, Processing, zlib, Runtime, Interop, Benchmarks) with one Python and one C++ example each (the three Interop topics and none other are Python only), and the pictures and printed output of the pages are made by CI from those examples (`prepare.py figures`), not committed. `tests/python/test_examples.py` builds and runs all of them and requires the same text and the same bytes from both languages. The old numbered scripts of `examples/python/` and `examples/cpp/` and the `STB_BUILD_EXAMPLES` option are gone (the topics replace them); `data/images/sideways.jpg` (EXIF orientation 6) was added.
- **The documentation site follows the httpp routine.** `docs/` is now `docs/site/`, a Docusaurus site with one page per concept, a Python/C++ code switch and an "API at a glance" table per page; the code of a page is a real pair of files, `examples/<topic>/python/main.py` and `examples/<topic>/cpp/main.cpp` (with a `README.md`), checked by `scripts/prepare.py check` and run by `tests/python/test_examples.py` (the C++ one is built with the CMake recipe of the install page and must write the same bytes as the Python one, and those are the pictures the page shows). The Doxygen and Sphinx references, `docs/snippets`, `STB_BUILD_DOCS` and the `stb_docs*` targets are gone; `docs/guide.md`, `docs/adr/` and `docs/images/` stay. Benchmarks are a chapter of the site (overview, method, decoding, encoding, resizing, editing, scaling, fonts, install-size) drawn from `benchmarks/outputs/benchmark.json`, instead of one standalone page. See `docs/adr/0004-docs-site.md`.

## [0.11.0] - 2026-11-27

### Added
- **`stb::subsetter` makes a font file with only the glyphs a document uses** (what a PDF embeds instead of a whole font), and `font::embedding()` reports what the font's license allows. `subsetter(font).glyph(g)...run()` gives a `font_subset`: `data()` (a complete one-face `.ttf`: `head`, `hhea`, `maxp`, `hmtx`, `loca`, `glyf`, `cvt`/`fpgm`/`prep` when the font has them, and a character map that maps nothing, so that the file loads in libstb and other readers), `glyph_count()` and `new_index(old)`. The glyphs are numbered again (glyph 0 is `.notdef`, the parts of composite glyphs come along and are renumbered inside the composites) so the tables have no gaps. It works for TrueType outlines and for a variable font at its default axes (`supported()`); CFF and a font made by `with_variation` / `with_weight` are not supported yet. `font_embedding` reports the OS/2 `fsType` bits (`permission()`: installable, restricted, preview_print, editable; `subsetting_allowed()`; `bitmap_only()`) and nothing more: whether to embed is the caller's decision. Python: `Font.embedding`, `Font.can_subset` and `Font.subset(glyphs)` (a `FontSubset` with `data`, `glyphs` and `new_index`). Checked against fontTools: the same outlines (composites decomposed) and advances for every kept glyph.
- **The sixteen `*_inplace` functions in Python take an `Image`, a uint8 array or a float32 array** (an array `(H, W)` or `(H, W, C)`, writable and C-contiguous) and give their argument back (the same object), so calls chain:
  `stb.gamma_inplace(stb.equalize_inplace(arr), 2.2)`, `img.equalize_inplace().gamma_inplace(2.2)`. An array is received without conversion: a float64, int32, read-only or non-contiguous array is a `TypeError`, never a silent copy
  or cast. An enum is given by name (any case) or as itself; a bad name is a `ValueError` listing the valid ones. They are registered with `polybind::def_dispatch` (`cmake/polybind/`, a copy made by `polybind vendor`) from one generic
  lambda each, with `src/bindings/python/stb_kinds.hpp` saying how the three kinds are seen from Python; the GIL is released around every call. See `binding.md`.
- **The `*_inplace` functions give their argument back.** `equalize_inplace`, `auto_contrast_inplace`, `match_histogram_inplace`, `clahe_inplace`, `gamma_inplace`, `levels_inplace`, `convert_color_inplace`, `pixelize_inplace`,
  `unsharp_mask_inplace`, `erode_inplace`, `dilate_inplace`, `morph_open_inplace`, `morph_close_inplace`, `morph_gradient_inplace`, `top_hat_inplace` and `black_hat_inplace` return a reference to the image they were given, with its exact
  type (`image&` for an `image`, `mat32f&` for a `mat32f`) instead of `void`, so the calls chain: `gamma_inplace(equalize_inplace(img), 2.2f)`. As with `canny` and `threshold`, the work is in `detail::..._inplace_mat<T>` (for
  `std::uint8_t` and `float`) and the plain name is a thin template over it that drops out for a const argument (`traits::if_image_mutable_t`).
- **`edge_mode_name` / `edge_mode_from_name`, `tone_mode_name` / `tone_mode_from_name`, `color_space_name` / `color_space_from_name`**, in the pattern of `pixel_format_from_name`: the name of an enum value and back; an unknown name throws
  `std::invalid_argument` that lists the valid ones. The Python binding keeps its own string tables for now.
- **`warp_affine` / `warp_perspective` are named the same in C++ and Python.** The enum `interpolation` is `interpolation_method` (like `adaptive_method` and `edge_mode`: the type has a qualifier, the parameter is the plain word), so the parameter
  is `interpolation` instead of the abbreviation `interp`; in Python the enum is `InterpolationMethod` (was `Interpolation`). The size of the result is `out_width` and `out_height` in Python too (0, the default, is the size of the
  source, for each of them on its own), as in C++ and as every other size of the library (`resize(width, height)`, `crop(...)`): the `size=(w, h)` tuple, which only the warps had, is gone. No alias is kept for the old names.
- **`canny_mat`, `threshold_mat`, `otsu_threshold_mat` and `adaptive_threshold_mat` are in `namespace detail`.** They are the exported work (for `std::uint8_t` and `float`) behind `canny`, `threshold`, `otsu_threshold` and `adaptive_threshold`, which
  are the API (they take any image-like type). The `_mat` names read as a second API next to them, and a call with another element type compiled and failed only at link time. Calling the plain names is unchanged.
- **One way to open an image, in C++ and in Python.** `loader::orient()` is now `loader::exif_orient()` (and the `orient=` keyword of Python's `Image.open` / `imread` is `exif_orient=`): the old name said neither what is oriented nor from where, and
  `image::orient(int)` already meant something else (apply the orientation you give it). `Image.open` takes a path only, as `image::open` does; encoded bytes go to the new `Image.decode(data)`, as `image::decode(data, size)`
  does in C++. `Image.open(some_bytes)` raises `TypeError` that says so, instead of guessing between a path and data. No alias is kept for the old names.
- **`image_info` carries the EXIF orientation.** `image_info::orientation` (1..8; 1 when there is none or the EXIF block is unreadable, and a damaged block never throws) replaces the free function `exif_orientation`, which
  is now `detail::exif_orientation` (the scanner behind it and behind `loader::exif_orient()`). `image_info::read(data, size)` is `image_info::read_bytes(data, size)`, next to `read_file(path)`. In Python, `ImageInfo` has a fourth
  field `orientation` (so `iminfo(x)` is `(width, height, format, orientation)`), `ImageInfo.read(source)` is `ImageInfo.read_file(path)` / `ImageInfo.read_bytes(data)` (each raises `TypeError` for the other kind of source),
  `iminfo(source)` stays as the shortcut that picks by type, and `libstb.exif_orientation` is gone: use `iminfo(source).orientation`.
- **`libstb.Loader`**: `stb::loader` in Python, with the same calls (`Loader(source).format(f).flip().exif_orient().max_bytes(n).run()`); `source` is a path or encoded bytes (a loader made from bytes keeps them alive, and a `bytearray` cannot
  be resized under it). `Image.open(path, ...)` and `Image.decode(data, ...)` take the same settings as keyword arguments. `Image.decode` is new.
- **Variable fonts** (OpenType font variations, TrueType outlines): `font::axes()`, `font::with_variation(tag, value)`,
  `font::with_weight(weight)` and `font_face_info::weight_min` / `weight_max` (`libstb.Font.axes`, `with_variation`,
  `with_weight`, `FontAxis`, `FontFaceInfo.weight_min` / `weight_max`). A variable font (Open Sans, Inter, Roboto Flex) used to
  draw only its default instance, so `bold` changed nothing. Reads `fvar`, `avar`, `gvar` (with interpolation of untouched
  points) and `HVAR` (or the phantom points of `gvar`); outlines, advances and glyph boxes follow the coordinates, and an
  instance shares the file bytes of the font it came from. Not applied: kerning (GPOS), `MVAR` and left side bearings stay those
  of the default instance. The tests compare every glyph with static instances that fontTools made at the same coordinates,
  and damage the tables at random under the sanitizers.
- **SICLE superpixels** (`superpixel_method::sicle`, `stb::superpixel(img, count).method(superpixel_method::sicle)`, Python `method="sicle"`; round 2b): Superpixels through Iterative CLEarcutting (Belem, Perret, Cousty, Guimaraes and Falcao,
  arXiv 2204.03533), written from the paper; it generalises DISF (Belem, Guimaraes and Falcao, IEEE SPL 2020), which is a setting of it (`removal_rate(0.63)`). The code of the reference implementations was not looked at (that of
  DISF is under OSL-3.0). It starts from many more seeds than regions (on a grid whose cells have the shape of the picture), grows a region from each seed by the Image Foresting Transform (path cost `f_max`, arc cost the
  CIELAB distance to the colour of the seed the path comes from, 4-neighbourhood so every region is 4-connected), and between runs drops the least relevant seeds (the size of the region times its smallest colour contrast with a
  neighbouring region, the V4 criterion of the paper without an object map) until `count` are left, so the result has exactly `count` regions. Settings: `iterations` (the most runs; default 5, as in the paper), `oversample` (the number of
  seeds; 0 is automatic, the larger of 3000 and 5 times `count`) and `removal_rate` (a share of the seeds to drop per run, DISF's schedule; 0 follows `iterations`). Two additions of ours that the paper does not have: seeds of equal
  relevance are told apart by a fixed hash of their position (a flat area has no relevance to rank by, and raster order would strip the lower part of the picture), and a seed is only dropped while the neighbouring region closest
  to it in colour (its twin) stays, so a flat area cannot lose all its seeds in one run. Sequential and deterministic (the same map on every number of threads). On the sample photos at 200 regions it keeps the colours inside
  a region closer to the region's mean than `snic` and `slico` do (explained variation, a test). `compactness` and `enforce_connectivity` do not apply to it. Python's `iterations` is now `None` (the method's own default: 10 for
  slic and slico, 5 for sicle) instead of 10. Tests: the generic superpixel tests now run on sicle too, plus exact count, connectivity, leakage on noisy flat blocks, every setting, a hand-worked two-halves case, bad arguments; Python:
  the same and the explained-variation comparison.
- **`warp_affine` and `warp_perspective`** (`stb/warp.hpp`, `libstb.warp_affine`, `libstb.warp_perspective`, `Image.warp_affine`, `Image.warp_perspective`; round 2b): a picture seen through a
  transform. Templates over the input type like the tone functions (`mat8u` gives `mat8u`, `image8u` gives `image8u`, `mat32f` gives `mat32f`; 1 to 4 channels, every channel sampled on its own,
  alpha included). The transform takes a source point to a point of the result in the canvas / SVG convention of `stb::matrix` (the centre of pixel (x, y) is (x + 0.5, y + 0.5), so the identity
  returns the picture and a whole-number translation is an exact shift); the function walks the pixels of the result through the inverse. `warp_affine(src, matrix, out_width, out_height, interp, edge)`
  and `warp_perspective(src, homography, ...)`; a result size of 0 is the size of the picture; `interpolation` is `nearest`, `bilinear` (default) or `bicubic` (Catmull-Rom; 8-bit results clamped,
  floats not); `edge` is any `edge_mode`, default `zero` (not `clamp`: there is no data outside, and on RGBA it is transparent). New type `stb::homography` (3 x 3 by rows, converts from `matrix`;
  `from_quad` of four point pairs, `then`, `map`, `inverse`). `invalid_argument` (`ValueError`) for a transform with no inverse, a negative or too large size, an unknown interpolation or more than 4
  channels. Python also has `Homography` and `Interpolation`; a transform may be a `Matrix`, a `Homography` or a sequence of 6 or 9 numbers, `size` is `(width, height)` or `None`. Same bits on every
  number of threads. Tests: `test_warp.cpp` (identity, whole-pixel shifts and edge modes, half a pixel, a doubling, a quarter turn equals `rotate90`, every kernel against a sampler in doubles
  for every edge mode, `from_quad`, degenerate input, a perspective squeeze, errors, threads) and `tests/python/test_warp.py` (scipy `map_coordinates`, a linear ramp, forms, errors).
- **`guided_filter`** (`stb/filter.hpp`, `libstb.guided_filter`; round 2b): `guided_filter(src, [guide,] radius, eps, edge)` for `mat8u` (gives an `image8u`) and `mat32f`, 1 to 4 channels. In
  every (2 * radius + 1)-square the output is the linear function of the guide that fits the image best (`eps`, in units of the full range squared, keeps the slope down); the lines of the
  squares that cover a pixel are averaged, so the cost is a handful of box means and does not depend on the radius. The guide is the image itself or another picture of the same size, gray
  (1 channel, or gray + alpha) or colour (3 channels, or RGBA), a colour guide using its 3 x 3 covariance (inverted per pixel). Alpha of the image is copied; radius 0 is a copy; every `edge_mode`.
  With a flat guide the result is the mean of the window means. `invalid_argument` (`ValueError`) for a radius outside 0..1000, an `eps` that is not positive and finite, a guide of another size,
  or more than 4 channels. NaN is not handled (it spreads through the squares that cover it). Same bits on every number of threads. Tests: `test_filter.cpp` (a flat guide by hand, the
  formula in doubles for gray and colour guides and every edge mode, alpha, 8 bits against the float path, bad arguments, a noisy step, threads) and `tests/python/test_image_ops.py` (a numpy and
  scipy version of the algorithm for every edge mode and guide kind, a guide's edge kept, errors).
- **`bilateral_filter`** (`stb/filter.hpp`, `libstb.bilateral_filter`; round 2b): `bilateral_filter(src, radius, sigma_space, sigma_range, edge)` for `mat8u` (gives an
  `image8u`) and `mat32f`, 1 to 4 channels. Each colour channel becomes the mean of the (2 * radius + 1)-square around it, a neighbour weighing
  `exp(-r^2 / (2 sigma_space^2)) * exp(-d^2 / (2 sigma_range^2))` where `d` is the colour distance taken over all colour channels together, in units of the full range
  (0 to 1, the same on 8 bits and floats), so edges are kept. Alpha is copied; radius 0 is a copy; every `edge_mode`. On 8 bits the range weights come from a table of every
  squared distance; on floats a NaN neighbour is left out and a NaN pixel stays NaN. `invalid_argument` (`ValueError`) for a radius outside 0..1000, a sigma that is not
  positive and finite, or more than 4 channels. Same bits on every number of threads. Tests: `test_filter.cpp` (a step and the huge-sigma mean by hand, the formula in doubles
  for every edge mode, bad arguments, NaN, threads) and `tests/python/test_image_ops.py` (a numpy version of the formula for every edge mode; edges kept where `gaussian_blur`
  smears them).
- **CLAHE** (`stb/tone.hpp`, `libstb.clahe`; round 2b of the image-processing plan): `clahe(img, clip_limit = 2, tiles_x = 8, tiles_y = 0, mode)` and
  `clahe_inplace` (the same three forms as `equalize`, templates for `uint8_t` and `float`, 1 to 4 channels, alpha untouched, `tone_mode::luma` by
  default). The picture is cut into `tiles_x` x `tiles_y` tiles (`tiles_y` 0 means `tiles_x`); each tile's histogram is cut at `clip_limit` times the mean
  count of a bin, the excess is shared out again, and every pixel mixes the mappings of its four nearest tiles bilinearly, so no tile edge shows. A tile of one
  value maps to itself, so a flat picture is returned unchanged. `invalid_argument` (`ValueError`) for a `clip_limit` that is not finite and >= 1, `tiles_x` < 1,
  `tiles_y` < 0, or more tiles than pixels along an axis. Same bits on every number of threads (tiles are independent). Tests: the cases of `test_tone.cpp`
  (a hand-computed cut and redistribution, the cumulative histogram, local tiles, flat and empty pictures, bad arguments, alpha, luma of gray RGB, the three
  forms, floats against a double formula, threads) and `tests/python/test_tone.py` (a numpy version of the algorithm, exact to one level; scikit-image's
  `equalize_adapthist` only as a loose look-alike check, because its clip limit is a different quantity).
- **Thresholds, morphology, connected components, Canny and Scharr** (round 2a of the image-processing plan; Python names are the same,
  except that `open` and `close` are `morph_open` and `morph_close` in both languages, `libstb.open` being taken). `stb/threshold.hpp`:
  `threshold` (the step function: 255 where `src > t`), `otsu_threshold` (as scikit-image's `threshold_otsu`) and `adaptive_threshold`
  (mean or Gaussian neighbourhood, with an offset and an `edge` mode), giving 0/255 masks. `stb/morphology.hpp`: `structuring_element`
  (rect, ellipse, cross) and `erode`, `dilate`, `morph_open`, `morph_close`, `morph_gradient`, `top_hat`, `black_hat` on `mat8u` or
  `mat32f` with any number of channels and every `edge_mode` (a full rectangle costs width + height comparisons per value; the
  differences never go below 0). `stb/components.hpp`: `connected_components` of a mask or of a map of labels (4 or 8 neighbours;
  pieces numbered by their first value in reading order like `scipy.ndimage.label`; area, bounding box and centre of each), which
  `superpixel.cpp` now uses instead of its own flood fill. `canny(src, low, high, sigma)` in `stb/filter.hpp` (Gaussian blur, Sobel,
  thinning, hysteresis; limits are fractions of a full step) and `scharr` next to `sobel`. The functions are templates for
  `std::uint8_t` and `float`, built in the `.cpp` files with `STB_API` on every explicit instantiation (needed by MSVC). Tests:
  `test_threshold.cpp`, `test_morphology.cpp`, `test_components.cpp`, `test_canny.cpp`, the scharr cases of `test_filter.cpp`, and
  `tests/python/test_segmentation.py` (scipy and scikit-image as independent references: exact for morphology, components and Otsu).
- **Eight more blend modes** in `blend_mode` (after `exclusion`, so the numbers of the old ones do not change): `color_dodge`, `color_burn`, `hard_light`, `soft_light`, and the non-separable `hue`, `saturation`, `color`, `luminosity` (the W3C compositing spec's formulas, the CSS `mix-blend-mode` keywords with underscores; on a gray image the non-separable ones use the gray value as all three channels). They work in `image::blend` (float, `Image.blend(mode=...)` in Python, `BlendMode.COLOR_DODGE` and the rest) and in `composite_row` / `composite_solid_row`, where they are computed in integers on the unpremultiplied 8-bit colours (the non-separable ones in 64-bit fixed point with the spec's exact 0.3/0.59/0.11 weights), so every backend gives the same bits; a coverage below 255 takes that share of the full result. Tests: `test_composite_row.cpp` (all 17 modes against the double formulas, largest error 1.96 levels, and hand-worked values), `test_blend.py`.
- **Median, unsharp mask, pixelize, colour spaces and metrics** (round 1 of the image-processing plan; Python names are the same).
  `stb::median_filter(src, radius, edge)` (`mat8u` gives an `image8u`, `mat32f` a `mat32f`; per channel; a sliding histogram on 8 bits, so
  the cost hardly depends on the radius). `unsharp_mask(img, sigma, amount, threshold, edge)` and `pixelize(img, block_w, block_h)` follow the
  tone conventions (`*_inplace` templates for `uint8_t` and `float`, copy and rvalue forms, same type in and out, alpha untouched by
  `unsharp_mask`; `pixelize` weights the colour by alpha and averages alpha). `convert_color(img, from, to)` for `color_space::{rgb, hsv, hsl, ycbcr}` on 3 or 4
  channels (8 bits: hue has 256 steps for the turn; floats: hue is a fraction of the turn; YCbCr is the full-range BT.601 of JPEG).
  `stb/metrics.hpp`: `mae`, `mse`, `psnr` and `ssim` / `ssim_map` (Gaussian window 11 x 11, sigma 1.5, like scikit-image's
  `gaussian_weights=True`; sums are exact integers on 8 bits and fixed-order doubles on floats, so threads never change the result).
  Everything is split over rows with `stb::utils::parallel_for`; the new sources are built without FMA contraction. Tests: `test_metrics.cpp`,
  `test_colorspace.cpp`, the new cases of `test_filter.cpp`, and `tests/python/test_image_ops.py` (scipy, scikit-image and colorsys as
  independent references).
- **`stb::font::codepoints()`**: every Unicode scalar value the font maps to a real glyph (glyph 0 does not count), ascending; the same set `has_glyph()` accepts, read from the cmap's own ranges (formats 0, 4, 6, 12, 13) instead of asking all 1.1 million code points. Test: `test_font.cpp` compares it with a `has_glyph` sweep on five fonts (cmap 4 and 12, CFF, Persian).
- **Tone** (`stb/tone.hpp`, `libstb.equalize` and friends): `histogram`, `equalize`, `auto_contrast` (Pillow's cutoff rule, within one
  level of `ImageOps.autocontrast`), `match_histogram`, `gamma`, `levels`, and the 8-bit tables `gamma_lut`, `levels_lut`, `apply_lut`.
  They take an `image8u` / `mat8u` or a `mat32f` (floats 0 to 1) with 1 to 4 channels and give back the type they were given; alpha is
  never changed. `tone_mode::luma` (the default) changes only the BT.601 brightness, so colours do not shift; `per_channel` treats each
  colour channel on its own. Every adjustment has three forms: `f(img)` (a copy), `f(std::move(img))` (the buffer is reused, so a chain of
  temporaries allocates once) and `f_inplace(img)`, which is the one with a body (a template declared in the header and
  instantiated for `uint8_t` and `float` in `src/image/tone.cpp`); in Python `img.equalize(inplace=True)`. The result is the
  same on every number of threads. Tests: `test_tone.cpp` (hand-computed tables, the three forms, NaN and out-of-range floats, threads)
  and `tests/python/test_tone.py`.
- **`stb::utils::parallel_for`, `run_parallel`, `threads_for`** (`stb/parallel.hpp`, public now; they were internal in
  `util/parallel.hpp`): run `fn(begin, end)` on contiguous pieces of `[0, n)` on as many threads as the work deserves (never more
  than `stb::thread_count()`, at least 250 microseconds of work per thread, so small work stays on the calling thread). An exception
  from any piece is rethrown on the caller after all pieces end. Resize, filters, tone and superpixels use the same functions.
  Tests: `test_parallel.cpp` (includes only the public header).
- **`stb::traits`** (`stb/mat.hpp`, `stb/image.hpp`): `is_mat_v<M>` (a `mat<T>` or anything derived from one), `mat_value_t<M>`,
  `is_image_input_v<M>` (a `mat8u` or `mat32f`) and the SFINAE aliases `if_image_t<M, R = M>` / `if_image_rvalue_t<M, R = M>` for writing
  functions that return the type they are given.
- **`stb::utf8_decode_lossy`, `stb::utf8_encode`, `stb::utf8_append`** (`stb/util.hpp`): the lenient UTF-8 decoder a browser uses (every byte that cannot start or continue a well-formed sequence becomes one U+FFFD and decoding goes on, it never throws; `utf8_decode` stays strict) and the encoder for code points (a surrogate or a value above U+10FFFF is written as U+FFFD). `utf8_decode` and the lossy one share one sequence reader. Tests: `test_utf8.cpp`.
- **`stb::span_set`** (`stb/raster.hpp`): a set of coverage spans kept for later, a clip path or a mask. It is a `span_sink`
  (collects what `rasterize_fill` / `rasterize_stroke` report), `from_rect`, `extents()` (the true box), `contains(x, y)`
  (binary search) and `intersect(a, b)` (coverages multiplied, `(a * b) / 255`, zero results left out). Spans that are out of
  order, empty or overlapping are refused with `invalid_argument`. Tests: `test_span_set.cpp` (a shape clipped by a rectangle
  equals the shape rasterized inside it, and a random pixelwise product check).
- **`premultiplied_image::fill(color)` and `into_image() &&`**: the first sets every pixel to a straight colour (converted once);
  the second turns the finished picture into a straight RGBA `image` converting in place, without a copy, when the object owns its
  pixels (a `wrap()`ped buffer is copied and left alone). A render of 8192 x 8192 no longer costs a second 256 MB.
- **`stb::base64_encode`, `base64_decode`, `try_base64_decode`** (`stb/util.hpp`): RFC 4648 with the standard alphabet; decoding is
  the WHATWG "forgiving-base64 decode" browsers use for `data:` URLs (white space ignored anywhere, padding optional but complete
  when present). Tests: the RFC 4648 vectors, every length and byte value, 1 MiB.
- **`composite_row` and `composite_solid_row`** (issue 11 of the novasvg list): the Porter-Duff operators (`composite_op`, all 13)
  and the blend modes (`blend_mode`, all 9) on one row of premultiplied 0xAARRGGBB pixels, in place, with a coverage
  `const_alpha` 0..255. They are the inner loop of a rasterizer: raw `std::uint32_t` rows, no clipping, no geometry. The source is a
  row or one colour. The integers are those of novasvg's own compositing code (rounding included), so a rasterizer that moves to
  these functions draws the same pixels; the result is within two levels of the floating-point W3C formulas for every operator x
  mode, and within one level for the plain operators. Operators other than source_over combined with a blend mode take the
  source with the backdrop's colours mixed in, then run at full strength (coverage decides the share). The Porter-Duff
  operators run on the SIMD backend in use (`simd_backends()`: AVX2 eight pixels at a time with a masked tail, SSE2 four,
  `scalar`), bit-identical on all of them: a row of 2048 pixels takes 0.36 ns per pixel for source_over on AVX2, 0.75 on
  SSE2 and 1.1 scalar (`stb_bench_composite_row`); blend modes are one pixel at a time. Tests:
  `test_composite_row.cpp` (13 x 9 x 3 coverages against a float reference, and against `image::blend`). No Python binding
  (it works on raw rows).
- **Font weight and width** (issue 10 of the novasvg list): `font::weight()` and `font::width()` (OS/2 `usWeightClass` 1..1000 and
  `usWidthClass` 1..9; a font without an OS/2 table, or with a value outside the range, gives 700 or 400 by `is_bold()` and 5), and
  the same two fields (`weight`, `width`) in `font_face_info` / `system_font_info`, so `font::scan` and `font::system_fonts` tell
  "DejaVu Sans", "DejaVu Sans ExtraLight" and "DejaVu Sans Condensed Bold" apart although `family_name()` (name id 16) is the same
  for all three. `font::legacy_family_name()` (and `legacy_family_name` in `font_face_info`) is name id 1 ("DejaVu Sans Light"),
  the name a program that knows only regular / bold / italic lists the face under, and what `font-family: Inter Light` means.
  Python: `Font.weight`, `Font.width`, `Font.legacy_family_name`, and `weight`, `width`, `legacy_family_name` (last, with defaults)
  in `FontFaceInfo` and `SystemFont`. The test fonts of `make_info_test_fonts.py` carry them (300 / 700 / width 4).
- **Font names and style** (issue 6 of the novasvg list): `font::family_name()` (name id 16, else 1; English first, UTF-8),
  `font::is_bold()` and `font::is_italic()` (OS/2 `fsSelection`, `head.macStyle` when there is no OS/2 table);
  `font::scan(path or bytes)` gives a `font_face_info` (`index`, `family_name`, `bold`, `italic`) for every face of a
  .ttf / .otf / .ttc / .woff by reading only the `name`, `OS/2` and `head` tables (a file on disk is mapped, not read);
  `font::system_font_dirs()` and `font::system_fonts()` list the faces under the operating system's font folders as
  `system_font_info` (a `font_face_info` plus `path`), sorted, skipping files that are not fonts; `system_fonts(dirs)`
  does the same for the folders you give. Python: `Font.family_name`, `Font.is_bold`, `Font.is_italic`, `Font.scan`,
  `Font.system_font_dirs`, `Font.system_fonts`, `FontFaceInfo`, `SystemFont`. Test fonts `libstb-info.ttc` and
  `libstb-info.woff` (`make_info_test_fonts.py`).
- **`image::premultiplied()` and `image::unpremultiplied()`** (Python: `Image.premultiplied()`, `Image.unpremultiplied()`):
  a copy with the colour channels multiplied by alpha (`c * a / 255`) and the inverse (`c * 255 / a`, alpha 0 gives zeros),
  for `rgba` and `gray_alpha`; other formats come back as a copy. The bytes keep the order R, G, B, A and the image does not
  track that it is premultiplied (the default storage stays straight RGBA). Same integers as `rgba_to_premultiplied_argb`
  (the channel arithmetic is now shared), run by the SIMD backend in use for RGBA.
- **`premultiplied_image`** (Python: `PremultipliedImage`): pixels already multiplied by alpha, one 32-bit word `0xAARRGGBB` per pixel
  (what rasterizers draw into, and what `rgba_to_premultiplied_argb` produces), as a type of its own so that `blend`, the encoders
  and `resize` cannot be called on it by mistake. `from_image()` (any format) and `to_image()` use the SIMD conversions; `wrap()`
  views external memory (4-byte aligned, stride a multiple of 4, padding allowed); move-only with an explicit `copy()`. In Python:
  `from_image`, `to_image`, `copy`, `width`, `height`, `stride`, `empty` and a no-copy `(height, width)` uint32 `__array_interface__`.
  Issue 9 of the novasvg list (novasvg can drop its `surface` and `pixmap`).
- `stb::detail::image_base`: the pixel memory and size that `image` and `premultiplied_image` share (protected constructors, so it is
  not usable on its own). `image` derives from it; its public interface is unchanged.

### Changed
- **`to_f32` and `to_8u` are `cast<To>`**, without an alias, and it works for every pair of integer types (not `bool`) and float types. C++: `stb::cast<float>(mat8u)` (every value / 255), `stb::cast<std::uint8_t>(mat32f)` (`round(clamp(v, 0, 1) * 255)`, NaN is 0), `stb::cast<std::uint16_t>(mat8u)` (a value times 257), the same type is a copy, and `img.cast<float>()` is a method of `Image`. A value is read as `value / max` of its type and written as `round(clamp(value * max of the new type, lowest, max))`: white stays white (a float is 0 to 1, a signed integer -1 to 1, its lowest value a hair below -1). The pairs of 8 bits and float32 keep their SIMD kernels; the others are one loop in double precision on all the cores. The result of `cast<std::uint8_t>` is an `image8u`, of every other type a `mat<To>`. Python: `stb.cast(x, "float32")` and `img.cast("float32")` for an `Image` or an array of `uint8`, `uint16`, `uint32`, `int16`, `int32`, `float32` or `float64`; the type is one of those names or a numpy dtype or type, and another type (`int64`, `float16`, `bool`) is a `ValueError`. An `Image` cast to uint8 is an `Image`; every other result is a new array with the shape of the argument (`to_8u` of a float array was an `Image`, it is a uint8 array now).
- **`stb::pixel_range<T>`** (`stb/pixel_range.hpp`, public) gives the lowest and the highest value of a pixel type and the rounding and clamping of a stored value (NaN is 0); it was the internal `detail_pixel::range` and now also serves signed types.
- **No algorithm writes 255 for "white" any more where the type says it.** `src/image/pixel_range.hpp` gives the maximum of an unsigned integer type (1 for a float) and the rounding and clamping of a stored value; `bilateral_filter` (the distance in units of the full range, a table of the range weights only when it has at most 2^20 entries, a direct evaluation for a type with more levels: the two ways give the same bytes), the warps, `pixelize` (the mean in the type), `otsu_threshold` (a histogram of every level of the type) and the offset of `adaptive_threshold` take it from there, and in Python `threshold` takes its largest level from the type of the array. Nothing changes for 8 bits and floats.
- **polybind is vendored in `cmake/polybind/`** (made by `polybind vendor cmake`, 0.6.3), no longer in `src/bindings/python/polybind/`: the array kinds of the Python binding are `polybind::array_kind<stb_py::mat_traits, T>` (a few lines of traits, not a class of their own), and a number (the level of `otsu_threshold`) is a ready-made kind.
- **The result of a mask function** (`threshold`, `adaptive_threshold`, `canny`) is a gray `Image` for an `Image` and a uint8 array for an array (also for a float32 array). `to_8u` gives a uint8 array, not an `Image`. `ssim_map` and `histogram` take uint8 arrays too (and are methods of `Image`). `guided_filter` has two forms, with and without a guide (`guide=None` is gone) and the guide must be of the same kind as `src`. An enum argument (`edge`, `mode`, ...) is a name in any case or the enum, and a bad name is a `ValueError`: `unknown edge mode "nope": use clamp, ...`.
- **In Python the in-place forms are functions of their own, not `inplace=True`.** The keyword is gone from `Image.equalize`, `auto_contrast`, `clahe`, `match_histogram`, `gamma`, `levels`, `convert_color`, `pixelize`, `unsharp_mask`,
  `erode`, `dilate`, `morph_open`, `morph_close`, `morph_gradient`, `top_hat` and `black_hat`; those methods return a new Image. The functions are `equalize_inplace`, ... `black_hat_inplace` (the names of C++), each a module function
  and an `Image` method. No alias is kept.
- **Options structs are gone; settings are builder calls** (the library is not released, so nothing is kept for compatibility). The main parameters of an operation go in the constructor of a small class and every optional
  setting is a call that returns it, so they chain in any order and one last call does the work; a bad value throws `invalid_argument` at the call that gives it. `superpixel_options` and `superpixels(src, options)` are now
  `stb::superpixel(src, count).method(m).compactness(c).iterations(n).enforce_connectivity(b).run()`; `load_options` and `image::decode/open(.., options)` are
  `stb::loader(path)` or `stb::loader(data, size)` with `.format(f)`, `.flip()`, `.exif_orient()`, `.max_bytes(n)` and `.run()` (`image::decode(data, size)` and `image::open(path)` stay as the no-settings shortcuts, and
  `stb::default_max_decode_bytes` is the default limit); `resize_options` is folded into `stb::resizer`, which is `resizer(filter)` or `resizer("name")` plus `.filter()`, `.edge()`, `.srgb()`, `.max_bytes()` (and the same
  getters); `draw_options` is `stb::painter(img, outline, color)` with `.transform()`, `.blend()`, `.opacity()`, `.composite()` and the final `.fill(rule)` or `.stroke(style)` (`stb::fill` and `stb::stroke` stay as the
  shortcuts, `canvas` uses the painter); `shape_options` and `font::shape(text, options)` are `stb::shaping(font, text)` with `.range()`, `.direction()`, `.kerning()`, `.ligatures()` and `.run()` (`font::shape(text)` stays). A
  builder that holds a reference (`superpixel`, `painter`, `shaping`) refuses a temporary at compile time. Python is unchanged: its keyword arguments play the same role.
- **The closed-form blend modes are vectorised** (`composite_row` / `composite_solid_row`, `source_over`, `multiply`, `screen`, `overlay`, `darken`, `lighten`, `difference`, `exclusion`, `add`): SSE2 and AVX2 kernels in `composite_kernels.inl` give exactly the integers of the scalar loop (the scalar rounding `(x * y + 127) / 255` differs from the vector `finish()` for 24 of the 65536 pairs, so the modes use an exact vector form of it, `mulq`). On 1M pixels, median of 9: multiply 8.2 ms scalar, 3.0 SSE2, 1.5 AVX2; screen 5.9, 1.9, 1.0; overlay 21.7, 4.7, 2.4; darken 8.7, 2.4, 1.2; difference 9.9, 2.4, 1.2. `color_dodge`, `color_burn`, `hard_light`, `soft_light` and the four non-separable modes are still one pixel at a time (soft_light about 190 ms and hue about 72 ms per million pixels). New test: every backend against scalar for every mode, `source_over` and `source_atop`, five coverages, every row length 0..41.
- **The wheel is stripped on purpose**: `pyproject.toml` sets `install.strip = true` (scikit-build-core 1.x already strips by default, older versions did not, and the requirement is `>=0.10`). The stripped `libstb.so` is 1.66 MB and the whole wheel about 1.1 MB.
- **`font::outline` caches the commands per glyph** (per font object, thread-safe, one entry per glyph asked for): parsing a glyph was the costly part of drawing text and the same few glyphs are asked for again and again. The result is the same commands as before; `test_font_outline.cpp` checks that against a fresh font from four threads.
- **Left-to-right text is shaped** (`font::shape`, and with it `draw_text`, `measure`, `render` and the canvas): a line without a
  right-to-left letter used to be one glyph per character; it now runs the font's GSUB (`ccmp`, `locl`, `rlig`, `calt`, `liga`,
  `clig`, `rclt`) and GPOS (`kern`, `dist`, `mark`, `mkmk`) per script run (Latin, Greek, Cyrillic), so "fi" is one glyph
  (cluster 0; `shape_options::ligatures = false` gives two), accents are decomposed by `ccmp` and hung on their letter from the
  font's anchors, and kerning comes from the feature. Fonts without features for the script, and other scripts, are unchanged
  (one glyph per character). **Visible change:** text drawn with a font that has `liga` now shows its ligatures. Output equals HarfBuzz's
  (glyphs, clusters, advances) on random strings of one script; the text is not Unicode-normalised first, and left-to-right words
  inside a right-to-left line are still not shaped. Issue 8 of the novasvg list. Test font `libstb-latin-test.ttf` (`make_latin_test_font.py`).
- `kerning_mode::kern_table` now means the legacy `kern` table only in `font::shape` for every script: the GPOS kerning that the
  shaper computed (Arabic text had it already) is no longer added on top of it.

### Fixed
- **MSVC: `error C3493` in polybind's `dispatch.hpp`** (`'peers' cannot be implicitly captured`): `make_overload` and `make_new_overload` used a local `constexpr bool` in the parameter list of the lambda they return. It is the variable template `detail::has_peers_v<S>` now (polybind 0.6.3, vendored), and the Python binding builds with MSVC.
- **GCC 15: `-Wstringop-overflow` in `match_lut`** (`src/image/tone.cpp`, used by `match_histogram`): a false positive (the table has 256 entries and the loop stops at 255) that GCC reports with `-O3` and LTO from the signed `int` index and the constant limits. The loop runs on `std::size_t` and takes its limits from `t.size()` and `ref.size()`; the result is the same.
- **MSVC: `error C2131` in `bilateral_run`** (a local `constexpr` read inside a lambda in a template). The code no longer names the 8-bit case with a local variable at all: the range of the pixel type comes from `detail_pixel::range<T>`.
- **A uint8 array given to `equalize`, `auto_contrast`, `clahe`, `match_histogram`, `gamma`, `levels`, `unsharp_mask`, `pixelize`, `convert_color`, a morphology function or a filter was silently converted to float32 with values 0 to 255, and the answer was wrong.** Every function that makes a new value now takes an `Image`, a uint8 array or a float32 array, converts nothing (any other dtype, and an array that is not C-contiguous, is a `TypeError`), never changes the argument, and gives back a new value of the kind of the argument and with its shape (`(H, W)` stays `(H, W)`, `(H, W, 1)` stays `(H, W, 1)`). They are registered with polybind's `def_dispatch` (a `const auto&` first parameter). This covers the sixteen functions that have an `*_inplace` form, `median_filter`, `bilateral_filter`, `guided_filter`, `gaussian_blur`, `box_blur`, `convolve`, `threshold`, `otsu_threshold`, `adaptive_threshold`, `canny`, `sobel`, `scharr`, `magnitude`, `to_8u`, `ssim_map`, `histogram`, `warp_affine` and `warp_perspective`.
- **Sanitizer findings in the resize engine** (vendored `stb_image_resize2` code): the encoders stored a packed `int` through an
  `int*` into a byte buffer that is not 4-byte aligned (`coders.inl`), the scalar `STBIR_MOVE_1/2/4` copies did the same with
  `uint32`/`uint64` (`coefficients.hpp`), and the SSE2 half-register macros went through `double*` (`simd_vec.hpp`). They are
  `memcpy` of 4, 8 or 16 bytes (one move instruction after optimisation) and `_mm_loadh_pi` / `_mm_storeh_pi`; the pixels are
  the same. The whole C++ suite now runs clean under AddressSanitizer + UBSan. Also the Debug-build warning `ring_buffer_size set
  but not used` (`sampler.hpp`): the variable exists only in the layout that uses it.
- `color::try_parse` / `from_string`: `hsl()` and `hsla()` are converted in float32, as browsers do, so a value that is a
  .5 tie in exact arithmetic rounds the way Chromium paints it (`hsl(90, 100%, 76.2745098039%)` is now R=195, not 194).

### Tests and tooling
- **The tests build and run on every CI target.** `test_pixel_range.cpp` no longer puts its `UTEST` cases in an anonymous namespace (`UTEST` declares `extern utest_state` where it stands, so the link failed with `undefined reference to (anonymous namespace)::utest_state`). On Windows, `conftest.hpp` sets `NOMINMAX` and `WIN32_LEAN_AND_MEAN` before `utest.h` includes `<windows.h>` (`std::max` and `std::min` did not compile: C2589), and `test_composite_row.cpp` has no variable called `near` any more (an empty macro of `windows.h`: C2513). `test_memory.py` decodes bytes with `Image.decode` (`Image.open` takes a path only), and `test_copy_forms.py`, `test_inplace.py` and `test_new_value_functions.py` use `pytest.importorskip("numpy")`, so the wheel tests also run where numpy is not installed (for example the Windows on ARM wheels for Python 3.9).
- **`tests/cpp/test_common.hpp` is `tests/cpp/conftest.hpp`**: the header every C++ test includes (the guards, `ASSERT_THROWS`, the helpers), named after pytest's `conftest.py`.

## [0.10.0] - 2026-11-09

### Added
- **CSS colours.** `color::from_name` knows all 148 CSS keywords (and `transparent`); `color::from_string` and the new
  `color::try_parse(text, &used)` (no exception, reads a prefix) understand `rgb()`, `rgba()`, `hsl()` and `hsla()` in the
  comma and the space/slash forms, with percentages, `deg`/`grad`/`rad`/`turn` hues and clamping, as CSS does.
- **Porter-Duff operators.** `enum class composite_op` (13 operators) and a last parameter `op` of `image::blend` (Python:
  `CompositeOp`, `Image.blend(..., op=)`, `canvas::image_item::composite(op)` / `CanvasImage.composite(op)`, and for shapes `draw_options::composite`, `canvas::outline_item::composite(op)`, `Image.fill_outline/stroke_outline(composite=)`, `CanvasOutline.composite(op)`: there an operator other than `source_over` acts only where the shape is, by its coverage, so `clear` cuts a smooth hole); `blend_mode::exclusion` (`BlendMode.EXCLUSION`).
- **Geometry.** `outline::arc_to` (the SVG endpoint arc, as cubics), `outline::tight_bounds()` (exact box, curve extremes
  instead of control points), `matrix::map_rect` and `matrix::map(const point*, point*, n)`; in Python `Outline.arc_to`,
  `Outline.tight_bounds`, `Matrix.map_rect`, `Matrix.map_points`.
- **GPOS kerning and positioning for Arabic script runs.** The font's `kern`, `dist` lookups are run
  (single and pair adjustment, contextual and chained contextual lookups, extension lookups), chosen by the
  script's features instead of scanning every pair lookup. Vazirmatn (whose Arabic kerning is a chained
  lookup) now equals HarfBuzz glyph for glyph, advance and offset.
- Marks of one letter are ordered like HarfBuzz does (combining class, shadda first), and a mark without a
  letter takes no room.
- **GPOS mark attachment in `font::shape()` and text drawing.** Marks (harakat) go where the font's `mark` and
  `mkmk` features put them (mark to base, to ligature, to mark); a mark without an anchor keeps the centred
  placement. `shape()` and `draw_text` now agree. Test font `libstb-fa-gpos-test.ttf` (`make_mark_test_font.py`).
- **`shaped_glyph::kind` (`glyph_kind`: `normal`, `notdef`, `line_break`)** tells a line break from a missing
  character, which both have glyph 0. Python: `ShapedGlyph.kind`.
- **`font::shape(text, begin, end)`** shapes a part of the text as part of the whole run (joining, ligatures,
  kerning across the edges). Python: `Font.shape(..., begin=0, end=None)`.
- **`data/`: sample pictures and fonts, and examples and tests that use them.** Four photographs (`camera.png`,
  `astronaut.png`, `chelsea.png`, a real JPEG `rocket.jpg`), an RGBA `badge.png` made by `data/make_badge.py`, and
  Vazirmatn Regular and Bold (Persian, Arabic and Latin; GSUB and GPOS), with their licenses in `data/README.md`
  (the "Lena" image is left out on purpose: it is not redistributable). Every Python example and notebook now works on
  these instead of generated gradients, and the C++ examples run without arguments (`LIBSTB_DATA_DIR` is set by the
  build). New examples: `font_text`, `vector_text`, `limits_and_zlib` and `logging_and_threads` (C++), and
  `13_font_glyphs_and_shape.py`, `14_untrusted_input_and_zlib.py` and `15_logging_threads_simd.py` (Python).
  New tests: `test_sample_data.py` and `test_sample_fonts.py` (Python) and `test_sample_data.cpp`: decoding against
  Pillow, every writer, resizing, alpha, SIMD backends and thread counts on real pictures, and Persian shaping
  against HarfBuzz on the real font (588 random texts, no difference in glyphs or advances).
- **Python: the glyph-index API and `Font.shape`.** `Font.glyph_index(char)`, `glyph_count`, `glyph_info(glyph)`
  (`GlyphMetrics`), `design_metrics` (`DesignMetrics`), `outline(glyph)` (the command tuples `Outline` takes, so
  `Outline(font.outline(g))` works), `glyph_kerning(left, right, mode)`, the static `Font.face_count(source)` and
  `Font.shape(text, *, direction, kerning, ligatures)` (a list of `ShapedGlyph`), all in font units with y up, as in
  C++. Together with `Matrix` and `Image.fill_outline` a vector text renderer can be written in Python. An index past
  the glyphs is "nothing", a negative or oversized one is a `ValueError`. `shape` lets go of the GIL for texts of 512
  bytes or more; the cheap calls keep it. The module docstring and `font.hpp` no longer say the font reader is
  stb_truetype: it is libstb's own and checks its bounds (it has not been fuzzed).
- **`font::shape`**: UTF-8 text to positioned glyphs, in visual order and in font units (y up), for a vector
  renderer that draws glyph outlines itself. It makes the decisions `draw_text` makes (joined letter shapes, GSUB
  ligatures, mirrored brackets, the bidirectional order, kerning) and returns, per glyph (`shaped_glyph`), the glyph
  index, the `cluster` (the byte offset of the first character it stands for, carried through joining, ligatures,
  mirroring and reordering), `x_advance` (kerning folded in) and `x_offset` / `y_offset` (the harakat are centred on
  their letter and stacked, as `draw_text` does but unrounded). `shape_options`: `direction`
  (`text_direction::{automatic, ltr, rtl}`, the paragraph direction), `kerning` (`kerning_mode`) and `ligatures`
  (`false` skips the optional `liga` / `clig` features; `rlig` and the joining shapes always run). A `'\n'` is a glyph 0
  with its own cluster. Nothing about `draw_text` changes. The internal shaper type `shaped_glyph` became
  `visual_glyph` (the public name is now taken) and `bidi::resolve` takes an optional forced direction.
- **Operating system log handlers** (`stb/logging_os.hpp`): `syslog_handler` (POSIX syslog), `android_handler`
  (logcat, the tag is the logger's name unless given), `unified_log_handler` (Apple os_log, the category is the
  logger's name), `debug_string_handler` (Windows `OutputDebugStringW`, UTF-8 converted) and `event_log_handler`
  (Windows Event Log). A class exists only where its facility does, and `STB_LOG_HAS_SYSLOG`, `STB_LOG_HAS_ANDROID`,
  `STB_LOG_HAS_UNIFIED`, `STB_LOG_HAS_DEBUGSTRING` and `STB_LOG_HAS_EVENTLOG` say which (1 or 0). Each maps the levels
  to the five severities of its system and leaves the time and level out of the default pattern, which the system
  adds itself. The library now links `advapi32` on Windows and `log` on Android.
- **WOFF 1.0 fonts.** `font::open` and `font::from_memory` (and Python `Font.open`) read a `.woff` file: a WOFF is a
  TrueType/OpenType font with its tables zlib-compressed one by one, and libstb unpacks it, in memory, with its own
  zlib (`src/font/woff.cpp`) into the font file it holds, which the rest of the font code reads unchanged. A WOFF has
  one face, so `font::face_count` is 1 and an `index` other than 0 is a `decode_error`. A damaged file (a wrong length,
  tables out of order, outside the file or on the same bytes, a table that does not unpack to its `origLength`) is a
  `decode_error`; one that would unpack to more than 512 MiB is a `limit_error`, and no memory is reserved on the word
  of a length field. WOFF2 needs Brotli and is refused with a `decode_error` that says so.
- libstb says what it did and why, through its own loggers: `libstb.decode`, `libstb.encode`, `libstb.resize`,
  `libstb.zlib`, `libstb.font`, `libstb.raster`, `libstb.simd`, `libstb.threads`. At `debug`: one record per call (the
  SIMD backend, the threads a resize uses, the size of a decode, encode or zlib call, glyphs a font lacks). At `warning`:
  only when libstb changed what was asked (NaN or infinite coordinates, a coordinate moved to the limit, an unusable dash
  pattern, a NaN stroke width or miter limit, a thread that could not be started). Silent at the default level, and a
  failure is an exception, never also a record. See `docs/adr/0003-logging-policy.md`.
- `docs/adr/`: architecture decision records for the logging module, its Python bridge and the logging policy.
- Python: libstb's log records go to Python's `logging`. `import libstb` installs a bridge, so `logging.getLogger("libstb")`
  and its children (`libstb.simd`, `libstb.threads`) work like any other logger (same level numbers, same hierarchy; the
  level and handlers are yours to set). `libstb.logging_bridge(False)` removes it and libstb returns to its own output
  (`LIBSTB_LOG`, stderr). While the bridge is on, `LIBSTB_LOG`, if set, still decides what libstb emits.
- `stb/logging.hpp` (`stb::logging`): a logging module modelled on Python's `logging`: `get_logger("libstb.simd")`
  with a tree of dotted names, `logger` (levels with the Python numbers, `propagate`, printf-style `debug` / `info` /
  `warning` / `error` / `critical` built on `stb::sformat`), `handler` (`stream_handler`, `file_handler`,
  `callback_handler`, `null_handler`, or your own class), `formatter` (`%(asctime)s [%(levelname)s] %(name)s: %(message)s`
  patterns), `basic_config`. `logger::add_handler` takes the handler by value and owns it, so no `shared_ptr` shows.
  `LIBSTB_LOG=debug|info|warning|error|critical` sets the level of `libstb`. The registry lives in the library.
  The two messages libstb printed on stderr (a bad `LIBSTB_THREADS` or `LIBSTB_SIMD`) now go through it: with no
  handler they still reach stderr, now as `libstb.threads: ...` / `libstb.simd: ...`, and a program can silence or
  redirect them.
- **Vector outlines (issue #2).** `stb/raster.hpp`: anti-aliased `stb::fill` and `stb::stroke` of a `stb::outline` onto an
  image (`fill_rule`, `stroke_style` with width, `line_cap`, `line_join`, `miter_limit`, dashes and a dash offset,
  `draw_options` with matrix, blend mode and opacity), and the low-level `rasterize_fill` / `rasterize_stroke` that
  report coverage `span`s to a callback (`span_sink`) for your own compositing. `outline::dashed` cuts an outline into
  dashes. The rasterizer and stroker are fixed-point ports of the FreeType algorithms (through plutovg), under
  `src/draw/raster/`, and give the same pixels on every platform: `tests/cpp/test_raster_reference.cpp` checks 319
  scenes against plutovg byte for byte (see `tests/tools/raster_reference/`).
- `stb::canvas::add_outline` (`outline_item`: fill, rule, stroke, cap, join, miter_limit, dash, transform, blend, opacity).
- Python: `Matrix`, `Outline` (builder calls, `commands`, `bounds`, `dashed`, `fill_mask`, `stroke_mask`),
  `Image.fill_outline`, `Image.stroke_outline`, `Canvas.add_outline` / `CanvasOutline`.
- `STB_MIN` / `STB_MAX` (in `stb/export.hpp`): `std::min` / `std::max` that `<windows.h>` cannot break (its `min` and
  `max` macros). Used in `draw.hpp` and the library instead of `(std::min)(...)`.
- `stb/outline.hpp`, the geometry half of the vector-drawing layer (issue #2): `stb::outline` (builder calls
  `move_to`, `line_to`, `quad_to`, `cubic_to`, `close`; whole shapes `add_rect`, `add_rounded_rect`,
  `add_ellipse`, `add_circle`; `add_outline` / `add_commands` with an optional matrix, `transform`,
  `current_point`, `bounds`) and `stb::matrix` (SVG convention, fluent `translate` / `scale` / `rotate` /
  `shear`, `then`, `map`, `inverse`). A glyph outline from `font::outline` goes straight into an outline.
  `point`, `outline_op` and `outline_command` moved from `stb/font.hpp` to this header (same names, `font.hpp`
  includes it). Everything under `src/draw` is now built without FMA contraction, not only `shape.cpp`.
- Glyph-index API of `stb::font`, for vector renderers: `outline(glyph)` (also `outline(glyph, out)` to
  reuse a buffer) as `outline_command`s in font units (`move_to`, `line_to`, `quad_to` for TrueType,
  `cubic_to` for CFF, `close`; y up), `glyph_index(codepoint)`, `glyph_count()`, `glyph_info(glyph)`
  (`glyph_metrics`: advance, lsb, ink box, `has_outline`), `design_metrics()` (`font_design_metrics`:
  `units_per_em`, ascent, descent, line gap, font bounding box), `glyph_kerning(left, right, mode)` with
  `kerning_mode::{none, kern_table, automatic}` (`kern_table` ignores GPOS, `automatic` is what `kerning()`
  uses), and `font::face_count(data | path)` for `.ttc` collections. An index past `glyph_count()` gives an
  empty outline and zero metrics, never an exception. New types `point`, `outline_op`, `outline_command`
  (with `point_count(op)` and `==`). Tests use new synthetic fonts: a TrueType one with curves, a
  composite and GPOS plus `kern`, a CFF one, and a `.ttc` (`tests/data/make_outline_test_fonts.py`).
- `stb::sformat`, `stb::vsformat` and `stb::sformat_to` (`stb/util.hpp`): printf for `std::string`.
  One `vsnprintf` into a 256 byte stack buffer in the common case (one allocation, none for a short
  result), a second exactly-sized one for a longer text; `sformat_to` appends to an existing string
  without a temporary. GCC and Clang check the arguments against the format (`-Wformat`). The
  messages that were built with `std::to_string` chains and an `ostringstream` (resize, image, font,
  zlib, canvas, `color::to_string`, the Python bindings) now use it, with the same texts.
- `stb::thread_count`, `stb::set_threads` and `stb::thread_scope` (Python: `libstb.thread_count`,
  `set_threads`, `with libstb.threads(n):`; environment `LIBSTB_THREADS=auto|off|<n>`): how many
  threads one call may use. `image::resize` / `resizer::resize` now share a big resize between
  threads (the engine's output-row splits) and run a small one on the calling thread. The decision is
  by cost: every extra thread must get about 250 microseconds of work, estimated from a floor of the
  measured single-core speed. The default is automatic (the CPUs the process may use: affinity and a
  Linux cgroup CPU limit); the pixels are byte for byte the same on any number of threads. Threads
  last for the call only (no pool). Internals in `src/util/parallel.hpp` (`threads_for`,
  `run_parallel`, `parallel_for`).
- `stb::rgba_to_premultiplied_argb` and `stb::premultiplied_argb_to_rgba` (issue #1): the conversion
  between straight RGBA and the premultiplied ARGB32 words (`0xAARRGGBB`) that rasterizers such as
  novasvg, plutovg, Cairo, Skia and Qt draw into. Free functions on raw buffers (strides in bytes,
  in place allowed), run by the SIMD backend in use (`avx2`, `sse2` / `neon`, `scalar`), and
  bit-exact with the plain `c * a / 255` and `c * 255 / a` formulas (a colour above its alpha, which
  only invalid input has, wraps modulo 256 like a byte store). Blocks of 32 opaque pixels only swap
  R and B. Tests check every (colour, alpha) pair on every backend; `cmake --build <dir> --target
  stb_bench_premultiply` times them.

### Changed
- **The wheel keeps the C++ SDK in `libstb/sdk/`.** Headers, the shared core and the CMake package moved from
  `libstb/include`, `libstb/lib` and `libstb/cmake` to `libstb/sdk/include`, `libstb/sdk/lib` and
  `libstb/sdk/lib/cmake/libstb`: the same tree `cmake --install` makes, so `sdk` also works as a
  `CMAKE_PREFIX_PATH`. `get_include_dir()`, `get_lib_dir()` and `get_cmake_dir()` return the new places; new
  `get_sdk_dir()` and `libstb --sdk-dir`. The extension's rpath is `$ORIGIN/sdk/lib` (`@loader_path/sdk/lib`) and
  Windows registers `sdk/lib` with `os.add_dll_directory`. The old folders are gone.

- **`Image.to_pil()` no longer copies L and RGBA images**: the Pillow image looks at the pixels of the `Image` (it
  keeps it alive), as `img.numpy()` does. Pillow marks it read-only and copies on its first write, so it never writes
  into the `Image`; a change to the `Image`'s pixels (through `numpy()` or the array it wraps) shows in the Pillow
  image. `img.to_pil().copy()` is independent. LA and RGB are still copied (Pillow stores them at 4 bytes per pixel).
  `from_pil` still copies: Pillow gives its pixels out only as `tobytes()`.
- `stb::stroke_style::dashes` has an initializer, so `stroke_style{width}` no longer is a missing-initializer warning for users.
- Names, so that `path` means a file path everywhere: the vector geometry type is now `stb::outline`
  (`stb/outline.hpp`, `src/draw/outline.cpp`), with `outline_op`, `outline_command`, `outline_item`,
  `canvas::add_outline`; Python `Outline`, `CanvasOutline`, `Image.fill_outline` / `stroke_outline`,
  `Canvas.add_outline`. These names were only in this unreleased section, so nothing released breaks. The
  internal fixed-point type is `detail::fixed_outline`.
- `stb/shaping.hpp` is now `stb/rtl.hpp` (same functions: `shape_for_display`, `has_rtl`, `is_arabic_mark`), so
  that the header is named for what it does (right-to-left text), not "shaping", which also means the font's glyph
  shaping (`shape_glyphs`, `src/font/shaper/`). `stb.h` includes it as before.
- Source layout only, no API change: the encoders and the compressor moved to `src/codec/encode/` (next to
  `decode/`), the glyph rasterizer is `src/font/truetype/glyph_raster.cpp`, the Python outline bindings are in
  `bind_outline.cpp`, and the resizer's SIMD vector header is `src/image/resize/simd_vec.hpp`.

### Fixed
- The Python logging bridge no longer keeps its Python objects alive for ever: an `atexit` hook removes the handler
  and frees them while the interpreter is whole.
- **"nanobind: leaked 1 instances!" at the end of a script** that did `shared = np.from_dlpack(img)` and
  `back = Image.from_dlpack(shared)`. The reference an image keeps to what it views was dropped only while
  `Py_IsInitialized()` was true, which turns false when the interpreter starts to shut down, so the array (and
  through its DLPack capsule the first image) was leaked. It now uses `nb::is_alive()`.
- **Docs: the pixel size of text.** `font::metrics(pixel_height)` and `draw_text(size)` take the height from the
  descent to the ascent (hhea ascent minus descent), not the em, and the header said "em-height". The documentation
  now says so, and says to scale outlines by `size / (ascent - descent)` to match `draw_text` (`size /
  units_per_em` makes `size` the em, which is smaller text in most fonts).
- **Docs: the order of matrix calls.** Each call is applied to a point first, so `matrix().translate(40, 40).scale(3, 3)`
  is "scale, then move"; two snippets of the README had it the other way round.

## [0.9.0] - 2026-11-01

libstb no longer vendors any stb header: the decoders, encoders, resizer and font reader are libstb's
own code, derived from stb's algorithms (see `NOTICE.md`). The C++ core is now a shared library, so
the wheel is 0.55 MB instead of 4.3 MB, there is a `libstb` command line, and the image API gained
blend modes, fills, masks and stacking. Several names changed on the way (see Breaking).

### Breaking
- `image::composite` and `image::composite_in_place` are gone: `blend` replaces
  both and changes the image it is called on (it returns `*this`, so calls chain, and a
  temporary comes back by value: `base.copy().blend(logo, 16, 16)` is the old `composite`).
  In Python `Image.composite` is `Image.blend` and still returns a new image. `blend_mode::normal`
  at opacity 1 runs the same integer kernels as before, so its output is byte for byte the old
  one (the 533-case snapshot of the whole library shows 0 differences).
- the channel count is no longer a bare number anywhere in the public API. A new
  `enum class pixel_format { gray, gray_alpha, rgb, rgba }` (Python: `PixelFormat.GRAY`,
  `GRAY_ALPHA`, `RGB`, `RGBA`) replaces it: `image(w, h, format)`, `image::wrap`,
  `convert(format)`, `load_options::format` (an empty `std::optional` keeps the file's format),
  `image_info::format`, and in Python `Image.open(..., format=)`, `imread(..., format=)`,
  `Image.convert(format)`, `ImageInfo.format`. Python also takes the lower case name
  (`"gray"`, `"gray_alpha"`, `"rgb"`, `"rgba"`); a bare number is a `TypeError`. `channels()` /
  `.channels` stay as the plain count. `iminfo()` now returns `(width, height, format)`, and
  `ImageInfo.channels` is a property.
- the CMake target is `libstb::libstb` (was `libstb::core`), both in the build tree
  (an alias of `stb_core`) and in the installed `find_package(libstb)` package.
- public headers merged by cohesion: `stb/resizer.hpp` is part of `stb/image.hpp`,
  `stb/shape.hpp` and `stb/canvas.hpp` became `stb/draw.hpp`, `stb/env.hpp` and `stb/utf8.hpp`
  became `stb/util.hpp`. `<stb.h>` still includes everything.

### Added
- Command line: `libstb` and `python -m libstb` (argparse, no dependencies). `--version`,
  `--cmake-dir`, `--include-dir`, `--lib-dir`; `info FILE... [--json]`; `convert SRC DST` (format
  from the extension, `--resize WxH|Wx|xH`, `--filter`, `--pixel-format`, `--orient`, `--quality`,
  `--compression`, `--no-rle`); `zlib compress|decompress SRC DST` (`-` is stdin or stdout).
- `image::blend(overlay, x, y, mode, opacity)`: blend modes `normal`, `multiply`, `screen`,
  `overlay`, `darken`, `lighten`, `add` and `difference` (`enum class blend_mode`, Python
  `BlendMode` or the lower case name), and an `opacity` between 0 and 1 that scales the overlay's
  alpha. Works with every channel count and with alpha below and above. Python:
  `Image.blend(overlay, x, y, mode="normal", opacity=1.0)`.
- `image::fill(color, x, y, width, height)` (and `fill(color)` for the whole image): overwrites
  pixels with a colour, clipped to the image, stored in the image's format (gray takes the
  luma, alpha is dropped where there is none). Python: `Image.fill(color, x, y, width, height)`.
- `image::alpha()` (the alpha channel as a gray mask) and `image::with_alpha(mask)` (add or
  replace the alpha channel). Python: `Image.alpha()`, `Image.with_alpha(mask)`.
- `image::hstack` and `image::vstack` (also `Image.hstack`, `Image.vstack`): several images side
  by side or one above the other, with `gap`, `background` and `align` (`enum class align`,
  Python `Align` or `"start"`, `"center"`, `"end"`). The result has colour and alpha if any
  input has.
- `canvas::add_image(image, x, y)` with `.blend(mode)` and `.opacity(o)` on the returned
  `image_item` (Python `Canvas.add_image`, `CanvasImage`). The canvas keeps its own copy, and its
  items (images, texts, shapes) are drawn in the order they were added.
- `pixel_format` helpers: `image::format()`, `Image.format`, `channel_count`, `has_alpha`,
  `pixel_format_name`, `pixel_format_from_name`, `pixel_format_from_channels` (the one place a
  number becomes a format).
- `&&` overloads of `image::convert`, `flatten`, `orient`, `rotate90` and `pad`. When the call
  changes nothing (same channel count, no alpha to flatten, orientation 1, whole turns, no border)
  a temporary or `std::move(img)` hands its pixels back instead of copying them; every other case
  and every error is the same as the `const&` version. The `const&` overloads still copy.
- `include/stb/export.hpp` with the `STB_API` macro (see Changed), the `STB_BUILD_EXAMPLES` CMake
  option (off by default) and `examples/cpp/tour.cpp`: one walk through load, inspect, geometry,
  resize, canvas, masks, stacking and encode.

### Changed
- **The C++ core is a shared library** (`libstb.so`, `libstb.dylib`, `stb.dll`) and the Python
  extension links to it, so a wheel holds one copy of the engine instead of two. The wheel went
  from 4.3 MB to 0.55 MB (the old one shipped an LTO `libstb_core.a` next to an extension that
  already contained the same code). `find_package(libstb)` after `pip install libstb` links C++
  programs to that `libstb.so`, with an rpath, so nothing needs `LD_LIBRARY_PATH`. Linux and
  macOS set `$ORIGIN/lib` / `@loader_path/lib` on the extension; on Windows `stb.dll` is installed
  in `libstb/lib` too and `libstb/__init__.py` registers that folder with `os.add_dll_directory`.
- Public headers mark the exported classes and functions with `STB_API` (`dllexport`/`dllimport` on
  Windows, default visibility elsewhere, empty for a static build or for sources compiled into a
  target). The library is built with `-fvisibility=hidden`, so the decoders, the font reader and
  the kernels are not part of its interface.
- musl (musllinux wheels, or a build on Alpine; CMake detects it from the C library): the Python
  extension carries its own statically linked copy of the core instead of using `libstb.so`.
  nanobind links extensions there with `-static-libstdc++ -static-libgcc`, and a dynamic libstdc++
  crashes on the first C++ exception on musl, so the shared core cannot be used from Python there;
  two C++ runtimes (static in the extension, dynamic in `libstb.so`) cannot pass an exception to
  each other either. `libstb.so` is still installed for C++ programs.
- PNG encoder: the best filtered row is kept while the five filters are tried, instead of filtering
  it a second time (one pass less per row, 216 encodes byte for byte identical). BMP and TGA
  encoding is faster.

### Fixed
- musllinux wheels crashed on the first C++ exception (see the musl entry above).
- Windows: `stb.dll` is found when the extension is imported (copied next to the extension in the
  build tree, `os.add_dll_directory` in the installed package).
- A typo in an `assert` and a stream reference in the JPEG and PNG decoders.

### Removed
- `image::composite` and `image::composite_in_place` (use `blend`).
- `src/third_party/`: no stb header is vendored any more. `NOTICE.md` records the lineage and the
  license.

### Internal (refactor, no behaviour change)
- **Decoders:** `stb_image.h` is split into `src/codec/decode/`, one file per format, with `stream`,
  `inflater`, `jpeg_decoder`, `png_decoder` and `gif_decoder` classes; the callback IO, 16-bit and
  linear loaders and unused setters are removed. 23,680 decodes (every format, damaged files too)
  give the same pixels or the same error as the stb build.
- **Encoders and zlib compressor:** libstb's own code in `src/codec/` (`png.cpp`, `jpeg.cpp`,
  `bmp_tga.cpp`, `deflate.cpp`), written as classes with no global state (the old mutex around
  `stb_image_write`'s globals is gone). Output bytes are unchanged (PNG at every level, JPEG, BMP,
  TGA, zlib), and the JPEG encoder still writes the same bytes as upstream `stb_image_write` v1.16
  built with the same compiler.
- **Resizer:** `stb_image_resize2.h` is split by topic into `src/image/resize/` (api, config, srgb,
  simd, filters, coefficients, coders, decode, horizontal, vertical, scanline, sampler, engine, and
  the three template `.inl` files that upstream produced by including its own header again).
  Declarations of functions that no longer exist (`stbir_set_pixel_callbacks`,
  `stbir_set_user_data`, `stbir_set_pixel_layouts`, the subrect setters), the unused
  `stbir_quick_resize_helper` and the documentation of the removed setters are deleted, which also
  silences the matching `-Wunused-function` warnings.
- **Font reader:** `src/font/truetype/` replaces `stb_truetype.h` and `stb_rect_pack.h` (font file,
  cmap, GPOS / kern kerning, TrueType and CFF outlines, the anti-aliasing rasterizer and the atlas
  packer). Every read is bounds-checked and composite glyphs have a recursion limit. Glyph bitmaps,
  metrics, kerning and atlases are byte-for-byte what stb produced on 150 real fonts (TrueType,
  CFF, collections).
- **Source layout:** `src/core/` is gone. One folder per module: `src/util`, `src/image`,
  `src/codec`, `src/zlib`, `src/font` (with `shaper/`), `src/draw`. Internal headers are included
  relative to `src/` (`"image/simd.hpp"`).
- `include/stb/color.hpp` went from 1051 to 240 lines: string parsing (`from_string`, `from_hash`,
  `from_name`), `to_string`, `blend` and the stream operators moved to `src/draw/color.cpp`, and
  `from_name` looks names up in one table (values still come from the named factories, so each
  color is defined once). 40,000 parse, error-message and blend outputs match the previous header
  byte for byte.
- Decoder cleanup: redundant `this->` and local `stream *s` aliases are gone from the JPEG and PNG
  decoders, local macros became `constexpr` values and inline functions (`zfast_bits`, `fast_bits`,
  `marker_none`, `is_restart`, `is_sof`, `png_type`, `div4`, `float2fixed`, `hdr_buflen`, ...), and
  `typedef` became `using` or a plain `struct`. Data members of the stateful decoder classes
  (`jpeg_decoder`, `png_decoder`, `gif_decoder`, `inflater`) end in an underscore like the rest of
  the project, and cryptic ones got real names (`s_` became `stream_`; in the GIF decoder `w_`,
  `h_`, `pal_` and `lpal_` became `width_`, `height_`, `palette_` and `local_palette_`). The renames
  were made with libclang; 23,680 decoder cases are unchanged.
- Shaper complexity (clang-tidy `readability-function-cognitive-complexity`, no warnings left in
  `src/font/shaper`): `bidi::classify_wide` reads an ordered range table, `arabic::joining_forms`
  uses small join helpers, and the GSUB context engine splits `try_rule` into `match_input`,
  `match_side` and `run_records`, with one `read_rule` instead of two copies of the rule layout
  code. `bidi::resolve` is a class with one method per UAX #9 rule, and `text_shaper::shape_line`
  and `gsub_table::make_plan` are split into steps. Verified over every code point (classification,
  mirroring, joining type), 200,000 random Arabic strings (forms, bidi order and levels) and new
  format 2 GSUB tests that also pass on the old code.
- Move semantics and special members reviewed (clang-tidy `performance-*`,
  `bugprone-use-after-move`, `cppcoreguidelines-special-member-functions`): no use-after-move and no
  avoidable by-value copies were found. `canvas`, `simd_scope` and `font_bytes` now say explicitly
  that they are neither copied nor moved, the polymorphic bases `glyph_source` and `subtable`
  cannot be sliced, and two no-op `std::move` calls are gone.
- The three `thumbnail` overloads and the two `Resizer` constructors share their code, constants
  are snake_case.

### Tests and tooling
- `tests/cpp/test_blend.cpp` and `tests/python/test_blend.py` (blend, fill, masks, stacking),
  `tests/python/test_packaging.py` (one `libstb.so` in the wheel, no `.a`, public symbols exported
  and internal ones hidden, an extension never mixes the two C++ runtimes) and
  `tests/python/test_cli.py`.
- Round-trip tests (`tests/python/test_roundtrip.py`, `tests/cpp/test_codec.cpp`): files go through
  `open`, `write` and `open` for png, bmp, tga and jpeg, in a chain of formats and from a loaded
  ppm; new tests for the `&&` overloads and their errors.
- Development checks that are not tests: `tests/tools/snapshot.py` (byte-for-byte comparison of two
  builds), `tests/tools/decode_snapshot.py` (the decoder corpus), and updated
  `tests/tools/jpeg_vs_upstream.py` and `zlib_fuzz.py`.
- The CI consumer test builds a C++ program against the installed package with `find_package`.

## [0.8.0] - 2026-10-22

### Added
- Drawing text (`4ab53e3`, `15ad30c`): `stb::font::draw_text` and `Image.draw_text` write multi-line
  UTF-8 text onto a 1 to 4 channel image with alpha blending. `text_align` (`left`, `center`,
  `right`) aligns every line to the x you give.
- `stb::color` (`<stb/color.hpp>`, `ededbef`): colours from names, `#hex`, `{r, g, b[, a]}` and
  string literals, and `color::from_value(0xRRGGBB)`. Used by `draw_text` and the canvas.
- Canvas (`stb::canvas`, `Image.canvas`, `1fc491a`, `4201852`, `bcc2e39`): collect texts and
  shapes, drawn together by `finish()`. `add_text` returns an item with its own `.font()`,
  `.size()`, `.color()`, `.align()`, `.bg_color()` and `.padding()`. `add_rect` (with `.radius()`),
  `add_ellipse` and `add_line` return a shape with `.fill()`, `.no_fill()` and `.stroke()`, with
  smooth edges (`6243481`). The API is the same in C++ and Python, and golden-hash tests keep
  their output byte-identical.
- Right-to-left text (Persian, Arabic, Urdu, Hebrew) in `draw_text`, `measure`, `render` and the
  canvas: pass the text as typed, with no `arabic-reshaper` or `python-bidi`. The line is
  ordered with the Unicode bidirectional algorithm (UAX #9, without explicit embeddings and
  isolates), ZWNJ and ZWJ are honoured and brackets are mirrored.
  - Letter shapes and ligatures come from the font's GSUB table for Arabic script: `isol`,
    `init`, `medi`, `fina`, `ccmp`, `rlig` (lam-alef), `calt` and `liga` (so "الله" is the one
    glyph the font draws for it). Lookup types 1 to 7 are read (single, multiple, alternate,
    ligature, context, chaining context in all three formats, extension), with lookup flags and
    GDEF. A font without GSUB but with the Arabic Presentation Forms in its `cmap` is shaped
    through those, and a form it lacks falls back to the plain letter (`cea22ba`, `79fce16`).
  - Marks (harakat) sit over or under their letter by a simple rule, with no room of their own
    (`7c301be`).
  - Checked against HarfBuzz: identical glyph ids on 3,000 random strings, with and without
    marks, on each of Vazirmatn, Noto Naskh Arabic and Noto Sans Arabic. About 0.2 microseconds
    per character, 2.4 times faster than Pillow with raqm for the layout of a 438-character
    paragraph. The GSUB table is parsed the first time right-to-left text is drawn with a font
    (about 0.1 ms); opening a font is as fast as before.
  - The font is untrusted input. Every read is range-checked, the growth of the glyph run and
    the work of the lookups are limited in proportion to the text, and 50,000 damaged fonts
    shaped under AddressSanitizer and UBSan without a crash.
  - Not done: GPOS (kerning is the `kern` table only, marks are not placed by the font's
    anchors, so fonts that depend on GPOS for their shapes, some Nastaliq fonts, look wrong),
    GSUB lookup type 8, `locl` per language, and the Syriac features. Not checked: Hebrew,
    Urdu-specific letters, OpenType-CFF (`.otf`) fonts and B Nazanin.
- `stb::font::shape_glyphs` / `Font.shape_glyphs(text)`: the glyph indices shaping chose, in
  visual order, for diagnostics and tests.
- `<stb/shaping.hpp>`: `stb::shape_for_display`, `stb::has_rtl`, `stb::is_arabic_mark` and
  `stb::is_arabic_mark_below`, the code-point level steps behind the above.
- Tests: white-box tests of the GSUB engine with hand-made tables (every lookup type and
  format, a stage mask, truncated and damaged tables), HarfBuzz reference glyph ids in C++ and
  Python, a live HarfBuzz comparison in Python when `uharfbuzz` is installed (now in the `test`
  extra), a Persian golden hash shared by C++ and Python, and two Vazirmatn subsets under the
  SIL OFL 1.1 in `tests/data` (`make_persian_font.py` rebuilds them).

### Changed
- `Image.canvas` and `Image.draw_text` are nanobind methods, and a font argument of the wrong
  type raises `TypeError` (`fc3aaff`, `402153d`).
- `stb::color` converts implicitly from string literals and brace lists.
- Benchmark report and docs: Chart.js and KaTeX load from cdnjs, brand colours, download buttons
  for the benchmark data, and zero Doxygen and Sphinx warnings (`641561c`, `054ea1f`, `ee3af4f`).

### Fixed
- Windows: a test variable named `small` collided with an `rpcndr.h` macro, and the canvas box
  arithmetic is 64-bit with parenthesized `min`/`max` (`3145a8a`).
- Windows (MSVC): the C++ tests are built with `/utf-8`, so Persian and Arabic text written as
  `"\u0633"` in a narrow string literal stays UTF-8 instead of becoming `?` in the ANSI code page,
  and the shaping tests parenthesize `std::min`/`std::max` against the `windows.h` macros.

## [0.7.0] - 2026-10-17

### Breaking
- CMake names changed (`016551c`, `c76d406`, `3b02769`). Targets `libstb_*` are now `stb_*`:
  `stb_core` (the library; still exported as `libstb::core`), `stb_test`, `stb_test_cpp`,
  `stb_test_python`, `stb_test_cmake`, `stb_docs` (`_cpp`, `_python`, `_index`), `stb_coverage`
  (`_cpp`, `_python`, `_total`), `stb_benchmark` and `stb_bench_*`; the C++ test executable
  `test_libstb_cpp` is now `test_stb_cpp`. The options `LIBSTB_BUILD_TESTS`, `LIBSTB_BUILD_PYTHON`
  and `LIBSTB_BUILD_DOCS` are now `STB_BUILD_TESTS`, `STB_BUILD_PYTHON` and `STB_BUILD_DOCS`.
  Scripts and CI that call the old names must be updated. Not renamed: the package and project
  name `libstb`, `find_package(libstb CONFIG)`, `libstb::core`, `import libstb`, the extension
  module `libstb_py`, and environment variables such as `LIBSTB_SIMD`.

### Added
- `stb::zlib_compress` / `stb::zlib_decompress` (`<stb/zlib.hpp>`; Python: `libstb.zlib_compress`,
  `libstb.zlib_decompress`, `DEFAULT_ZLIB_LEVEL`, `DEFAULT_ZLIB_MAX_BYTES`) (`0088cb8`): zlib streams
  with the PNG compressor and stb_image's inflate. `level` uses zlib's numbering (0 stores, 1 to 9,
  -1 default 6). The output of `zlib_decompress` is bounded by `max_bytes` (a zip bomb is a
  `limit_error` / `LimitError`, never an out-of-memory), the Adler-32 is verified, and both
  directions interoperate with zlib. Compression was 1.2x to 1.9x faster than zlib level 6 with
  0.4% to 3.3% larger output on our samples; decompression is **not** faster than zlib (about
  2.5x slower on very compressible text). Any bytes-like object is accepted in Python and the GIL
  is released.
- `stb::estimate_text` / `stb::estimate_metrics` (Python: `libstb.estimate_text`,
  `libstb.estimate_metrics`): rough text size without a font file, from fixed width tables for
  `sans`, `serif` and `mono` (Liberation metrics, generated by `tools/gen_font_metrics.py`, no font
  bundled). No kerning; CJK and emoji count as 1 em and other non-Latin text is approximated.
- Tests: a real PNG decompression bomb (a valid 0.5 MB file that declares 576 MB), generated on
  demand by `tests/python/pngbomb.py`, checked from Python (`test_png_bomb.py`, with a memray bound)
  and C++ (`test_a_real_png_bomb_is_refused_from_its_header`) (`83226ea`); zlib tests against
  python's `zlib` in both directions, zip bombs and exact `max_bytes` bounds; font estimator
  tests, including agreement with the real Liberation fonts when they are installed.
- `docs/guide.md`: the complete reference that used to be the README (`ec879bb`).
- Documentation pages for the zlib and estimator APIs (Sphinx and Doxygen).

### Changed
- README rewritten as a short landing page: Python first, then C++ with CMake, then which stb
  modules are used and how libstb differs from plain stb in API and performance (`ec879bb`).
- Internal: stb's headers are still compiled in one translation unit (`src/core/image.cpp`); the
  zlib API reaches them through `src/core/zlib_bridge.hpp`, so the compressor and inflater exist
  once. The Python bindings share one `py_buffer` helper (`binding.hpp`).

### Fixed
- The C++ install snippets (`docs/cpp/index-install.txt`, `docs/cpp/mainpage.md`) used
  `GIT_TAG main`, but the default branch is `master`.

## [0.6.0] - 2026-10-16

### Breaking
- `Image.rotate90(turns=1)` (C++: `stb::image::rotate90`) now turns **counter-clockwise**, like
  `numpy.rot90` and Pillow. A negative `turns` turns clockwise. Before, positive meant clockwise.
  `orient()` (EXIF) is unchanged.

### Added
- Image editing API on `Image` and `stb::image`: `crop`, `flip_horizontal`, `flip_vertical`,
  `rotate90`, `transpose`, `orient`, `pad`, `thumbnail`, `convert`, `split`, `Image.merge`,
  `composite`, `flatten`. Every operation returns a new image.
- EXIF orientation support (`exif_orientation`, `orient`).
- Channel and alpha handling (gray, RGB, RGBA conversion and compositing).
- `libstb.imresize(array, width, height, resizer=None)`: ndarray in, ndarray out.
- Runtime SIMD backend selection: `simd_backends()`, `simd_name()`, `set_simd()`, the `LIBSTB_SIMD`
  environment variable (an unknown or unavailable name prints one line on stderr and falls back to
  auto), and a per-thread override: `with libstb.simd("scalar"):` (C++: `stb::simd_scope`).
- Hand-written SSE2 kernels (RGB/RGBA to gray, RGBA over RGB), bit identical to the scalar backend.
- `stb::env()` in `include/stb/env.hpp`: cross-platform, copy-returning environment variable reader
  (uses `_dupenv_s` on MSVC).
- `Image.to_pil()` / `Image.from_pil()`. Pillow is loaded only when these are called
  (`pip install "libstb[pillow]"`). Only 8-bit L/RGBA modes are supported, others raise `TypeError`.
- Examples 08 to 11 (geometry, channels and alpha, EXIF orientation, Pillow) and the notebook
  `04_edit_and_orient`.
- Tests: edit, EXIF, channels, geometry, SIMD, array interface, functional, Pillow conversion,
  garbage collection (`test_gc.py`) and allocation checks with `pytest-memray` (`test_memory.py`).
- `tests/python/test_torch.py`: DLPack in both directions with real torch (CPU). torch is not a
  test dependency: the module is skipped when it cannot be imported.
- Documentation site: `-DLIBSTB_BUILD_DOCS=ON`, then `cmake --build build --target libstb_docs` builds the
  C++ reference (Doxygen), the Python reference (Sphinx) and a landing page into `build/docs/out`.
- Coverage: `cmake --build build --target libstb_coverage` builds an lcov report for the C++ core, a
  coverage.py report for the Python layer, a merged total and a dashboard in `build/coverage` (needs
  `lcov` and `coverage`). The C++ tests compile the core sources into the test executable, so
  coverage is just a few flags on that target; the shipped `libstb::core` and the Python extension are
  unchanged.
- CI: QEMU user-mode job (`emulate`) that checks the fallback to portable SIMD backends on a CPU
  without AVX2 (Nehalem) and the use of AVX2 kernels when available (Haswell).
- CI: native ARM64 runners (Linux and Windows) in the wheel matrix.
- CI: `build-docs` and `build-coverage` jobs in `cmake.yml` (coverage is also sent to Codecov), and a
  `deploy-pages` job in the orchestrator that publishes the docs with the coverage dashboard under
  `/coverage`. The coverage job installs the CPU build of torch so `test_torch.py` runs there.

### Changed
- The scalar backend is compiled without compiler auto-vectorization, so it is really scalar.
- Wheel matrix runs with `fail-fast: false`.
- Python examples, notebooks, tests, benchmarks, README and docs import the package as
  `import libstb as stb` and write `stb.Image`, `stb.imread`, ... (the package name is still `libstb`).
- Python 3.12+ builds use the stable ABI: `wheel.py-api = "cp312"` is set in `pyproject.toml`, giving
  one `cp312-abi3` wheel for 3.12 and newer.
- `pytest-memray` is only required on x86_64 and arm64, and not on Windows. `numpy` is not required
  for the test extra on Windows ARM64 with Python < 3.11; the test modules use
  `pytest.importorskip` for numpy and Pillow.
- Benchmarks: new `imresize` and editing runners (`crop`, `rotate90`, `flip_horizontal`,
  `convert_gray`, `composite`).
- README: image manipulation, EXIF, SIMD diagnosis, memory checks and GC support are documented.

### Fixed
- `nanobind: leaked 1 instances!` at interpreter exit. An `Image` that views a Python object holds a
  reference the GC cannot see, which could form an uncollectable cycle. `Image` now implements
  `tp_traverse` / `tp_clear` and the keep-alive deleter reports the object it holds
  (`image::owner_deleter<D>()` in `image.hpp`).
- Windows build: a test variable named `small` collided with the `small` macro from Windows headers
  (renamed to `tiny`).
- `test_simd.py`: emulator backend detection in an assertion.

## [0.5.0] - 2026-10-07

### Added
- DLPack interop (`Image.from_dlpack`, `__dlpack__`) and image I/O helpers `imread` / `imwrite`.
- Examples `06_imread_imwrite.py` and `07_dlpack.py`, and updated notebooks.
- Tests for DLPack and the functional API.

### Changed
- Legacy DLPack behavior on numpy < 2.1 (read-only views, no `copy=` / `device=` arguments) is
  handled and documented; the affected tests are skipped on those versions.
- README API examples updated.

## [0.4.0] - 2026-10-04

### Added
- Standalone benchmark suite (`benchmarks/`) with its own build system and an HTML report, with
  LaTeX formulas rendered by KaTeX (inlined, so the report stays self-contained).
- Pillow as a test-only dependency, with image format parity tests.
- Exhaustive PNG roundtrip exactness tests (noise, flat, gradient, tiled, sparse, photo-like,
  degenerate sizes, more than 64K deflate tokens), a lossy tolerance test and a JPEG golden test.
- `Font.open()` accepts a file path and uses memory mapping on Unix and macOS.
- Getting Started, resize filters and font rendering example notebooks and the first Python examples
  (`01` to `05`).

### Changed
- Faster font loading (memory mapping, fast integer conversion).
- Faster JPEG encoding on GCC/Clang (`-fno-trapping-math` enables vectorized float to int
  conversion) and a faster PNG encoder in the bundled `stb_image_write.h`. The default PNG
  compression level is 8 (was 6).
- libdeflate was vendored and then removed again within this cycle; the PNG path uses the optimized
  `stb_image_write.h`.
- Lossy tolerances in tests are standardized; benchmarks and `verify.py` use normalized mean
  absolute error (NMAE).
- Documentation states that the optimized JPEG encoder is not guaranteed to be byte-identical across
  compilers and flags (rare rounding ties, for example Apple clang on ARM64 or x86 with `-mfma`).
  A tool, `tests/tools/jpeg_vs_upstream.py`, checks equivalence for identical build settings.

## [0.3.0] - 2026-09-30

### Added
- Python binding: errors map OS error codes to `FileNotFoundError`, `PermissionError` and similar;
  the GIL is released during font rendering (`render_glyph`, `render`, `make_atlas`).

### Changed
- C++ namespace and headers renamed from `libstb` to `stb` (`include/libstb.h` became
  `include/stb.h`, `include/libstb/` became `include/stb/`). The Python package is still `libstb`.
- The abstract encoder hierarchy (`PngEncoder`, `JpegEncoder`, ...) was removed in favor of direct
  methods on the image type (`to_png`, `write_jpg`, ...).
- `save()` was replaced by `write()`; the format is detected from the file extension
  (case-insensitive).
- Resize accepts a filter by name (for example `"cubic"`).
- Documentation clarifies the move-only semantics of `stb::image` and pixel memory ownership, and
  the difference between numpy views and copies.

### Fixed
- Windows: `utest.h` macro collision, and the `NOMINMAX` / `WIN32_LEAN_AND_MEAN` guards in the test
  headers.

## Initial commit - 2026-09-28 (tag `__beta__`)

First state: C++17 core over the stb single-header libraries with image decoding and
encoding (PNG, JPEG, BMP, TGA), resizing with selectable filters, TrueType font rendering, and a
nanobind Python binding.

[Unreleased]: https://github.com/mohammadraziei/libstb/compare/v0.12.3...HEAD
[0.12.3]: https://github.com/mohammadraziei/libstb/compare/v0.12.2...v0.12.3
[0.12.2]: https://github.com/mohammadraziei/libstb/compare/v0.12.1...v0.12.2
[0.12.1]: https://github.com/mohammadraziei/libstb/compare/v0.12.0...v0.12.1
[0.12.0]: https://github.com/mohammadraziei/libstb/compare/v0.11.2...v0.12.0
[0.11.2]: https://github.com/mohammadraziei/libstb/compare/v0.11.1...v0.11.2
[0.11.1]: https://github.com/mohammadraziei/libstb/compare/v0.11.0...v0.11.1
[0.11.0]: https://github.com/mohammadraziei/libstb/compare/v0.10.0...v0.11.0
[0.10.0]: https://github.com/mohammadraziei/libstb/compare/v0.9.0...v0.10.0
[0.9.0]: https://github.com/mohammadraziei/libstb/compare/v0.8.0...v0.9.0
[0.8.0]: https://github.com/mohammadraziei/libstb/compare/v0.7.0...v0.8.0
[0.7.0]: https://github.com/mohammadraziei/libstb/compare/v0.6.0...v0.7.0
[0.6.0]: https://github.com/mohammadraziei/libstb/compare/v0.5.0...v0.6.0
[0.5.0]: https://github.com/mohammadraziei/libstb/compare/v0.4.0...v0.5.0
[0.4.0]: https://github.com/mohammadraziei/libstb/compare/v0.3.0...v0.4.0
[0.3.0]: https://github.com/mohammadraziei/libstb/compare/__beta__...v0.3.0
