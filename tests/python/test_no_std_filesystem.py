"""libstb uses no std::filesystem (ADR-0005): the path type of the public API is stb::path."""

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
# the files that say it in a comment, and the caster that names the type it replaces
ALLOWED = {ROOT / "include" / "stb" / "path.hpp", ROOT / "src" / "bindings" / "python" / "path_caster.hpp"}


def test_include_and_src_do_not_use_std_filesystem():
    found = []
    for folder in ("include", "src"):
        for f in sorted((ROOT / folder).rglob("*")):
            if f.suffix not in {".hpp", ".h", ".cpp"} or f in ALLOWED:
                continue
            for number, line in enumerate(f.read_text(encoding="utf-8").splitlines(), 1):
                if re.search(r"std::filesystem|<filesystem>", line):
                    found.append(f"{f.relative_to(ROOT)}:{number}: {line.strip()}")
    assert not found, "std::filesystem is back:\n" + "\n".join(found)
