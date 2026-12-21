# Roadmap

The order: close what is half done, then make text (the reason to pick libstb) stronger.
Version numbers are targets, not promises.

## 0.13: finish what is open
- [x] `stb/interop/opencv.hpp` (ADR-0007)
- [x] `stb/interop/eigen.hpp` (ADR-0007)
- [ ] `colorspace`, `metrics` and `tone` generic over every pixel type
- [ ] Python: `uint16`, `uint32` and `double` images
- [ ] Golden hashes confirmed on Windows and macOS

## 0.14: text
- [ ] Line wrapping (`max_width`), line spacing, vertical anchor: one options struct
- [ ] Font fallback
- [ ] Text outline and shadow
- [ ] GPOS cursive attachment (lookup type 3)

## 0.15: canvas
- [ ] Linear and radial gradients
- [ ] Save/restore, transform and clip on the canvas
- [ ] Python binding of `font.outline`

## 0.16: formats
- [ ] QOI
- [ ] Animated GIF (all frames, read and write), palette and dithering

## Performance (alongside the releases)
- [ ] Benchmarks of warp, threshold and the rasterizer
- [ ] SIMD for the blend modes that still go pixel by pixel
- [ ] Refresh the benchmark numbers in the docs

## Not planned
AVIF, lazy evaluation and an ImageMagick-like CLI. WebP only on real demand.
