"""Font.family_name / is_bold / is_italic / Font.scan / Font.system_fonts.

libstb-info.ttc (tests/data/make_info_test_fonts.py) has four faces whose name, OS/2 and head tables
differ: regular, bold (with a non-BMP character in the family and a French id 1 that must lose),
italic (id 1 "Info Sans Light", the typographic id 16 "Info Sans" wins), bold italic (Mac Roman names
only, no OS/2 table).
"""

import os
import pathlib
import shutil
import sys

import pytest

import libstb as stb
from libstb import Font

DATA = pathlib.Path(__file__).parent.parent / "data"
INFO = DATA / "libstb-info.ttc"
GRIN = "\U0001F600"


def test_scan_gives_one_entry_per_face_of_a_collection():
    faces = Font.scan(INFO)
    assert faces == [
        stb.FontFaceInfo(0, "Info Sans", False, False, 400, 5, "Info Sans", 400, 400),
        stb.FontFaceInfo(1, "Info Sans " + GRIN, True, False, 700, 4, "Info Sans " + GRIN, 700, 700),
        stb.FontFaceInfo(2, "Info Sans", False, True, 300, 5, "Info Sans Light", 300, 300),
        stb.FontFaceInfo(3, "Caf\u00e9 Sans", True, True, 700, 5, "Caf\u00e9 Sans", 700, 700),
    ]


@pytest.mark.parametrize("make", [str, pathlib.Path, lambda p: p.read_bytes(), lambda p: bytearray(p.read_bytes())])
def test_scan_takes_a_path_or_bytes(make):
    assert len(Font.scan(make(INFO))) == 4


def test_an_opened_face_agrees_with_scan():
    for info in Font.scan(INFO):
        font = Font.open(INFO, index=info.index)
        assert (font.family_name, font.legacy_family_name, font.is_bold, font.is_italic, font.weight, font.width) == (
            info.family_name, info.legacy_family_name, info.bold, info.italic, info.weight, info.width)


def test_a_woff_file_is_read_like_the_font_it_holds():
    (info,) = Font.scan(DATA / "libstb-info.woff")
    assert info == stb.FontFaceInfo(0, "Info Sans " + GRIN, True, False, 700, 4, "Info Sans " + GRIN, 700, 700)
    font = Font.open(DATA / "libstb-info.woff")
    assert font.family_name == info.family_name and font.is_bold and not font.is_italic


def test_scan_refuses_what_is_not_a_font():
    with pytest.raises(stb.DecodeError):
        Font.scan(b"this is not a font at all")
    with pytest.raises(OSError):
        Font.scan(DATA / "no-such-font.ttf")


def test_the_sample_fonts_report_their_weight():
    root = pathlib.Path(__file__).parent.parent.parent / "data" / "fonts"
    (regular,) = Font.scan(root / "Vazirmatn-Regular.ttf")
    (bold,) = Font.scan(root / "Vazirmatn-Bold.ttf")
    assert (regular.family_name, regular.bold, regular.italic) == ("Vazirmatn", False, False)
    assert (bold.family_name, bold.bold, bold.italic) == ("Vazirmatn", True, False)


def test_system_fonts_of_given_folders():
    found = Font.system_fonts([DATA])
    info = [f for f in found if pathlib.Path(f.path).name == "libstb-info.ttc"]
    assert [(f.index, f.family_name, f.bold, f.italic) for f in info] == [
        (i.index, i.family_name, i.bold, i.italic) for i in Font.scan(INFO)
    ]
    assert found == sorted(found, key=lambda f: (f.path, f.index))
    for f in found:
        assert Font.open(f.path, index=f.index).family_name == f.family_name
    assert Font.system_fonts([DATA / "no-such-folder"]) == []


def test_system_fonts_of_this_machine_does_not_raise():
    for d in Font.system_font_dirs():
        assert pathlib.Path(d).is_dir()
    for f in Font.system_fonts():
        assert f.index >= 0


# ---- the cache of Font.system_fonts() (Font.cache_settings / set_cache / cache_file / clear_cache) ----
# A system of our own: the XDG variables make a folder of ours the font folder of the machine and a folder of ours the cache.
linux_only = pytest.mark.skipif(not sys.platform.startswith("linux"), reason="the font folders of the system come from the XDG variables here")


@pytest.fixture
def own_system(tmp_path, monkeypatch):
    fonts = tmp_path / "share" / "fonts"
    fonts.mkdir(parents=True)
    monkeypatch.setenv("XDG_DATA_DIRS", str(tmp_path / "share"))
    monkeypatch.setenv("XDG_DATA_HOME", str(tmp_path / "nothing"))
    monkeypatch.setenv("HOME", str(tmp_path / "home"))
    monkeypatch.delenv("XDG_CACHE_HOME", raising=False)
    before = Font.cache_settings()
    Font.set_cache(enabled=True, directory=tmp_path / "cache")
    yield fonts
    Font.set_cache(enabled=before.enabled, directory=before.directory)


def mine(fonts):
    return [(pathlib.Path(f.path).name, f.index, f.family_name) for f in Font.system_fonts() if pathlib.Path(f.path).parent == fonts.resolve()]


@linux_only
def test_cache_settings_are_read_changed_and_reset(own_system, tmp_path):
    assert Font.cache_settings() == stb.FontCacheSettings(True, str(tmp_path / "cache"))
    assert Font.cache_file() == str(tmp_path / "cache" / "fonts.index")
    assert Font.set_cache(enabled=False).enabled is False  # what is not given stays
    assert Font.cache_settings().directory == str(tmp_path / "cache")
    assert Font.set_cache(directory="") == stb.FontCacheSettings(False, "")  # back to the folder of the platform
    assert Font.cache_file() == str(tmp_path / "home" / ".cache" / "libstb" / "fonts.index")


@linux_only
def test_the_second_run_uses_the_index_and_a_file_that_did_not_change_is_not_read_again(own_system):
    shutil.copy(INFO, own_system / "a.ttc")
    first = mine(own_system)
    assert len(first) == 4
    assert pathlib.Path(Font.cache_file()).is_file()
    assert mine(own_system) == first

    # spoil the file without changing its size or its time: what the index remembers comes back
    target = own_system / "a.ttc"
    stat = target.stat()
    target.write_bytes(b"x" * stat.st_size)
    os.utime(target, ns=(stat.st_atime_ns, stat.st_mtime_ns))
    assert mine(own_system) == first

    assert Font.clear_cache() is True
    assert not pathlib.Path(Font.cache_file()).exists()
    assert mine(own_system) == []  # read for real: it is not a font


@linux_only
def test_a_changed_new_or_removed_file_is_noticed(own_system):
    shutil.copy(DATA / "libstb-latin-test.ttf", own_system / "a.ttf")
    shutil.copy(DATA / "libstb-curves-test.ttf", own_system / "gone.ttf")
    assert len(mine(own_system)) == 2
    shutil.copy(INFO, own_system / "a.ttf")  # another size
    (own_system / "gone.ttf").unlink()
    shutil.copy(DATA / "libstb-cff-test.otf", own_system / "new.otf")
    names = [name for name, _, _ in mine(own_system)]
    assert sorted(set(names)) == ["a.ttf", "new.otf"]
    assert names.count("a.ttf") == 4


@linux_only
def test_off_writes_nothing_and_a_damaged_index_is_ignored(own_system):
    shutil.copy(DATA / "libstb-latin-test.ttf", own_system / "a.ttf")
    Font.set_cache(enabled=False)
    assert len(mine(own_system)) == 1
    assert not pathlib.Path(Font.cache_file()).exists()

    Font.set_cache(enabled=True)
    first = mine(own_system)
    pathlib.Path(Font.cache_file()).write_bytes(b"not an index")
    assert mine(own_system) == first
    assert pathlib.Path(Font.cache_file()).stat().st_size > 64  # written again


@linux_only
def test_folders_of_the_programs_own_never_use_the_cache(own_system):
    shutil.copy(DATA / "libstb-latin-test.ttf", own_system / "a.ttf")
    assert len(Font.system_fonts([own_system])) == 1
    assert not pathlib.Path(Font.cache_file()).exists()
