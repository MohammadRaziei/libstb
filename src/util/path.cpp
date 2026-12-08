#include "stb/path.hpp"

#include "stb/util.hpp"


#include <algorithm>
#include <cctype>
#include <cerrno>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <random>
#include <stdexcept>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#ifndef SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE // older SDKs and MinGW headers lack it
#define SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE 0x2
#endif
#else
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace stb {

std::string path::clean(std::string text) {
#ifdef _WIN32
    for (auto& c : text) if (c == '\\') c = '/';
#endif
    std::string out;
    out.reserve(text.size());
    for (char c : text) {
        if (c == '/' && !out.empty() && out.back() == '/') continue; // repeated separators
        out += c;
    }
    while (out.size() > 1 && out.back() == '/' && !(out.size() == 3 && out[1] == ':')) out.pop_back();
    return out;
}

#ifdef _WIN32

// ---- Windows (wide API; written without a Windows machine to run it on) ---------------------------------------

namespace detail {

// The text of the library is UTF-8 everywhere (paths, environment variables), and the Windows functions that take or give a string in the code
// page (the narrow ones) cannot hold every name, so each call goes through the wide one.
std::wstring widen(const std::string& utf8) {
    if (utf8.empty()) return std::wstring();
    const int n = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    std::wstring wide(static_cast<std::size_t>(n > 0 ? n : 0), L'\0');
    if (n > 0) MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), &wide[0], n);
    return wide;
}

std::string narrow(const std::wstring& wide) {
    if (wide.empty()) return std::string();
    const int n = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<std::size_t>(n > 0 ? n : 0), '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), &out[0], n, nullptr, nullptr);
    return out;
}

long long unix_seconds(const FILETIME& ft, long& nsec) {
    const unsigned long long ticks = (static_cast<unsigned long long>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime; // 100 ns since 1601
    const unsigned long long since_unix = ticks >= 116444736000000000ULL ? ticks - 116444736000000000ULL : 0;
    nsec = static_cast<long>((since_unix % 10000000ULL) * 100);
    return static_cast<long long>(since_unix / 10000000ULL);
}

// The status of what the attributes describe; a link's own attributes when they come from lstat().
path::status status_of(DWORD attributes, DWORD size_high, DWORD size_low, const FILETIME& written) {
    path::status out;
    out.type = (attributes & FILE_ATTRIBUTE_DIRECTORY) ? path::kind::directory : path::kind::file;
    out.size = static_cast<long long>((static_cast<unsigned long long>(size_high) << 32) | size_low);
    out.mtime = detail::unix_seconds(written, out.mtime_nsec);
    return out;
}

// A symbolic link or a junction is a link; the other reparse points (a cloud placeholder, a deduplicated file) are files and folders like the rest.
bool is_link_tag(DWORD tag) { return tag == IO_REPARSE_TAG_SYMLINK || tag == IO_REPARSE_TAG_MOUNT_POINT; }

} // namespace detail

std::wstring path::native() const { return detail::widen(text_); }

// GetFileAttributesEx describes a link itself, so a link has to be opened to learn what it points to.
path::status path::stat() const {
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExW(native().c_str(), GetFileExInfoStandard, &data)) return status();
    if (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
        const HANDLE h = CreateFileW(native().c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                     FILE_FLAG_BACKUP_SEMANTICS, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            BY_HANDLE_FILE_INFORMATION info;
            const bool got = GetFileInformationByHandle(h, &info) != 0;
            CloseHandle(h);
            if (got) return detail::status_of(info.dwFileAttributes, info.nFileSizeHigh, info.nFileSizeLow, info.ftLastWriteTime);
        } else {
            const DWORD err = GetLastError();
            if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND || err == ERROR_CANT_RESOLVE_FILENAME) return status(); // a link to nothing
        }
    }
    return detail::status_of(data.dwFileAttributes, data.nFileSizeHigh, data.nFileSizeLow, data.ftLastWriteTime);
}

path::status path::lstat() const {
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExW(native().c_str(), GetFileExInfoStandard, &data)) return status();
    status out = detail::status_of(data.dwFileAttributes, data.nFileSizeHigh, data.nFileSizeLow, data.ftLastWriteTime);
    if (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) {
        WIN32_FIND_DATAW found; // the kind of reparse point is in dwReserved0, and only a directory listing gives it
        const HANDLE h = FindFirstFileW(native().c_str(), &found);
        if (h != INVALID_HANDLE_VALUE) {
            FindClose(h);
            if (detail::is_link_tag(found.dwReserved0)) {
                out.link = true;
                out.type = kind::other; // what the link is, is stat()'s answer
            }
        }
    }
    return out;
}

path path::temp_dir() {
    const DWORD n = GetTempPathW(0, nullptr);
    if (n == 0) return cwd(); // no temp directory to name: the working directory is the least surprising place left
    std::wstring wide(n, L'\0');
    const DWORD got = GetTempPathW(n, &wide[0]);
    if (got == 0 || got >= n) return cwd();
    wide.resize(got);
    return path(detail::narrow(wide)); // ends in '\\'; the constructor cleans that
}

path path::cwd() {
    const DWORD n = GetCurrentDirectoryW(0, nullptr);
    if (n == 0) return path();
    std::wstring wide(n, L'\0');
    const DWORD got = GetCurrentDirectoryW(n, &wide[0]);
    if (got == 0 || got >= n) return path();
    wide.resize(got);
    return path(detail::narrow(wide)); // the constructor turns '\' into '/'
}

path path::resolve() const {
    const HANDLE h = CreateFileW(path(text_.empty() ? "." : text_).native().c_str(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                 nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h == INVALID_HANDLE_VALUE) return path();
    std::wstring buf(512, L'\0');
    DWORD n = GetFinalPathNameByHandleW(h, &buf[0], static_cast<DWORD>(buf.size()), FILE_NAME_NORMALIZED);
    if (n >= buf.size()) {
        buf.assign(n + 1, L'\0');
        n = GetFinalPathNameByHandleW(h, &buf[0], static_cast<DWORD>(buf.size()), FILE_NAME_NORMALIZED);
    }
    CloseHandle(h);
    if (n == 0 || n >= buf.size()) return path();
    buf.resize(n);
    if (buf.compare(0, 8, L"\\\\?\\UNC\\") == 0) buf = L"\\\\" + buf.substr(8); // \\?\UNC\server\share -> \\server\share
    else if (buf.compare(0, 4, L"\\\\?\\") == 0) buf = buf.substr(4);           // \\?\C:\x -> C:\x
    return path(detail::narrow(buf));
}

bool path::iterdir(std::vector<path>& entries) const {
    WIN32_FIND_DATAW data;
    const HANDLE h = FindFirstFileW((*this / "*").native().c_str(), &data);
    if (h == INVALID_HANDLE_VALUE) return false;
    do {
        const std::wstring name = data.cFileName;
        if (name != L"." && name != L"..") entries.push_back(*this / detail::narrow(name));
    } while (FindNextFileW(h, &data));
    FindClose(h);
    return true;
}

bool path::mkdir() const { return CreateDirectoryW(native().c_str(), nullptr) != 0; }
bool path::rmdir() const { return RemoveDirectoryW(native().c_str()) != 0; }
bool path::unlink() const { return DeleteFileW(native().c_str()) != 0; }

// A Windows link is made for a folder or for a file, so what the target is decides; Windows does not follow a link whose target is written with '/'.
bool path::symlink_to(const path& target) const {
    std::wstring wide = target.native();
    for (auto& c : wide) if (c == L'/') c = L'\\';
    const path where = target.is_absolute() ? target : parent() / target;
    const DWORD flags = (where.stat().type == kind::directory ? SYMBOLIC_LINK_FLAG_DIRECTORY : 0) | SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE;
    return CreateSymbolicLinkW(native().c_str(), wide.c_str(), flags) != 0;
}

bool path::rmtree() const {
    const std::wstring wide = native();
    const DWORD attrs = GetFileAttributesW(wide.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        const DWORD err = GetLastError();
        return err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND; // never there
    }
    if (attrs & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(wide.c_str(), attrs & ~static_cast<DWORD>(FILE_ATTRIBUTE_READONLY)); // both removals refuse it
    if (attrs & FILE_ATTRIBUTE_DIRECTORY) {
        // A directory link or junction is a reparse point: RemoveDirectoryW removes the link and leaves what it points to alone.
        if (!(attrs & FILE_ATTRIBUTE_REPARSE_POINT)) {
            std::vector<path> entries;
            if (iterdir(entries))
                for (const path& e : entries) e.rmtree();
        }
        return RemoveDirectoryW(wide.c_str()) != 0;
    }
    return DeleteFileW(wide.c_str()) != 0;
}

namespace detail {

// Windows 10 1809 and later rename with POSIX semantics on NTFS: the target is replaced at once, even while others have it open with
// FILE_SHARE_DELETE, as rename(2) does, and nothing waits for the last handle of the old file (MoveFileEx leaves it "delete pending"). The
// structure is FILE_RENAME_INFO with its Flags, which older SDK headers lack, so it is written out here.
struct rename_info_ex {
    DWORD flags;
    HANDLE root;
    DWORD name_bytes;
    WCHAR name[1];
};

bool rename_posix(const std::wstring& from, const std::wstring& to) {
    constexpr DWORD replace_if_exists = 0x1, posix_semantics = 0x2; // FILE_RENAME_FLAG_*
    constexpr FILE_INFO_BY_HANDLE_CLASS file_rename_info_ex = static_cast<FILE_INFO_BY_HANDLE_CLASS>(22);
    std::wstring full(MAX_PATH, L'\0'); // the name must be fully qualified when there is no root directory
    DWORD n = GetFullPathNameW(to.c_str(), static_cast<DWORD>(full.size()), &full[0], nullptr);
    if (n >= full.size()) {
        full.resize(n);
        n = GetFullPathNameW(to.c_str(), static_cast<DWORD>(full.size()), &full[0], nullptr);
    }
    if (n == 0 || n >= full.size()) return false;
    full.resize(n);

    // OPEN_REPARSE_POINT: a link is renamed itself, not its target, as rename(2) does; BACKUP_SEMANTICS lets a folder be opened too
    const HANDLE h = CreateFileW(from.c_str(), DELETE | SYNCHRONIZE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                 OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    const std::size_t bytes = full.size() * sizeof(WCHAR);
    std::string buffer(sizeof(rename_info_ex) + bytes, '\0');
    auto* info = reinterpret_cast<rename_info_ex*>(&buffer[0]);
    info->flags = replace_if_exists | posix_semantics;
    info->root = nullptr;
    info->name_bytes = static_cast<DWORD>(bytes);
    std::copy(full.begin(), full.end(), info->name);
    const bool done = SetFileInformationByHandle(h, file_rename_info_ex, info, static_cast<DWORD>(buffer.size())) != 0;
    CloseHandle(h);
    return done;
}

} // namespace detail

bool path::rename(const path& to) const {
    const std::wstring from_w = native(), to_w = to.native();
    if (detail::rename_posix(from_w, to_w)) return true;
    // Not there (an older Windows, or a file system that is not NTFS), or a target that only a plain Win32 rename can reach: replacing a file
    // that another thread has open without FILE_SHARE_DELETE, or is replacing at the same moment, fails for a short while with
    // ACCESS_DENIED / SHARING_VIOLATION, because the old file is "delete pending" until its last handle closes. That is a wait, not an
    // error, so those are retried for about a second. A directory in the way is ACCESS_DENIED for good, so it is not retried.
    for (int attempt = 0;; ++attempt) {
        if (MoveFileExW(from_w.c_str(), to_w.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0) return true;
        const DWORD err = GetLastError();
        if (err != ERROR_ACCESS_DENIED && err != ERROR_SHARING_VIOLATION && err != ERROR_LOCK_VIOLATION) return false;
        const DWORD attrs = GetFileAttributesW(to_w.c_str());
        if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY)) return false;
        if (attempt >= 200) return false;
        Sleep(attempt < 20 ? 0 : 5);
    }
}

bool path::is_executable() const { return stat().type == kind::file; }

#else

// ---- POSIX ---------------------------------------------------------------------------------------------------

namespace detail {

path::status from_stat(const struct stat& st) {
    path::status out;
    if (S_ISREG(st.st_mode)) out.type = path::kind::file;
    else if (S_ISDIR(st.st_mode)) out.type = path::kind::directory;
    else out.type = path::kind::other;
    out.size = static_cast<long long>(st.st_size);
    out.mtime = static_cast<long long>(st.st_mtime);
#if defined(__APPLE__)
    out.mtime_nsec = static_cast<long>(st.st_mtimespec.tv_nsec);
#else
    out.mtime_nsec = static_cast<long>(st.st_mtim.tv_nsec);
#endif
    return out;
}

} // namespace detail

path::status path::stat() const {
    struct stat st;
    return ::stat(text_.c_str(), &st) == 0 ? detail::from_stat(st) : status{};
}

path::status path::lstat() const {
    struct stat st;
    if (::lstat(text_.c_str(), &st) != 0) return status{};
    status out = detail::from_stat(st);
    out.link = S_ISLNK(st.st_mode);
    if (out.link) out.type = kind::other; // what the link is, is stat()'s answer
    return out;
}

path path::temp_dir() {
    for (const char* name : {"TMPDIR", "TMP", "TEMP"})
        if (const std::string value = env(name); !value.empty() && path(value).is_dir()) return path(value);
    return path("/tmp");
}

path path::cwd() {
    std::string buf(4096, '\0');
    while (!::getcwd(&buf[0], buf.size())) {
        if (errno != ERANGE || buf.size() > (1u << 20)) return path();
        buf.resize(buf.size() * 2);
    }
    buf.resize(buf.find('\0'));
    return path(buf);
}

path path::resolve() const {
    char* r = ::realpath(text_.empty() ? "." : text_.c_str(), nullptr);
    if (!r) return path();
    std::string out(r);
    std::free(r);
    return path(out);
}

bool path::iterdir(std::vector<path>& entries) const {
    DIR* d = ::opendir(text_.c_str());
    if (!d) return false;
    while (const dirent* e = ::readdir(d)) {
        const std::string name = e->d_name;
        if (name != "." && name != "..") entries.push_back(*this / name);
    }
    ::closedir(d);
    return true;
}

bool path::mkdir() const { return ::mkdir(text_.c_str(), 0777) == 0; }
bool path::rmdir() const { return ::rmdir(text_.c_str()) == 0; }
bool path::unlink() const { return ::unlink(text_.c_str()) == 0; }
bool path::symlink_to(const path& target) const { return ::symlink(target.c_str(), text_.c_str()) == 0; }

bool path::rmtree() const {
    const status st = lstat();
    if (st.type == kind::missing) return true; // never there (a link, even a dangling one, is kind::other)
    if (st.type == kind::directory) {          // a link to a directory is kind::other, so it is never entered
        std::vector<path> entries;
        if (iterdir(entries))
            for (const path& e : entries) e.rmtree();
        return rmdir() || lstat().type == kind::missing; // another process may have removed it meanwhile
    }
    return unlink() || lstat().type == kind::missing;
}
bool path::rename(const path& to) const { return ::rename(text_.c_str(), to.text_.c_str()) == 0; }

bool path::is_executable() const { return stat().type == kind::file && ::access(text_.c_str(), X_OK) == 0; }

#endif

// ---- the same everywhere ---------------------------------------------------------------------------------------

namespace detail {

// A name part that does not repeat between threads (the counter) or between processes (a random number per process, drawn once).
std::string unique_token() {
    static const unsigned long long process_id = (static_cast<unsigned long long>(std::random_device{}()) << 32) ^ std::random_device{}();
    static std::atomic<unsigned long long> counter{0};
    return std::to_string(process_id) + "_" + std::to_string(++counter);
}

} // namespace detail

path path::absolute() const { return is_absolute() ? *this : cwd() / *this; }

std::string path::as_uri() const {
    static const char* hex = "0123456789ABCDEF";
    const std::string abs = absolute().text_;
    std::string out = "file://";
    if (abs.empty() || abs[0] != '/') out += '/'; // "C:/a" -> "file:///C:/a"
    for (unsigned char c : abs) {
        if ((c < 0x80 && std::isalnum(c)) || c == '/' || c == ':' || c == '-' || c == '.' || c == '_' || c == '~') out += static_cast<char>(c);
        else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
    }
    return out;
}

bool path::exists() const { return stat().type != kind::missing; }
bool path::is_file() const { return stat().type == kind::file; }
bool path::is_dir() const { return stat().type == kind::directory; }

long long path::size() const {
    const status i = stat();
    return i.type == kind::file ? i.size : -1;
}

#ifdef _WIN32
// Not std::ifstream here: it opens a file without FILE_SHARE_DELETE, and while one is open nobody can delete or rename that file (DeleteFileW
// fails with a sharing violation, and so does a rename). Reading a file must not keep its owner from removing it: a lock file that waiters
// read every few milliseconds and its owner deletes is the case that matters. CreateFileW with all three sharing modes lets the
// reader be there without being in the way. The result is the same as the portable code below, byte for byte.
std::string path::read_text(std::size_t start, std::size_t end) const {
    HANDLE file = CreateFileW(native().c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr); // a folder is refused here, as ifstream refuses it
    if (file == INVALID_HANDLE_VALUE) throw std::runtime_error("cannot read " + text_);
    struct closer { HANDLE h; ~closer() { CloseHandle(h); } } guard{file};
    if (end <= start) return std::string(); // (0, npos) is the whole file, so it does not come here
    if (start != 0) {
        LARGE_INTEGER to;
        to.QuadPart = static_cast<LONGLONG>(start);
        if (!SetFilePointerEx(file, to, nullptr, FILE_BEGIN)) return std::string(); // past what a file can be: nothing to read
    }
    std::size_t want = end - start; // npos - start does not overflow: end > start
    std::string text;
    char buf[65536];
    while (want > 0) {
        const DWORD ask = static_cast<DWORD>(want < sizeof buf ? want : sizeof buf);
        DWORD got = 0;
        if (!ReadFile(file, buf, ask, &got, nullptr) || got == 0) break; // the end of the file (or an error: what was read stays)
        text.append(buf, got);
        want -= got;
    }
    return text;
}
#else
std::string path::read_text(std::size_t start, std::size_t end) const {
    std::ifstream in(native(), std::ios::binary);
    if (!in) throw std::runtime_error("cannot read " + text_);
    if (start == 0 && end == npos) return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    if (end <= start) return std::string();
    in.seekg(static_cast<std::streamoff>(start));
    std::size_t want = end - start;  // npos - start does not overflow: end > start
    std::string text;
    char buf[8192];
    while (want > 0 && in) {
        in.read(buf, static_cast<std::streamsize>(want < sizeof buf ? want : sizeof buf));
        const std::size_t got = static_cast<std::size_t>(in.gcount());
        text.append(buf, got);
        want -= got;
        if (got == 0) break;
    }
    return text;
}
#endif

void path::write_text(const std::string& data) const {
    std::ofstream out(native(), std::ios::binary | std::ios::trunc);
    if (!out) throw std::runtime_error("cannot write " + text_);
    out.write(data.data(), static_cast<std::streamsize>(data.size()));
    if (!out) throw std::runtime_error("cannot write " + text_);
}

void path::write_text_atomic(const std::string& data) const {
    const path tmp(text_ + ".tmp." + detail::unique_token()); // a name that repeats would make two writers share a file
    try {
        tmp.write_text(data);
    } catch (...) {
        tmp.unlink();  // a failed write may have left a partial file
        throw;
    }
    if (!tmp.rename(*this)) {
        tmp.unlink();
        throw std::runtime_error("cannot replace " + text_);
    }
}

// ---- parts, relative_to, match, glob (text-only first, then the disk) -----------------------------------------------

namespace detail {

std::size_t code_point_len(unsigned char c) {
    if (c < 0x80) return 1;
    if ((c >> 5) == 0x6) return 2;
    if ((c >> 4) == 0xE) return 3;
    if ((c >> 3) == 0x1E) return 4;
    return 1; // a stray byte of invalid UTF-8 counts as one character
}

bool same_byte(char a, char b) {
#ifdef _WIN32
    if (a >= 'A' && a <= 'Z') a = static_cast<char>(a - 'A' + 'a');
    if (b >= 'A' && b <= 'Z') b = static_cast<char>(b - 'A' + 'a');
#endif
    return a == b;
}

// * matches any run of characters, ? exactly one (a whole UTF-8 character); everything else must be equal. One part of a path, so no '/'.
bool glob_match(const std::string& pat, const std::string& name) {
    const char* p = pat.data();
    const char* const pe = p + pat.size();
    const char* n = name.data();
    const char* const ne = n + name.size();
    const char* star_p = nullptr;
    const char* star_n = nullptr;
    const auto step = [ne](const char* at) {
        const std::size_t len = detail::code_point_len(static_cast<unsigned char>(*at));
        return std::min<std::size_t>(len, static_cast<std::size_t>(ne - at));
    };
    while (n < ne) {
        if (p < pe && *p == '*') {
            star_p = p++;
            star_n = n;
        } else if (p < pe && *p == '?') {
            ++p;
            n += step(n);
        } else if (p < pe && detail::same_byte(*p, *n)) {
            ++p;
            ++n;
        } else if (star_p) { // the last * takes one more character and the rest is tried again
            p = star_p + 1;
            star_n += step(star_n);
            n = star_n;
        } else {
            return false;
        }
    }
    while (p < pe && *p == '*') ++p;
    return p == pe;
}

bool has_wildcard(const std::string& part) { return part.find_first_of("*?") != std::string::npos; }

} // namespace detail

std::vector<std::string> path::parts() const {
    std::vector<std::string> out;
    if (text_.empty() || text_ == ".") return out;
    std::size_t i = 0;
    if (text_[0] == '/') {
        out.push_back("/");
        i = 1;
    } else if (text_.size() >= 3 && text_[1] == ':' && text_[2] == '/') {
        out.push_back(text_.substr(0, 3));
        i = 3;
    }
    while (i < text_.size()) {
        std::size_t j = text_.find('/', i);
        if (j == std::string::npos) j = text_.size();
        out.push_back(text_.substr(i, j - i));
        i = j + 1;
    }
    return out;
}

path path::relative_to(const path& root) const {
    if (root.empty() || root.text_ == ".") return is_absolute() ? path() : *this;
    if (!is_relative_to(root)) return path();
    std::size_t n = root.text_.size();
    while (n > 0 && root.text_[n - 1] == '/') --n; // as in is_relative_to: "/data/" is "/data"; "/" and "C:/" keep "" and "C:"
    std::string rest = text_.substr(n);
    const std::size_t first = rest.find_first_not_of('/');
    rest = first == std::string::npos ? std::string() : rest.substr(first);
    return rest.empty() ? path(".") : path(rest);
}

bool path::match(const std::string& pattern) const {
    const path pat(pattern);
    if (pat.empty()) return false;
    const std::vector<std::string> want = pat.parts();
    const std::vector<std::string> have = parts();
    if (want.empty() || want.size() > have.size()) return false;
    if (pat.is_absolute() && want.size() != have.size()) return false; // an absolute pattern fits the whole path
    for (std::size_t i = 0; i < want.size(); ++i) {
        const std::string& w = want[want.size() - 1 - i];
        const std::string& h = have[have.size() - 1 - i];
        if (!detail::glob_match(w, h)) return false;
    }
    return true;
}

std::vector<path> path::glob(const std::string& pattern) const {
    std::vector<path> found;
    const path pat(pattern);
    if (pat.empty() || pat.is_absolute() || pattern.find("**") != std::string::npos) return found;
    const std::vector<std::string> segments = pat.parts();
    if (segments.empty()) return found; // "."
    std::vector<path> level{*this};
    for (std::size_t i = 0; i < segments.size() && !level.empty(); ++i) {
        const std::string& segment = segments[i];
        const bool last = i + 1 == segments.size();
        std::vector<path> next;
        for (const path& dir : level) {
            if (!detail::has_wildcard(segment)) { // a name: ask for it, no need to list the folder
                const path candidate = dir / segment;
                if (last ? candidate.exists() : candidate.is_dir()) next.push_back(candidate);
                continue;
            }
            std::vector<path> entries;
            if (!(dir.empty() ? path(".") : dir).iterdir(entries)) continue;
            for (const path& e : entries) {
                const path shown = dir.empty() ? path(e.name()) : e; // "." / name is not shown with its "./"
                if (detail::glob_match(segment, e.name().str()) && (last || e.is_dir())) next.push_back(shown);
            }
        }
        level = std::move(next);
    }
    std::sort(level.begin(), level.end());
    return level;
}

temp_path::temp_path(const path& parent, const std::string& prefix) {
    if (parent.is_dir()) {
        // mkdir() is true only for the call that made the folder; a name taken in the meantime is bad luck, so try the next one
        for (int attempt = 0; attempt < 100; ++attempt) {
            path candidate = parent / (prefix + detail::unique_token());
            if (candidate.mkdir()) {
                path_ = std::move(candidate);
                owned_ = true;
                return;
            }
        }
    }
    throw std::runtime_error("stb::temp_path: cannot make a folder in '" + parent.str() + "'");
}

} // namespace stb
