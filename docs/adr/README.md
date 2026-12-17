# Architecture decision records

One short file per decision that is costly to reverse or easy to forget the reason for. A record is
never rewritten when the decision changes: a new one is added and the old one is marked
*Superseded by ADR-nnnn*.

| ADR | Decision | Status |
| --- | --- | --- |
| [0001](0001-own-logging-module-shaped-like-pythons.md) | libstb has its own small logging module, shaped like Python's `logging` | Accepted |
| [0002](0002-python-logging-bridge.md) | In Python, libstb's records go to the `logging` module through a bridge installed at import | Accepted |
| [0003](0003-logging-policy.md) | What libstb logs, at which level, and what it never logs | Accepted |
| [0004](0004-docs-site.md) | The documentation site is built like httpp's: `docs/site`, one page per concept, examples as real files | Accepted |
| [0005](0005-own-path-type.md) | libstb has its own path type, `stb::path`, copied from httpp, and uses no `std::filesystem` | Accepted |
| [0006](0006-str-cat-str-cat-to-and-print.md) | `stb::str_cat`, `str_cat_to` and `print` join pieces into text with no format string, copied from httpp; the C++ examples use `print` | Accepted |
| [0007](0007-interop-rules-and-core.md) | Rules for connecting libstb to other libraries (RGB always, `from_`/`wrap_` say copy or view, a view keeps its owner, adapters are optional headers), and the core they stand on: `permute`, `swap_red_blue`, `from_pixels`, `copy_to` | Accepted |
