# Roadmap

The order: close what is half done, then make text (the reason to pick libstb) stronger.
Version numbers are targets, not promises.

## 0.13: finish what is open
- [x] `stb/interop/opencv.hpp` (ADR-0007)
- [x] `stb/interop/eigen.hpp` (ADR-0007)
- [x] `colorspace`, `metrics` and `tone` generic over every pixel type
- [x] Python: `uint16`, `uint32` and `double` images
- [ ] Golden hashes confirmed on Windows and macOS

## 0.14: text
- [x] Line wrapping (`max_width`) and line spacing
- [ ] Vertical anchor of a text
- [x] Font fallback
- [ ] Text outline and shadow
- [ ] GPOS cursive attachment (lookup type 3)

## 0.15: canvas
- [ ] Linear and radial gradients
- [ ] Save/restore, transform and clip on the canvas
- [ ] Python binding of `font.outline`

## 0.16: formats
- [ ] QOI
- [ ] Animated GIF (all frames, read and write), palette and dithering

## Denoising (on the way to BM3D)
- [x] BM3D, fast profile (hard-threshold stage only)
- [ ] Noise: adding Gaussian noise (for tests and benchmarks) and estimating sigma
- [ ] Non-local means (with an integral image) as the first, cheaper denoiser
- [ ] BM3D, normal profile (Wiener stage), then superpixel-guided variants

## More after these
- [ ] CFF subsetting and static instancing of variable fonts, WOFF2
- [ ] Distance transform and SDF, image pyramid, dithering
- [ ] COLR/CPAL colour fonts, justify and ellipsis, `paragraph` with spans

## Performance (alongside the releases)
- [ ] Benchmarks of warp, threshold and the rasterizer
- [ ] SIMD for the blend modes that still go pixel by pixel
- [ ] Refresh the benchmark numbers in the docs

## Not planned
AVIF, lazy evaluation and an ImageMagick-like CLI. WebP only on real demand.
