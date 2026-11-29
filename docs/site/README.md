# libstb docs site

One page per concept. The code on every page switches between Python and C++ with the control in the top bar.

## Run

```bash
cd docs/site
npm install
npm start          # dev server; runs scripts/prepare.py first
npm run build      # static site in build/
```

`scripts/prepare.py` needs only the Python standard library. It builds `src/generated/snippets.json` from the files in `../../examples/<topic>/<lang>/main.<ext>`, fails when an example exists in one language only or has no `README.md`, and copies the benchmark digest `benchmarks/outputs/benchmark.json` for the benchmarks page and the lesson bars.

## Test the examples

```bash
pip install .                                      # from the repository root
python -m pytest tests/python/test_examples.py     # python and cpp (cpp needs CMake; it is skipped without)
```

It runs every example in a temporary folder and compares the pictures with what its page says; the C++ ones are built with the CMake recipe of `docs/install.mdx` and must produce the same files as the Python ones. A new example needs a check in that file.

## Components

The ones of httpp's site, used as they are: `Lang` (the code of a topic, with the language switch and, under the main example, what it printed), `Only` (text for one language), `Differ` (the "API at a glance" table with language tabs), `Grid` (a table with a header row, cells may hold `code` and links: `<Grid head={["A", "B"]} rows={[["x", "`y`"]]} />`; use it for every table without a language-specific cell, and one `<Grid>` per language inside `<Only>` for those with one) and `LangSwitch`. libstb adds `Compare` (a row of the pictures an example wrote) and `Bench` (the bars of the benchmark digest in a lesson). httpp's own `Bench` draws the results of its server benchmark, a data shape libstb does not have, so it is not part of this site.

## Add a lesson

1. Add `examples/<topic>/python/main.py`, `examples/<topic>/cpp/main.cpp` and `examples/<topic>/README.md`, where `<topic>` is the name of the page with `_` for `-` (`resize.mdx` is `resize`). Same job in both languages, plus a check in `tests/python/test_examples.py`. The README says what it does, how to run it and links to the page; it does not repeat the code. More files in the topic (`examples/<topic>/python/verified.py`, ...) are extras that the page shows below the main one with `<Lang name="<topic>" file="verified" />`; an extra may exist in one language only.
2. Add `docs/<area>/<page>.mdx`, use `<Lang name="<topic>" />` for the code and `<Only lang="cpp">...</Only>` for text that applies to one language. Do not put a heading inside `<Only>`: the table of contents would list it for the other language too. End the page with an "API at a glance" section made with `<Differ rows={[...]} />`.
3. Add the page id to `sidebars.ts`.

Pictures that a page shows are the output of its example and are made in CI, not committed: `python3 scripts/prepare.py figures` (part of `all` when libstb can be imported) runs every Python example and keeps its `out/*.png|jpg` in `static/img/examples/<topic>/` and its printed text in `src/generated/outputs.json`. A page asks for `img/examples/<topic>/<name>.png`, and the test checks that the example writes it. The printed text of the main example is shown under it as Output, and the C++ example must print the same text.

The README of a topic has an `Inputs:` line (`Inputs: none` for no file) naming the files of `data/images` or `data/fonts` the example reads, and, for a topic without a C++ twin, a `Python only: <why>` line.

## Add a language

One line in `languages.json` and a `<lang>/main.<ext>` file in each topic of `examples/`.

## In CI

The `build-docs` job does not rely on the `prebuild` hook: it runs `prepare.py check` first (fail fast), then, after `pip install` of the libstb it just built and the examples test, `prepare.py snippets`, `bench` and `figures` as one step of their own, and builds with `npx docusaurus build`. A failing example therefore fails that step, with the example's own output, and not a later build.

## Publishing

The CI job `build-docs` (`.github/workflows/cmake.yml`) builds the site with `DOCS_URL` and `DOCS_BASE_URL` taken from the repository, and the orchestrator's `deploy-pages` job publishes it, with the coverage dashboard under `/coverage`, at https://mohammadraziei.github.io/libstb/ (ADR-0004). Set Settings, Pages, Source: "GitHub Actions" once, or the address keeps answering 404. Locally the site is at http://localhost:3000/libstb/. There is no separate Pages workflow: two workflows deploying to one site would overwrite each other.

## The Benchmarks chapter

`docs/benchmarks/*.mdx`: overview, method, decoding, encoding, resizing, editing, scaling, fonts, install-size. The text is MDX; the numbers, charts and tables are drawn by `src/components/benchmarks/Sections.tsx` (one component per page) from `benchmarks/outputs/benchmark.json`, which `benchmarks/report/gather.py` writes. The lesson bars (`src/components/Bench.tsx`) read the same file. Colours come from `src/css/tokens.css`. A section the data does not have yet (a new operation) needs a page here and an entry in `sidebars.ts`. The charts are drawn in the browser, so they are not in the static HTML.

## Not done yet

- No Doxygen (C++) or Sphinx (Python) reference and so no `ApiLink`; `docs/guide.md` is on GitHub only.
- Corners without a page of their own: `Outline` methods beyond the ones shown, `Loader` options beyond the ones shown, `imresize`; the guide and the README have them.
