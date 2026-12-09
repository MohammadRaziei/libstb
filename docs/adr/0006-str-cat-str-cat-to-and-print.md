# ADR-0006: `str_cat`, `str_cat_to` and `print` join pieces into text, with no format string

- **Status:** Accepted. Copied from httpp (its ADR-0118) with the namespace and the macro renamed.
- **Date:** 2026-12-10
- **Deciders:** the project owner, who asked for the same `print` that httpp has and for the C++ examples to use it.
- **Source:** `include/stb/str_cat.hpp` (header only, in the umbrella header), `tests/cpp/test_str_cat.cpp`, `tests/cpp/test_str_cat_no_print.cpp`
- **Follows:** ADR-0005 (`stb::path`, also copied from httpp); `sformat` in `stb/util.hpp` (the printf style)

## Context

Building a text of several parts needs either `sformat` (a printf format string; the compiler checks the arguments) or an `std::ostringstream` or `std::cout` chain (verbose, and a stream object per text). libstb has no way to say "these pieces, one after the other", and its C++ examples are full of `std::cout << a << b << "\n"`.

## Decision

1. **Three functions in `stb::`, no format string, nothing between the pieces:**
   - `str_cat(pieces...)` returns one `std::string`.
   - `str_cat_to(out, pieces...)` appends to `out` (the same `_to` meaning as `sformat_to`).
   - `print(pieces...)` joins the pieces, adds one `'\n'` and writes the whole line to `stdout` with one `fwrite`, so the lines of two threads never mix inside a line. A write error is ignored.
2. **How a piece becomes text** (fixed, so a reader does not have to guess): strings, string views, anything convertible to a `string_view` and C strings as their characters (a null `const char*` adds nothing); `char` as that character; `bool` as `true` or `false`; the other integers in decimal; `float`, `double` and `long double` as the shortest `%g` text that reads back as the same value (`1` for 1.0), with `nan`, `inf` and `-inf`; `nullptr` as `nullptr`; anything else that has an `operator<<` for `std::ostream` (pointers, enums, user types) as what that operator writes.
3. **What does not compile, on purpose:** a type with none of these conversions, and `wchar_t`, `char16_t`, `char32_t` and wide C strings. A number or an address must never appear by accident.
4. **Integers** use `std::to_chars`. **Floating point does not**: `std::to_chars` for floating point is not available on the oldest macOS the library targets. The text comes from `snprintf("%.*g")` with the fewest digits, from `digits10` up to `max_digits10`, that `strtod` (`strtof`, `strtold`) reads back as the same value. It follows the C locale of the process, which libstb never changes (as `sformat` does).
5. **`STB_NO_PRINT`:** define it before including the header and `print` is not declared. It is for a program that writes `using namespace stb;` and also has its own `print` or uses `std::print` (C++23): with both visible, `print(some_std_string)` is ambiguous (ADL finds `std::print`). The rest of the header stays. `tests/cpp/test_str_cat_no_print.cpp` is the proof: it compiles only because the macro is defined.
6. **The umbrella header** `stb.h` includes `stb/str_cat.hpp`, so the C++ examples use `stb::print` instead of `std::cout` with no extra include. A number that an example shows with a fixed number of decimals is made with `stb::sformat("%.2f", x)` and passed to `print`: `print` itself never rounds.
7. **Python:** no binding. `str()` and `print()` are the counterpart (an intentional exception to the dual-API rule, like logging).

## Rejected alternatives

- **`std::format` style (`{}`).** Another job: it needs a format language and, before C++20, a vendored library; the owner wanted plain joining. `sformat` stays the formatted style.
- **`sprint`, `concat` or `strcat` as names.** `sprint` reads as `sprintf`, which takes a format; plain `strcat` is a C function that changes its first argument. `str_cat` has the meaning of Abseil's `StrCat` and no clash.
- **A separator (Python's space).** Joining with nothing is what `str_cat` means; a separator would be a separate function.
- **`print` writing piece by piece.** Two threads would mix inside a line; one `fwrite` of the finished line does not.

## Consequences

- A third way to build a text next to `sformat` (printf, compiler-checked) and the logging module. `str_cat` is for joining parts without a format; `sformat` is for widths, precision and padding.
- Floating point has no `.0` and no fixed decimals: `str_cat(1.0)` is `1`. Use `sformat("%.2f", v)` when the shape matters. A `bool` is `true` or `false`, not `1` or `0` as with `std::cout`.
- `print` writes to `stdout` only.
