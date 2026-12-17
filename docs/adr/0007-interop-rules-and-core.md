# ADR-0007: Rules for connecting libstb to other libraries, and the core they stand on

- **Status:** Accepted
- **Date:** 2026-12-13
- **Deciders:** the project owner ("the most principled way": rules first, then the core, then the adapters)

## Context

An image has to move between libstb and OpenCV (`cv::Mat`), Eigen, a raw `std::vector`, Windows bitmaps and cameras. Written by hand each time this is a `cvtColor` for the channel order, an `isContinuous()` and a `clone()` for padded rows, and a `shared_ptr` with a deleter to keep the memory alive. If the adapters were written first, each would carry its own copy of these three pieces, and each would settle in its own way what is a copy, what is a view and who owns the memory.

## Decision

**Rules** (for every present and future bridge, C++ and Python):

1. **The order of channels is RGB (RGBA), always.** libstb never swaps behind the caller's back: a BGR source is converted with `swap_red_blue()` or `permute()`, said in the code.
2. **The name says whether pixels are copied.** `from_x` / `copy_to` copy and the result owns its pixels. `wrap_x` / `view_x` do not copy and view memory that someone else owns. A view is never made by an implicit conversion (an `image` is move-only and "never copies behind your back", and an implicit view hides a lifetime). The one implicit conversion of libstb is `stb::path` from a `std::filesystem::path` (ADR-0005), which is a value.
3. **A view keeps its owner alive.** A `wrap_x` puts what owns the memory (a `cv::Mat`, a Python reference) in the `keep_alive` of `wrap()`, or, where that is not possible, its comment says in one line that the memory must outlive the view.
4. **The core includes no other library, and an adapter is an optional header.** An adapter lives in `include/stb/interop/<library>.hpp`, includes the library itself, is not included by `stb.h`, and is tested only where the library is found (`find_package(... QUIET)`). Whoever does not include it depends on nothing. The exception is a conversion that needs no type of the library, as `stb::path` does (a template over `generic_u8string()`); that goes in the core.

**The core**, which every adapter stands on and which needs no library:

| name | what it does |
|---|---|
| `permute_channels(dst, dst_stride, src, src_stride, width, height, src_channels, order, dst_channels)` | on raw buffers: output channel k is input channel `order[k]` (the `a[..., order]` of NumPy). Strides in bytes, in place allowed, runs on the SIMD backend in use |
| `image8u::permute(order)` | the same on an image: a new image with `order.size()` channels |
| `image8u::swap_red_blue()` | RGB <-> BGR and RGBA <-> BGRA: `permute({2, 1, 0})` / `permute({2, 1, 0, 3})`; gray and gray_alpha come back as a copy |
| `image8u::from_pixels(width, height, format, data, stride = 0)` | a copy of memory whose rows are `stride` bytes apart (0 = packed): a padded row, a DIB, a `cv::Mat` that is not continuous |
| `image8u::copy_to(dst, stride = 0)` | the pixels written the other way, the gap between the rows left alone |

**Names.** `stride` is in bytes and means what it already means in `premultiplied_image::wrap` and `rgba_to_premultiplied_argb`. `from_pixels` is to raw pixels what `decode` is to encoded bytes. `copy_to` is the `std::copy` of the standard library: a `to_x` of libstb (`to_png`) returns a value, and this returns nothing. `permute` is the word of NumPy and PyTorch for reordering along an axis (here repeats and drops are allowed too, as in `a[..., order]`). `swap_red_blue` is spelled out, as the kernel it is built on already is, instead of an acronym.

**How it is fast.** The kernels are the three-fold set of `kernels.hpp` (plain, AVX2 target attribute, auto-vectorisation off), with the same bytes on every backend (the tests compare them). 4 -> 4 channels is one 32-bit word per pixel with the shifts fixed per call, so the compiler vectorises any order with no table; 3 -> 3 is instantiated for the six orders; 4 -> 3 has a byte shuffle (`pshufb`) on AVX2; every other pair is a loop with the channel counts fixed at compile time.

**What is not added.** `size()`, `size_bytes()`, `stride()` and `begin()` / `end()` already are on `mat`, and a `to_vector()` would be `std::vector(img.begin(), img.end())`. There is no in-place `permute()` on an image until a measurement asks for one (`permute_channels` does it on a buffer when `dst == src`).

## Consequences

- The next adapters (`stb/interop/opencv.hpp`, `eigen.hpp`) are a few lines each: `from_mat` is `from_pixels` and `swap_red_blue`, `wrap_mat` is `wrap` with the `cv::Mat` in `keep_alive`.
- A bridge that cannot follow a rule (a library that is BGR with no way to change it, a view that cannot keep its owner) says so in its documentation instead of bending the rule.
- Python has the same rules: `to_pil()` / `from_pil()` copy, `numpy` views. `permute`, `swap_red_blue`, `from_pixels` and `copy_to` are not in the Python API yet: NumPy already slices and reverses channels there (`a[..., ::-1]`).
