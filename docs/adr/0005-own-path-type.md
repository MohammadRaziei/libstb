# ADR-0005: libstb has its own path type, `stb::path`, copied from httpp, and uses no `std::filesystem`

- **Status:** Accepted
- **Date:** 2026-12-07
- **Deciders:** the project owner ("copy httpp::path into libstb, only into libstb")

## Context

The public API took `std::filesystem::path` in 56 places (`image::open`, `image::write*`, `loader`, `font::open`, `font::scan`, `font::system_fonts`, `logging::file_handler`). It is a different shape from what the Python side shows (`pathlib.Path`), it cannot be built on macOS before 10.15 without a deployment-target workaround, and httpp, libstb's sibling, already has a pathlib-shaped path (`httpp::path`, its ADR-0054) with tests of its own.

## Decision

- `include/stb/path.hpp` and `src/util/path.cpp` are `httpp::path` and `httpp::temp_path`, copied with `cp` and `sed` (namespace `stb`, `STB_API`, `STB_PATH_CWD`), with the text half of the code on Windows in `src/util/windows_text.hpp`. A path is UTF-8 text with `/` as the separator on every platform, and on Windows every call goes through the wide API.
- Left out of the copy: `path::reader` (reading a file by offset, for httpp's file server) and `file_lock`. libstb has no use for them.
- Every `std::filesystem::path` of `include/`, `src/`, the bindings, the tests and the examples is `stb::path` (one test makes symbolic links, which `stb::path` cannot, and includes `<filesystem>` for that alone). A `std::string` or a `const char*` converts to it implicitly, so `image::open("a.png")` reads as before. There is no constructor from `std::filesystem::path` and no alias: a caller that has one writes `.string()`.
- `src/` and `include/` do not include `<filesystem>`. `tests/python/test_no_std_filesystem.py` fails when one of them does.
- The Python bindings take `str`, `bytes` or `os.PathLike` and return `pathlib.Path`, as before; `include/stb/nanobind/path.hpp` is nanobind's `stl/filesystem.h` caster made for `stb::path`; it is installed with the SDK, so a binding built on libstb includes it instead of keeping its own copy.
- `font::system_fonts` walks the folders with `iterdir`, `stat` and `resolve` (symbolic links to folders are followed, 8 levels deep at most). `resolve()` of a path that does not exist is empty, where `weakly_canonical` kept it: the code keeps the unresolved path in that case.

## Consequences

- The signature of the public API changes, so the next release is a minor one (0.12.0).
- The tests of `httpp::path` came along (41 cases) and run on the Linux, macOS and Windows jobs. The Windows half of `path` was written without a Windows machine in httpp, so this is its first test there.
- `std::filesystem::path` is no longer accepted without a conversion. That was the point.

## Amendment (2026-12-13): `stb::path` converts from a `std::filesystem::path` without including `<filesystem>`

The line "There is no constructor from `std::filesystem::path` ... a caller that has one writes `.string()`" gave no reason of its own: it followed from keeping `<filesystem>` out of the headers (the macOS 10.15 deployment target) and from the path being a copy of `httpp::path`. A constructor that needs no `<filesystem>` meets both, so it is added:

- `stb::path` has a constructor template for any type with `generic_u8string()` (which `std::filesystem::path` has), enabled by SFINAE and instantiated only where the caller has such a type. `include/` and `src/` still include no `<filesystem>` and use no `std::filesystem` code, and `test_no_std_filesystem.py` still holds.
- It reads `generic_u8string()`, not `string()`: on Windows `string()` is in the local code page and loses a non-ASCII name, where `stb::path` is UTF-8 with `/`. In C++20 the result is a `std::u8string`, so the bytes are copied instead of converted.
- The conversion is implicit, as the one from `std::string` is: a path is a value, and the conversion costs one string and leaves no view behind. There is still no alias, and the type of the API is still `stb::path`.
- `stb::path` now differs from `httpp::path` by this one constructor; httpp can take it the same way.

