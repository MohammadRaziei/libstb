#include "font/font_cache.hpp"

#include <cstring>
#include <exception>
#include <mutex>

#include "stb/util.hpp"

#ifndef STB_VERSION_STRING
#define STB_VERSION_STRING "unknown"
#endif

namespace stb::detail::fontcache {

namespace {

constexpr char k_magic[8] = {'L', 'S', 'T', 'B', 'F', 'N', 'T', '\0'};
constexpr std::uint32_t k_format = 1;
constexpr std::uint32_t k_max_entries = 1u << 24;
constexpr std::uint32_t k_max_string = 1u << 20;

std::mutex& settings_mutex() {
    static std::mutex m;
    return m;
}
font_cache_settings& settings_storage() {
    static font_cache_settings s;
    return s;
}

std::uint64_t fnv1a(const unsigned char* p, std::size_t n) {
    std::uint64_t h = 1469598103934665603ull;
    for (std::size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 1099511628211ull;
    return h;
}

// Little endian on every machine, so an index can be shared (a home folder on a network, a container image).
struct writer {
    std::string out;
    void u8(std::uint8_t v) { out.push_back(char(v)); }
    void u32(std::uint32_t v) {
        for (int i = 0; i < 4; ++i) out.push_back(char((v >> (8 * i)) & 0xff));
    }
    void i32(std::int32_t v) { u32(std::uint32_t(v)); }
    void u64(std::uint64_t v) {
        for (int i = 0; i < 8; ++i) out.push_back(char((v >> (8 * i)) & 0xff));
    }
    void i64(std::int64_t v) { u64(std::uint64_t(v)); }
    void str(const std::string& s) {
        u32(std::uint32_t(s.size()));
        out += s;
    }
};

struct reader {
    const unsigned char* p;
    std::size_t n;
    std::size_t pos = 0;
    bool ok = true;

    bool need(std::size_t k) {
        if (!ok || n - pos < k) ok = false;
        return ok;
    }
    std::uint8_t u8() { return need(1) ? p[pos++] : 0; }
    std::uint32_t u32() {
        if (!need(4)) return 0;
        std::uint32_t v = 0;
        for (int i = 0; i < 4; ++i) v |= std::uint32_t(p[pos + i]) << (8 * i);
        pos += 4;
        return v;
    }
    std::int32_t i32() { return std::int32_t(u32()); }
    std::uint64_t u64() {
        if (!need(8)) return 0;
        std::uint64_t v = 0;
        for (int i = 0; i < 8; ++i) v |= std::uint64_t(p[pos + i]) << (8 * i);
        pos += 8;
        return v;
    }
    std::int64_t i64() { return std::int64_t(u64()); }
    std::string str() {
        const std::uint32_t len = u32();
        if (len > k_max_string || !need(len)) {
            ok = false;
            return {};
        }
        std::string s(reinterpret_cast<const char*>(p + pos), len);
        pos += len;
        return s;
    }
};

}  // namespace

font_cache_settings settings() {
    std::lock_guard<std::mutex> lock(settings_mutex());
    return settings_storage();
}

void set_settings(const font_cache_settings& s) {
    std::lock_guard<std::mutex> lock(settings_mutex());
    settings_storage() = s;
}

stb::path default_directory() {
#if defined(_WIN32)
    const std::string base = env("LOCALAPPDATA", "");
    if (base.empty()) return {};
    return stb::path(base) / "libstb" / "cache";
#elif defined(__APPLE__)
    const std::string home = env("HOME", "");
    if (home.empty()) return {};
    return stb::path(home) / "Library" / "Caches" / "libstb";
#else
    const std::string xdg = env("XDG_CACHE_HOME", "");
    if (!xdg.empty()) return stb::path(xdg) / "libstb";
    const std::string home = env("HOME", "");
    if (home.empty()) return {};
    return stb::path(home) / ".cache" / "libstb";
#endif
}

stb::path file_for(const font_cache_settings& s) {
    const stb::path dir = s.directory.empty() ? default_directory() : s.directory;
    return dir.empty() ? stb::path() : dir / "fonts.index";
}

bool stamp(const stb::path& file, std::int64_t& size, std::int64_t& mtime) {
    const stb::path::status st = file.stat();
    if (st.type != stb::path::kind::file) return false;
    size = std::int64_t(st.size);
    mtime = std::int64_t(st.mtime) * 1000000000LL + std::int64_t(st.mtime_nsec);
    return true;
}

index load(const stb::path& file) {
    index result;
    std::string data;
    try {
        if (!file.is_file()) return result;
        data = file.read_text();
    } catch (const std::exception&) {
        return result;
    }
    if (data.empty()) return result;

    reader head{reinterpret_cast<const unsigned char*>(data.data()), data.size()};
    if (!head.need(sizeof k_magic) || std::memcmp(data.data(), k_magic, sizeof k_magic) != 0) return result;
    head.pos = sizeof k_magic;
    if (head.u32() != k_format) return result;
    if (head.str() != STB_VERSION_STRING) return result;  // another version of libstb may read a font differently
    const std::uint64_t payload_size = head.u64();
    const std::uint64_t payload_hash = head.u64();
    if (!head.ok || payload_size != data.size() - head.pos) return result;
    const auto* payload = reinterpret_cast<const unsigned char*>(data.data()) + head.pos;
    if (fnv1a(payload, std::size_t(payload_size)) != payload_hash) return result;

    reader in{payload, std::size_t(payload_size)};
    const std::uint32_t count = in.u32();
    if (count > k_max_entries) return result;
    result.reserve(count);
    for (std::uint32_t i = 0; i < count && in.ok; ++i) {
        std::string path = in.str();
        entry e;
        e.size = in.i64();
        e.mtime = in.i64();
        e.unreadable = in.u8() != 0;
        const std::uint32_t faces = in.u32();
        if (faces > 4096) in.ok = false;
        for (std::uint32_t k = 0; k < faces && in.ok; ++k) {
            font_face_info f;
            f.index = in.i32();
            f.family_name = in.str();
            f.bold = in.u8() != 0;
            f.italic = in.u8() != 0;
            f.weight = in.i32();
            f.width = in.i32();
            f.legacy_family_name = in.str();
            f.weight_min = in.i32();
            f.weight_max = in.i32();
            e.faces.push_back(std::move(f));
        }
        if (in.ok) result.emplace(std::move(path), std::move(e));
    }
    if (!in.ok || in.pos != in.n) {
        result.clear();  // a damaged index is not trusted in part
    }
    return result;
}

bool store(const stb::path& file, const index& entries) {
    writer body;
    body.u32(std::uint32_t(entries.size()));
    for (const auto& [path, e] : entries) {
        body.str(path);
        body.i64(e.size);
        body.i64(e.mtime);
        body.u8(e.unreadable ? 1 : 0);
        body.u32(std::uint32_t(e.faces.size()));
        for (const font_face_info& f : e.faces) {
            body.i32(f.index);
            body.str(f.family_name);
            body.u8(f.bold ? 1 : 0);
            body.u8(f.italic ? 1 : 0);
            body.i32(f.weight);
            body.i32(f.width);
            body.str(f.legacy_family_name);
            body.i32(f.weight_min);
            body.i32(f.weight_max);
        }
    }
    writer out;
    out.out.append(k_magic, sizeof k_magic);
    out.u32(k_format);
    out.str(STB_VERSION_STRING);
    out.u64(body.out.size());
    out.u64(fnv1a(reinterpret_cast<const unsigned char*>(body.out.data()), body.out.size()));
    out.out += body.out;

    try {
        if (!file.parent().mkdirs()) return false;
        file.write_text_atomic(out.out);  // a file of its own, then renamed over the index
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

}  // namespace stb::detail::fontcache
