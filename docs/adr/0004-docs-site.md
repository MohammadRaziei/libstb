# ADR-0004: The documentation site is built like httpp's: `docs/site`, one page per concept, examples as real files

- **Status:** Accepted
- **Decided by:** the project owner ("look at how docs work in httpp; it should be the same for libstb": drop the old `docs/`, copy httpp's, rename, then fix the rest)

## Context

libstb had a Docusaurus home page and guide, a Doxygen (C++) and a Sphinx (Python) reference built by CMake targets (`stb_docs*`), snippets in `docs/snippets/` run by ctest, and a guide copied in by `prepare.py sync`. httpp, the sister project, has one site in `docs/site/` with a different, simpler routine, and the owner wants one routine for both.

## Decision

- The site is `docs/site/` (Docusaurus). One page per concept; the code on a page follows a language switch in the top bar (`languages.json`), and each page ends with an "API at a glance" table (`Differ`).
- The code lives in `examples/<topic>/<lang>/main.<ext>` with a `README.md` in `examples/<topic>/`, never pasted into a page. `scripts/prepare.py check` fails when a topic lacks a language or a README, or has no page of its name.
- `tests/python/test_examples.py` runs every example in a clean folder with only the files its README names (`Inputs:`), builds the C++ one with the CMake recipe read from the install page, and requires the same printed text and the same bytes from both languages. A topic whose README says `Python only:` (NumPy, Pillow, DLPack) has no C++ twin.
- **The pictures and the printed output on the pages are made in CI, never committed.** `scripts/prepare.py figures` runs every Python example, keeps the pictures it writes to `out/` in `static/img/examples/<topic>/` and its printed text in `src/generated/outputs.json` (both ignored by git), and the page shows them (`Compare`, and the Output block under the main example). The test checks that every picture a page asks for is one the example writes.
- The CI job `build-docs` (in `cmake.yml`) runs the check, the examples test, the type check and the build, and uploads the result as `cmake-documentation`. The orchestrator's `deploy-pages` publishes it with the coverage dashboard under `/coverage`. There is no separate `pages.yml` (as httpp has): two workflows deploying to one Pages site would overwrite each other, and the coverage dashboard would be lost.
- `docs/guide.md`, `docs/adr/` and `docs/images/` stay where they are, because the README, the changelog, the source comments and the tests link to them.
- Benchmarks are a chapter of the docs (`docs/benchmarks/`: overview, method, decoding, encoding, resizing, editing, scaling, fonts, install-size), one page per section of `benchmarks/outputs/benchmark.json`, drawn by libstb's own components (`src/components/benchmarks/Sections.tsx`). httpp's `Bench` component draws httpp's result format and was not reused.

## Rejected alternatives

- **Keep Doxygen and Sphinx beside the site.** httpp has no reference of this kind, the routine is meant to be the same, and the two builds needed apt packages and a built extension. The cost is that there is no API reference and no `ApiLink` for now.
- **Copy httpp's `pages.yml`.** It would replace the coverage deploy (see above).

## Consequences

- 32 topics, eight chapters: Image, Font, Canvas, Processing, zlib, Runtime, Interop (three Python-only topics, named by `Python only:` in their README) and Benchmarks. A few corners (`Resizer`, `convolve`, `guided_filter`, the Sobel and Scharr gradients, EXIF writing) have no page; the guide and the README describe them.
- The `docs` job installs libstb with the `numpy` and `pillow` extras, because the Interop topics and `components` need them; the test skips those topics where the packages are missing.
- The numbered scripts of `examples/python/` and `examples/cpp/` are removed, because every one has a topic now.
- The home page, the colours (`src/css/tokens.css` keeps libstb's token names for the benchmarks page; `custom.css` is httpp's) have not been checked in a browser here.
- The git history keeps the old `docs/` (Doxygen, Sphinx, snippets, `make_showcase.py`, the old home page).
