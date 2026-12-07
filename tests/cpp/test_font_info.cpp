#include <algorithm>
#include <cstdlib>
#include "stb/path.hpp"

#include <fstream>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "conftest.hpp"
#include "stb/draw.hpp"
#include "stb/threads.hpp"
#include "util/file.hpp"

// font::family_name / is_bold / is_italic / scan / system_fonts. libstb-info.ttc
// (tests/data/make_info_test_fonts.py) has four faces whose name, OS/2 and head tables differ:
//   0 "Info Sans"                regular
//   1 "Info Sans" + U+1F600      bold            (a French id 1 comes first in the table and must lose)
//   2 "Info Sans"                italic          (id 1 says "Info Sans Light": the typographic id 16 wins)
//   3 "Cafe Sans" (e acute)      bold italic     (Mac Roman names only, no OS/2: head.macStyle decides)

namespace {

std::string data(const char* name) { return std::string(LIBSTB_TEST_DATA_DIR) + "/" + name; }
std::string sample(const char* name) { return std::string(LIBSTB_DATA_DIR) + "/fonts/" + name; }

const std::string grin = "\xF0\x9F\x98\x80";   // U+1F600
const std::string e_acute = "\xC3\xA9";        // U+00E9

}  // namespace

UTEST(libstb_font_info_tests, test_every_face_of_a_collection_reports_its_own_name_and_style) {
    const std::vector<stb::font_face_info> faces = stb::font::scan(stb::path(data("libstb-info.ttc")));
    ASSERT_EQ(4u, faces.size());
    for (int i = 0; i < 4; ++i) ASSERT_EQ(i, faces[std::size_t(i)].index);
    ASSERT_STREQ("Info Sans", faces[0].family_name.c_str());
    ASSERT_FALSE(faces[0].bold);
    ASSERT_FALSE(faces[0].italic);
    ASSERT_STREQ(("Info Sans " + grin).c_str(), faces[1].family_name.c_str());
    ASSERT_TRUE(faces[1].bold);
    ASSERT_FALSE(faces[1].italic);
    ASSERT_STREQ("Info Sans", faces[2].family_name.c_str());
    ASSERT_FALSE(faces[2].bold);
    ASSERT_TRUE(faces[2].italic);
    ASSERT_STREQ(("Caf" + e_acute + " Sans").c_str(), faces[3].family_name.c_str());
    ASSERT_TRUE(faces[3].bold);
    ASSERT_TRUE(faces[3].italic);
}

UTEST(libstb_font_info_tests, test_every_face_reports_its_weight_and_width) {
    // OS/2 usWeightClass / usWidthClass; face 3 has no OS/2 table, so bold gives 700 and the width is normal.
    const auto faces = stb::font::scan(stb::path(data("libstb-info.ttc")));
    ASSERT_EQ(4u, faces.size());
    const int weight[4] = {400, 700, 300, 700};
    const int width[4] = {5, 4, 5, 5};
    for (std::size_t i = 0; i < 4; ++i) {
        ASSERT_EQ(weight[i], faces[i].weight);
        ASSERT_EQ(width[i], faces[i].width);
    }
}

UTEST(libstb_font_info_tests, test_the_legacy_family_is_name_id_1_and_falls_back_to_the_family) {
    const auto faces = stb::font::scan(stb::path(data("libstb-info.ttc")));
    ASSERT_EQ(4u, faces.size());
    ASSERT_STREQ("Info Sans", faces[0].legacy_family_name.c_str());
    ASSERT_STREQ((std::string("Info Sans ") + grin).c_str(), faces[1].legacy_family_name.c_str());
    ASSERT_STREQ("Info Sans Light", faces[2].legacy_family_name.c_str());  // id 16 says "Info Sans"
    ASSERT_STREQ("Info Sans", faces[2].family_name.c_str());
    ASSERT_STREQ((std::string("Caf") + e_acute + " Sans").c_str(), faces[3].legacy_family_name.c_str());
}

UTEST(libstb_font_info_tests, test_an_opened_face_agrees_with_scan) {
    const auto faces = stb::font::scan(stb::path(data("libstb-info.ttc")));
    for (const stb::font_face_info& info : faces) {
        const stb::font f = stb::font::open(data("libstb-info.ttc"), info.index);
        ASSERT_STREQ(info.family_name.c_str(), f.family_name().c_str());
        ASSERT_EQ(info.bold, f.is_bold());
        ASSERT_EQ(info.italic, f.is_italic());
        ASSERT_STREQ(info.legacy_family_name.c_str(), f.legacy_family_name().c_str());
        ASSERT_EQ(info.weight, f.weight());
        ASSERT_EQ(info.width, f.width());
    }
}

UTEST(libstb_font_info_tests, test_scan_of_bytes_and_of_a_woff_file) {
    const auto bytes = stb::detail::read_file(data("libstb-info.ttc"));
    ASSERT_EQ(4u, stb::font::scan(bytes).size());

    const auto woff = stb::font::scan(stb::path(data("libstb-info.woff")));
    ASSERT_EQ(1u, woff.size());
    ASSERT_EQ(0, woff[0].index);
    ASSERT_STREQ(("Info Sans " + grin).c_str(), woff[0].family_name.c_str());
    ASSERT_TRUE(woff[0].bold);
    ASSERT_FALSE(woff[0].italic);
    const stb::font f = stb::font::open(data("libstb-info.woff"));
    ASSERT_STREQ(woff[0].family_name.c_str(), f.family_name().c_str());
}

UTEST(libstb_font_info_tests, test_a_plain_font_gives_one_entry_and_scan_rejects_what_is_not_a_font) {
    const auto one = stb::font::scan(stb::path(data("libstb-test.ttf")));
    ASSERT_EQ(1u, one.size());
    ASSERT_STREQ("LibstbTest", one[0].family_name.c_str());
    ASSERT_FALSE(one[0].bold);
    ASSERT_FALSE(one[0].italic);
    ASSERT_TRUE(one[0].weight >= 1 && one[0].weight <= 1000);
    ASSERT_TRUE(one[0].width >= 1 && one[0].width <= 9);

    ASSERT_THROWS(stb::font::scan(std::vector<std::uint8_t>{}), stb::decode_error);
    ASSERT_THROWS(stb::font::scan(std::vector<std::uint8_t>(64, 0x41)), stb::decode_error);
    ASSERT_THROWS(stb::font::scan(stb::path(data("no-such-font.ttf"))), stb::io_error);
}

UTEST(libstb_font_info_tests, test_a_cut_off_file_gives_no_name_instead_of_reading_outside_it) {
    auto bytes = stb::detail::read_file(data("libstb-test.ttf"));
    // Every length: scan may give an empty name or throw, never crash (sanitizers watch the reads).
    // A cut file never has a longer name than the whole one.
    const std::size_t whole = stb::font::scan(bytes).at(0).family_name.size();
    for (std::size_t n = 0; n < bytes.size(); n += 7) {
        const std::vector<std::uint8_t> cut(bytes.begin(), bytes.begin() + std::ptrdiff_t(n));
        try {
            for (const stb::font_face_info& f : stb::font::scan(cut)) ASSERT_TRUE(f.family_name.size() <= whole);
        } catch (const stb::decode_error&) {
        }
    }
}

UTEST(libstb_font_info_tests, test_the_sample_fonts_report_their_weight) {
    const auto regular = stb::font::scan(stb::path(sample("Vazirmatn-Regular.ttf")));
    const auto bold = stb::font::scan(stb::path(sample("Vazirmatn-Bold.ttf")));
    ASSERT_EQ(1u, regular.size());
    ASSERT_EQ(1u, bold.size());
    ASSERT_STREQ("Vazirmatn", regular[0].family_name.c_str());
    ASSERT_STREQ("Vazirmatn", bold[0].family_name.c_str());
    ASSERT_FALSE(regular[0].bold);
    ASSERT_TRUE(bold[0].bold);
    ASSERT_FALSE(regular[0].italic);
    ASSERT_FALSE(bold[0].italic);
    ASSERT_EQ(400, regular[0].weight);
    ASSERT_EQ(700, bold[0].weight);
    ASSERT_EQ(5, regular[0].width);
    ASSERT_EQ(5, bold[0].width);
}

UTEST(libstb_font_info_tests, test_dejavu_when_the_machine_has_it) {
    const stb::path dir = "/usr/share/fonts/truetype/dejavu";
    if (!(dir / "DejaVuSans-BoldOblique.ttf").exists()) return;  // not every machine has it
    const auto plain = stb::font::open(dir / "DejaVuSans.ttf");
    const auto bold = stb::font::open(dir / "DejaVuSans-Bold.ttf");
    const auto oblique = stb::font::open(dir / "DejaVuSans-Oblique.ttf");
    ASSERT_STREQ("DejaVu Sans", plain.family_name().c_str());
    ASSERT_STREQ("DejaVu Sans", bold.family_name().c_str());
    ASSERT_STREQ("DejaVu Sans", oblique.family_name().c_str());
    ASSERT_FALSE(plain.is_bold());
    ASSERT_FALSE(plain.is_italic());
    ASSERT_TRUE(bold.is_bold());
    ASSERT_FALSE(bold.is_italic());
    ASSERT_FALSE(oblique.is_bold());
    ASSERT_TRUE(oblique.is_italic());
}

UTEST(libstb_font_info_tests, test_dejavu_styles_that_share_a_family_differ_in_weight_and_width) {
    const stb::path dir = "/usr/share/fonts/truetype/dejavu";
    if (!(dir / "DejaVuSansCondensed-Bold.ttf").exists()) return;  // not every machine has it
    const auto regular = stb::font::open(dir / "DejaVuSans.ttf");
    const auto light = stb::font::open(dir / "DejaVuSans-ExtraLight.ttf");
    const auto condensed_bold = stb::font::open(dir / "DejaVuSansCondensed-Bold.ttf");
    // all three answer to "DejaVu Sans" (name id 16); the weight and the width tell them apart
    ASSERT_STREQ("DejaVu Sans", light.family_name().c_str());
    ASSERT_STREQ("DejaVu Sans Light", light.legacy_family_name().c_str());
    ASSERT_STREQ("DejaVu Sans Condensed", condensed_bold.legacy_family_name().c_str());
    ASSERT_STREQ("DejaVu Sans", condensed_bold.family_name().c_str());
    ASSERT_EQ(400, regular.weight());
    ASSERT_EQ(5, regular.width());
    ASSERT_EQ(200, light.weight());
    ASSERT_EQ(5, light.width());
    ASSERT_EQ(700, condensed_bold.weight());
    ASSERT_TRUE(condensed_bold.width() < 5);
}

UTEST(libstb_font_info_tests, test_system_fonts_of_given_folders_lists_every_face_sorted) {
    const auto all = stb::font::system_fonts({stb::path(LIBSTB_TEST_DATA_DIR)});
    // The folder holds libstb-info.ttc (4 faces), other fonts, and files that are not fonts (skipped).
    int info_faces = 0;
    for (const stb::system_font_info& f : all) {
        if (f.path.name() == "libstb-info.ttc") ++info_faces;
        ASSERT_FALSE(f.path.empty());
    }
    ASSERT_EQ(4, info_faces);
    ASSERT_TRUE(std::is_sorted(all.begin(), all.end(), [](const stb::system_font_info& a, const stb::system_font_info& b) {
        return a.path != b.path ? a.path < b.path : a.index < b.index;
    }));
    // Each entry can be opened as it says.
    for (const stb::system_font_info& f : all) {
        const stb::font font = stb::font::open(f.path, f.index);
        ASSERT_STREQ(f.family_name.c_str(), font.family_name().c_str());
    }
    // A folder that does not exist gives nothing, and the same folder twice gives each face once.
    ASSERT_EQ(0u, stb::font::system_fonts({stb::path(data("no-such-folder"))}).size());
    ASSERT_EQ(all.size(), stb::font::system_fonts({stb::path(LIBSTB_TEST_DATA_DIR), stb::path(LIBSTB_TEST_DATA_DIR)}).size());
}

UTEST(libstb_font_info_tests, test_system_fonts_of_this_machine_does_not_throw) {
    const auto dirs = stb::font::system_font_dirs();
    for (const auto& d : dirs) ASSERT_TRUE(d.is_dir());
    const auto all = stb::font::system_fonts();
    for (const auto& f : all) ASSERT_TRUE(f.index >= 0);
}

// system_fonts scans the files on several threads and puts the answers together in the order of the sorted paths.
UTEST(libstb_font_info_tests, test_system_fonts_gives_the_same_list_on_one_thread_and_on_many) {
    const stb::path dir = stb::path::temp_dir() / "libstb_system_fonts_threads_test";
    dir.rmtree();
    (dir / "nested").mkdirs();
    const char* sources[] = {"libstb-info.ttc", "libstb-latin-test.ttf", "libstb-curves-test.ttf", "libstb-cff-test.otf", "libstb-info.woff"};
    for (int i = 0; i < 60; ++i) {
        const stb::path to = (i % 3 == 0 ? dir / "nested" : dir) / ("copy" + std::to_string(i) + "-" + sources[i % 5]);
        to.write_text(stb::path(data(sources[i % 5])).read_text());
    }
    {  // files that are named like fonts and are not: skipped, on every thread count
        (dir / "broken.ttf").write_text("this is not a font");
        (dir / "empty.otf").write_text("");
    }

    const auto key = [](const stb::system_font_info& f) {
        return std::make_tuple(f.path.str(), f.index, f.family_name, f.legacy_family_name, f.bold, f.italic, f.weight, f.width, f.weight_min, f.weight_max);
    };
    std::vector<stb::system_font_info> one, many;
    {
        stb::thread_scope threads(1);
        one = stb::font::system_fonts({dir});
    }
    {
        stb::thread_scope threads(8);
        many = stb::font::system_fonts({dir});
    }
    ASSERT_TRUE(one.size() > 60u);  // the collection has four faces
    ASSERT_EQ(one.size(), many.size());
    for (std::size_t i = 0; i < one.size(); ++i) ASSERT_TRUE(key(one[i]) == key(many[i]));
    ASSERT_TRUE(std::is_sorted(one.begin(), one.end(), [](const auto& a, const auto& b) { return std::make_pair(a.path, a.index) < std::make_pair(b.path, b.index); }));
    for (const auto& f : one) ASSERT_TRUE(f.path.name() != "broken.ttf" && f.path.name() != "empty.otf");
    dir.rmtree();
}

// A font reached through a link to its folder, or by a link to the file, is listed once, under its real path.
UTEST(libstb_font_info_tests, test_a_font_reached_through_symbolic_links_is_listed_once_under_its_real_path) {
    const stb::path dir = stb::path::temp_dir() / "libstb_system_fonts_links_test";
    dir.rmtree();
    (dir / "real").mkdirs();
    (dir / "real" / "a.ttf").write_text(stb::path(data("libstb-latin-test.ttf")).read_text());
    (dir / "real" / "b.ttc").write_text(stb::path(data("libstb-info.ttc")).read_text());
    if (!(dir / "folder_link").symlink_to(dir / "real")) return;  // links are not allowed here (Windows without the privilege)
    if (!(dir / "file_link.ttf").symlink_to(dir / "real" / "a.ttf")) return;

    // the folder reached by three ways: itself, the link to it, and the folder that holds both
    const std::vector<stb::system_font_info> found = stb::font::system_fonts({dir, dir / "folder_link", dir / "real"});
    const stb::path real = (dir / "real").resolve();
    ASSERT_EQ(1u + 4u, found.size());  // a.ttf has one face and b.ttc four, each once
    for (const auto& f : found) ASSERT_TRUE(f.path == real / "a.ttf" || f.path == real / "b.ttc");
    dir.rmtree();
}

#ifndef _WIN32
#include <fcntl.h>
#include <sys/stat.h>

// The cache of font::system_fonts() (font_cache_settings): a system of our own, whose font folder and cache folder are folders of ours.
namespace {

class fake_system {
public:
    fake_system() {
        stb::path made = stb::path::temp_dir() / "libstb_font_cache_test";
        made.rmtree();
        (made / "share" / "fonts").mkdirs();                // where the fonts are on Linux and the like
        (made / "home" / "Library" / "Fonts").mkdirs();     // and on macOS: only the folder the platform looks in is listed
        root = made.resolve();
        for (const char* name : {"XDG_DATA_DIRS", "XDG_DATA_HOME", "XDG_CACHE_HOME", "HOME"}) {
            const char* old = std::getenv(name);
            saved.emplace_back(name, old ? std::optional<std::string>(old) : std::nullopt);
        }
        setenv("XDG_DATA_DIRS", (root / "share").c_str(), 1);
        setenv("XDG_DATA_HOME", (root / "nothing").c_str(), 1);
        setenv("HOME", (root / "home").c_str(), 1);
        unsetenv("XDG_CACHE_HOME");
        use_cache(true);
    }
    ~fake_system() {
        for (const auto& [name, value] : saved) {
            if (value) setenv(name.c_str(), value->c_str(), 1);
            else unsetenv(name.c_str());
        }
        stb::font::set_cache_settings(stb::font_cache_settings{});
        root.rmtree();
    }
    void use_cache(bool enabled) {
        stb::font_cache_settings s;
        s.enabled = enabled;
        s.directory = root / "cache";
        stb::font::set_cache_settings(s);
    }
    // our font folder, as the library itself finds it through the fake HOME / XDG_DATA_DIRS (so no platform table here)
    stb::path fonts_dir() const {
        for (const stb::path& d : stb::font::system_font_dirs())
            if (d.is_relative_to(root)) return d;
        return {};
    }
    stb::path font(const std::string& name) const { return fonts_dir() / name; }
    void add(const std::string& name, const char* source) const { font(name).write_text(stb::path(data(source)).read_text()); }
    // what system_fonts() finds in our folder (the real fonts of the machine are in the list too)
    std::vector<std::string> found() const {
        std::vector<std::string> out;
        for (const auto& f : stb::font::system_fonts())
            if (f.path.is_relative_to(root)) out.push_back(f.path.name().str() + "#" + std::to_string(f.index) + " " + f.family_name);
        return out;
    }
    stb::path index() const { return root / "cache" / "fonts.index"; }

    stb::path root;
    std::vector<std::pair<std::string, std::optional<std::string>>> saved;
};

}  // namespace

UTEST(libstb_font_cache_tests, test_the_second_run_gives_the_same_list_and_there_is_an_index_file) {
    fake_system sys;
    sys.add("a.ttf", "libstb-latin-test.ttf");
    sys.add("b.ttc", "libstb-info.ttc");
    const auto first = sys.found();
    ASSERT_EQ(5u, first.size());  // one face and four
    ASSERT_TRUE(sys.index().is_file());
    ASSERT_TRUE(stb::font::cache_file().str() == sys.index().str());
    ASSERT_TRUE(sys.found() == first);
}

UTEST(libstb_font_cache_tests, test_a_file_with_the_same_size_and_time_is_not_read_again) {
    fake_system sys;
    sys.add("a.ttf", "libstb-latin-test.ttf");
    const auto first = sys.found();
    ASSERT_EQ(1u, first.size());

    // Spoil the file without changing its size or its time: what the index remembers is what comes back.
    const stb::path::status before = sys.font("a.ttf").stat();
    sys.font("a.ttf").write_text(std::string(std::size_t(before.size), 'x'));
    const struct timespec times[2] = {{time_t(before.mtime), before.mtime_nsec}, {time_t(before.mtime), before.mtime_nsec}};
    ASSERT_EQ(0, utimensat(AT_FDCWD, sys.font("a.ttf").c_str(), times, 0));
    ASSERT_TRUE(sys.found() == first);

    ASSERT_TRUE(stb::font::clear_cache());
    ASSERT_FALSE(sys.index().exists());
    ASSERT_EQ(0u, sys.found().size());  // read for real, it is not a font
}

UTEST(libstb_font_cache_tests, test_a_changed_new_or_removed_file_is_noticed) {
    fake_system sys;
    sys.add("a.ttf", "libstb-latin-test.ttf");
    sys.add("gone.ttf", "libstb-curves-test.ttf");
    ASSERT_EQ(2u, sys.found().size());

    sys.add("a.ttf", "libstb-info.ttc");  // another size
    sys.font("gone.ttf").unlink();
    sys.add("new.otf", "libstb-cff-test.otf");
    const auto second = sys.found();
    ASSERT_EQ(4u + 1u, second.size());  // a.ttf is the collection now (four faces), and the new .otf
    std::size_t from_a = 0, from_new = 0;
    for (const auto& line : second) {
        ASSERT_TRUE(line.rfind("gone.ttf", 0) != 0);
        from_a += line.rfind("a.ttf#", 0) == 0 ? 1 : 0;
        from_new += line.rfind("new.otf#", 0) == 0 ? 1 : 0;
    }
    ASSERT_EQ(4u, from_a);
    ASSERT_EQ(1u, from_new);
    ASSERT_TRUE(sys.found() == second);
}

UTEST(libstb_font_cache_tests, test_a_damaged_index_is_ignored_and_written_again) {
    fake_system sys;
    sys.add("a.ttf", "libstb-latin-test.ttf");
    const auto first = sys.found();
    for (const std::string& damage : {std::string("not an index"), std::string()}) {
        sys.index().write_text(damage);
        ASSERT_TRUE(sys.found() == first);
        ASSERT_TRUE(sys.index().size() > 64);
    }
    // a flipped byte in the body: the checksum catches it
    std::string bytes = sys.index().read_text();
    bytes[bytes.size() - 5] = char(bytes[bytes.size() - 5] ^ 0x55);
    sys.index().write_text(bytes);
    ASSERT_TRUE(sys.found() == first);
}

UTEST(libstb_font_cache_tests, test_off_writes_nothing_and_a_folder_of_the_programs_own_never_uses_it) {
    fake_system sys;
    sys.add("a.ttf", "libstb-latin-test.ttf");
    sys.use_cache(false);
    ASSERT_EQ(1u, sys.found().size());
    ASSERT_FALSE(sys.index().exists());

    sys.use_cache(true);
    ASSERT_EQ(1u, stb::font::system_fonts({sys.fonts_dir()}).size());
    ASSERT_FALSE(sys.index().exists());
}

UTEST(libstb_font_cache_tests, test_settings_round_trip_and_the_default_folder) {
    fake_system sys;
    stb::font_cache_settings s;
    s.enabled = false;
    s.directory = sys.root / "elsewhere";
    stb::font::set_cache_settings(s);
    ASSERT_FALSE(stb::font::cache_settings().enabled);
    ASSERT_TRUE(stb::font::cache_settings().directory.str() == (sys.root / "elsewhere").str());
    ASSERT_TRUE(stb::font::cache_file().str() == (sys.root / "elsewhere" / "fonts.index").str());

    stb::font::set_cache_settings(stb::font_cache_settings{});  // the folder of the platform
#ifdef __APPLE__
    ASSERT_TRUE(stb::font::cache_file().str() == (sys.root / "home" / "Library" / "Caches" / "libstb" / "fonts.index").str());
#else
    ASSERT_TRUE(stb::font::cache_file().str() == (sys.root / "home" / ".cache" / "libstb" / "fonts.index").str());
    setenv("XDG_CACHE_HOME", (sys.root / "xdg").c_str(), 1);
    ASSERT_TRUE(stb::font::cache_file().str() == (sys.root / "xdg" / "libstb" / "fonts.index").str());
    unsetenv("XDG_CACHE_HOME");
#endif
    unsetenv("HOME");
    ASSERT_TRUE(stb::font::cache_file().empty());  // nowhere to put it: the cache is simply not used
    ASSERT_TRUE(stb::font::clear_cache());
}
#endif
