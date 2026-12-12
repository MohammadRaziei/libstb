#include <nanobind/ndarray.h>
#include "stb/nanobind/path.hpp"
#include <nanobind/stl/optional.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/vector.h>
#include <nanobind/stl/string_view.h>
#include <nanobind/stl/tuple.h>

#include <algorithm>
#include <array>
#include <climits>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

#include "binding.hpp"

// std::vector<uint8_t> -> bytes (nanobind's generic vector caster would make
// a list of ints). Output only: this is what image::to_* return.
namespace nanobind::detail {
template <>
struct type_caster<std::vector<std::uint8_t>> {
    NB_TYPE_CASTER(std::vector<std::uint8_t>, const_name("bytes"))

    bool from_python(handle, std::uint8_t, cleanup_list*) noexcept { return false; }

    static handle from_cpp(const std::vector<std::uint8_t>& v, rv_policy, cleanup_list*) noexcept {
        return PyBytes_FromStringAndSize(reinterpret_cast<const char*>(v.data()),
                                         static_cast<Py_ssize_t>(v.size()));
    }
};
}  // namespace nanobind::detail

using namespace nb::literals;

namespace {

// A matrix norm of an image: one float for a single channel, else a tuple with one float for each (no numpy needed).
nb::object per_channel(const std::vector<double>& v) {
    if (v.size() == 1) return nb::cast(v[0]);
    nb::list l;
    for (double d : v) l.append(d);
    return nb::steal<nb::object>(PyList_AsTuple(l.ptr()));
}

using array_rw = nb::ndarray<nb::device::cpu>;          // only writable arrays match
using array_ro = nb::ndarray<nb::ro, nb::device::cpu>;  // read-only ones too
using bytes_in = nb::ndarray<const std::uint8_t, nb::ndim<1>, nb::c_contig, nb::device::cpu>;

// Keeps a Python object alive for as long as an image views its memory. The last
// reference may be dropped from any thread, hence the GIL.
//
// The deleter carries the object so that the image's tp_traverse can show the garbage
// collector this otherwise hidden reference (image_traverse below). Without that, an
// object whose class lives in the same module as the image that views it (its methods
// reach the module's globals, which hold the image) forms a cycle the collector cannot
// see, and the image is never freed.
struct KeepAlive {
    nb::object* obj;
    void operator()(nb::object* p) const {
        // nb::is_alive() and not Py_IsInitialized(): that one turns false at the START of interpreter
        // finalization, while the module globals are still being released. An image freed in that phase
        // must still drop what it views, or an object that itself holds another image (a numpy array made
        // by np.from_dlpack(image), whose capsule keeps that image) is leaked and nanobind reports it.
        if (nb::is_alive()) {  // otherwise the interpreter is gone: leak, do not touch it
            nb::gil_scoped_acquire gil;
            delete p;
        }
    }
};

std::shared_ptr<void> keep_alive(nb::handle obj) {
    auto* ref = new nb::object(nb::borrow(obj));
    return std::shared_ptr<void>(ref, KeepAlive{ref});
}

// Image(array): a uint8 array of shape (H, W) or (H, W, 1..4).
//  - writable and C-contiguous: the image views the array's memory (no copy);
//  - anything else (read-only, strided, e.g. arr[::-1]): copied.
// A new image from `src` read with the given strides (in bytes; h x w x c pixels).
stb::image copy_pixels(const std::uint8_t* src, std::size_t h, std::size_t w, std::size_t c, std::int64_t s0,
                       std::int64_t s1, std::int64_t s2) {
    std::vector<std::uint8_t> px(h * w * c);
    if (s2 == 1 && s1 == std::int64_t(c) && s0 == std::int64_t(w * c)) {
        if (!px.empty()) std::memcpy(px.data(), src, px.size());  // contiguous (maybe read-only)
    } else {
        for (std::size_t y = 0; y < h; ++y)  // strided, e.g. arr[::-1] or a transposed view
            for (std::size_t x = 0; x < w; ++x)
                for (std::size_t k = 0; k < c; ++k)
                    px[(y * w + x) * c + k] = src[std::int64_t(y) * s0 + std::int64_t(x) * s1 + std::int64_t(k) * s2];
    }
    return stb::image(int(w), int(h), stb::pixel_format_from_channels(int(c)), std::move(px));
}

// An object that only speaks NumPy's __array_interface__ (version 3), e.g. a Pillow image:
// {"shape", "typestr", "data", "strides", "offset"}. `data` is (address, read-only flag), as
// NumPy arrays give it, or an object with the buffer protocol, as Pillow gives (bytes).
// A writable C-contiguous address is shared (the image keeps `obj` alive, like for NumPy
// arrays); everything else is copied. As with NumPy itself, an address cannot be checked:
// only hand over objects you trust. A buffer is bounds-checked against shape and strides.
stb::image image_from_array_interface(nb::handle obj) {
    nb::dict ai = nb::cast<nb::dict>(obj.attr("__array_interface__"));
    if (!ai.contains("typestr") || !ai.contains("shape"))
        throw std::invalid_argument("__array_interface__ needs 'shape' and 'typestr'");
    const std::string typestr = nb::cast<std::string>(ai["typestr"]);
    if (typestr != "|u1" && typestr != "<u1" && typestr != ">u1") throw nb::type_error("Image needs a uint8 array");

    nb::sequence shape = nb::cast<nb::sequence>(ai["shape"]);
    const std::size_t ndim = nb::len(shape);
    if (ndim != 2 && ndim != 3) throw std::invalid_argument("expected shape (H, W) or (H, W, 1..4)");
    const std::int64_t h = nb::cast<std::int64_t>(shape[0]), w = nb::cast<std::int64_t>(shape[1]);
    const std::int64_t c = ndim == 3 ? nb::cast<std::int64_t>(shape[2]) : 1;
    if (c < 1 || c > 4) throw std::invalid_argument("expected shape (H, W) or (H, W, 1..4)");
    if (h < 1 || w < 1) throw std::invalid_argument("image is empty");
    if (h > INT_MAX || w > INT_MAX) throw std::invalid_argument("image dimensions too large");

    std::int64_t s0 = w * c, s1 = c, s2 = 1;
    if (ai.contains("strides") && !ai["strides"].is_none()) {
        nb::sequence st = nb::cast<nb::sequence>(ai["strides"]);
        if (nb::len(st) != ndim) throw std::invalid_argument("__array_interface__: strides do not match shape");
        s0 = nb::cast<std::int64_t>(st[0]);
        s1 = nb::cast<std::int64_t>(st[1]);
        s2 = ndim == 3 ? nb::cast<std::int64_t>(st[2]) : 1;
    }
    const bool contiguous = s2 == 1 && s1 == c && s0 == w * c;
    const std::int64_t offset = ai.contains("offset") ? nb::cast<std::int64_t>(ai["offset"]) : 0;

    nb::object data = ai.contains("data") ? nb::object(ai["data"]) : nb::object(nb::none());
    if (data.is_none()) data = nb::borrow(obj);  // the spec: the object itself exposes the buffer

    if (nb::isinstance<nb::tuple>(data)) {  // (address, read-only)
        nb::tuple t = nb::cast<nb::tuple>(data);
        if (nb::len(t) != 2) throw std::invalid_argument("__array_interface__: bad 'data' tuple");
        const auto addr = nb::cast<std::uintptr_t>(t[0]);
        const bool readonly = nb::cast<bool>(t[1]);
        if (!addr) throw std::invalid_argument("__array_interface__: null data address");
        auto* base = reinterpret_cast<std::uint8_t*>(addr);
        if (contiguous && !readonly) return stb::image::wrap(int(w), int(h), stb::pixel_format_from_channels(int(c)), base, keep_alive(obj));
        return copy_pixels(base, std::size_t(h), std::size_t(w), std::size_t(c), s0, s1, s2);
    }

    py_buffer buf(data.ptr());
    // Every byte the strides can reach must lie inside the buffer.
    const std::int64_t lo = offset + std::min<std::int64_t>(0, (h - 1) * s0) + std::min<std::int64_t>(0, (w - 1) * s1) +
                            std::min<std::int64_t>(0, (c - 1) * s2);
    const std::int64_t hi = offset + std::max<std::int64_t>(0, (h - 1) * s0) + std::max<std::int64_t>(0, (w - 1) * s1) +
                            std::max<std::int64_t>(0, (c - 1) * s2);
    if (lo < 0 || hi >= std::int64_t(buf.view.len))
        throw std::invalid_argument("__array_interface__: the data is shorter than shape and strides need");
    return copy_pixels(static_cast<const std::uint8_t*>(buf.view.buf) + offset, std::size_t(h), std::size_t(w),
                       std::size_t(c), s0, s1, s2);
}

stb::image image_from_array(nb::handle obj) {
    array_ro a;
    if (!nb::try_cast(obj, a, /*convert=*/false)) {
        // Not a buffer / DLPack object: maybe one that only has NumPy's array interface (Pillow).
        if (nb::hasattr(obj, "__array_interface__")) return image_from_array_interface(obj);
        throw nb::type_error("Image needs a uint8 array");
    }
    if (a.dtype() != nb::dtype<std::uint8_t>())
        throw nb::type_error("Image needs a uint8 array");
    if (a.ndim() != 2 && a.ndim() != 3)
        throw std::invalid_argument("expected shape (H, W) or (H, W, 1..4)");
    const std::size_t h = a.shape(0), w = a.shape(1), c = a.ndim() == 3 ? a.shape(2) : 1;
    if (c < 1 || c > 4) throw std::invalid_argument("expected shape (H, W) or (H, W, 1..4)");
    if (h > INT_MAX || w > INT_MAX) throw std::invalid_argument("image dimensions too large");

    const std::int64_t s0 = a.stride(0), s1 = a.stride(1), s2 = a.ndim() == 3 ? a.stride(2) : 1;
    const bool contiguous = s2 == 1 && s1 == std::int64_t(c) && s0 == std::int64_t(w * c);

    array_rw rw;
    if (contiguous && nb::try_cast(obj, rw, /*convert=*/false))
        return stb::image::wrap(int(w), int(h), stb::pixel_format_from_channels(int(c)), static_cast<std::uint8_t*>(rw.data()),
                                keep_alive(obj));
    return copy_pixels(static_cast<const std::uint8_t*>(a.data()), h, w, c, s0, s1, s2);
}

// hstack / vstack over any iterable of Images; the Images stay alive while we point at them.
stb::image stack_images(nb::iterable images, int gap, nb::handle background, nb::handle where, bool horizontal) {
    std::vector<nb::object> keep;
    std::vector<const stb::image*> ptrs;
    for (nb::handle h : images) {
        stb::image* p = nullptr;
        if (!nb::try_cast<stb::image*>(h, p, /*convert=*/false) || !p) throw nb::type_error("expected Image objects");
        keep.push_back(nb::borrow(h));
        ptrs.push_back(p);
    }
    const stb::color bg = text_colour(background);
    const stb::align a = to_align(where);
    nb::gil_scoped_release unlock;
    return horizontal ? stb::image::hstack(ptrs, gap, bg, a) : stb::image::vstack(ptrs, gap, bg, a);
}

// A pixel format given as a PixelFormat or by name ("gray", "gray_alpha", "rgb", "rgba").
// Needs the GIL (it reads a Python object): call it before releasing it.
stb::pixel_format to_format(nb::handle h) {
    if (nb::isinstance<nb::str>(h)) return stb::pixel_format_from_name(nb::cast<std::string>(h));
    stb::pixel_format f;
    if (nb::try_cast(h, f, false)) return f;
    throw nb::type_error("format must be a PixelFormat or one of 'gray', 'gray_alpha', 'rgb', 'rgba'");
}

// The settings of Image.open(), Image.decode() and Loader as a loader's: the format is read here, with the GIL.
template <class Loader>
Loader&& apply_settings(Loader&& l, nb::handle format, bool flip, std::size_t max_bytes, bool exif_orient) {
    if (!format.is_none()) l.format(to_format(format));
    return std::move(l.flip(flip).exif_orient(exif_orient).max_bytes(max_bytes));
}

// A file path given as str or os.PathLike. Needs the GIL.
stb::path path_of(nb::handle source) {
    stb::path p;
    if (!nb::try_cast(source, p, /*convert=*/true))
        throw nb::type_error("source must be a path (str or os.PathLike)");
    return p;
}

// stb::loader as libstb.Loader. A loader made from memory does not copy the bytes, so this keeps the
// buffer next to it: the ndarray holds the buffer export, which stops a bytearray from being resized
// under the loader, and keeps the object alive.
struct py_loader {
    std::optional<bytes_in> bytes;
    stb::loader ld;
    explicit py_loader(stb::path path) : ld(std::move(path)) {}
    explicit py_loader(bytes_in b) : bytes(std::move(b)), ld(bytes->data(), bytes->size()) {}
};

// Buffer protocol: memoryview(img) is a writable 3-D (height, width, channels)
// uint8 view of the pixels, no copy, no numpy. The view holds a reference to the
// image (view->obj), so the pixels cannot be freed under it. numpy also reads
// this, so np.asarray(img) stays zero-copy.
struct buffer_meta {
    Py_ssize_t shape[3];
    Py_ssize_t strides[3];
};

int image_getbuffer(PyObject* exporter, Py_buffer* view, int flags) {
    if (!view) {
        PyErr_SetString(PyExc_BufferError, "no buffer requested");
        return -1;
    }
    auto* img = nb::inst_ptr<stb::image>(nb::handle(exporter));
    const auto h = Py_ssize_t(img->height()), w = Py_ssize_t(img->width()), c = Py_ssize_t(img->channels());

    auto* meta = new buffer_meta{{h, w, c}, {w * c, c, 1}};
    Py_INCREF(exporter);
    view->obj = exporter;
    view->buf = img->data();
    view->len = h * w * c;
    view->readonly = 0;
    view->itemsize = 1;
    view->format = (flags & PyBUF_FORMAT) ? const_cast<char*>("B") : nullptr;
    view->suboffsets = nullptr;
    view->internal = meta;
    if (flags & PyBUF_ND) {  // asked for a shape: give the real 3-D one
        view->ndim = 3;
        view->shape = meta->shape;
        view->strides = (flags & PyBUF_STRIDES) == PyBUF_STRIDES ? meta->strides : nullptr;
    } else {  // a plain byte buffer, as the protocol requires when no shape is asked for
        view->ndim = 1;
        view->shape = nullptr;
        view->strides = nullptr;
    }
    return 0;
}

void image_releasebuffer(PyObject*, Py_buffer* view) { delete static_cast<buffer_meta*>(view->internal); }

// Garbage-collector support: an image that views a Python object (Image(array), from_dlpack)
// holds a reference to it that Python cannot see, so report it. An image is move-only, so
// each such reference is held by exactly one live image and is reported once.
int image_traverse(PyObject* self, visitproc visit, void* arg) {
    Py_VISIT(Py_TYPE(self));  // heap types must be visited (Python 3.9+)
    if (!nb::inst_ready(self)) return 0;
    if (const auto* k = nb::inst_ptr<stb::image>(self)->owner_deleter<KeepAlive>()) Py_VISIT(k->obj->ptr());
    return 0;
}

// Called only when the collector has found the image to be part of unreachable garbage:
// drop the pixels and the reference so the cycle is broken.
int image_clear(PyObject* self) {
    if (nb::inst_ready(self)) *nb::inst_ptr<stb::image>(self) = stb::image();
    return 0;
}

const PyType_Slot image_slots[] = {
    {Py_tp_traverse, reinterpret_cast<void*>(image_traverse)},
    {Py_tp_clear, reinterpret_cast<void*>(image_clear)},
    {Py_bf_getbuffer, reinterpret_cast<void*>(image_getbuffer)},
    {Py_bf_releasebuffer, reinterpret_cast<void*>(image_releasebuffer)},
    {0, nullptr},
};

// numpy is an optional extra (`pip install "libstb[numpy]"`), imported only when
// a numpy object is actually asked for, never at `import libstb`. Everything
// else (open, resize, to_*, write*, fonts, Image(array) from any buffer) works
// without it. Checked once per process: after the first success this is a
// single bool test, so `.numpy()` stays cheap.
void require_numpy() {
    static bool available = false;
    if (available) return;
    try {
        nb::module_::import_("numpy");
        available = true;
    } catch (nb::python_error&) {
        throw nb::import_error(
            "this needs numpy, which libstb does not install by default: "
            "pip install \"libstb[numpy]\". Image.tobytes() and memoryview(img) "
            "give you the pixels without it.");
    }
}

// The pixels as an ndarray sharing the image's memory; `self` owns it.
nb::ndarray<nb::numpy, std::uint8_t, nb::ndim<3>> pixels_of(nb::handle self) {
    require_numpy();
    auto& img = nb::cast<stb::image&>(self);
    const std::size_t shape[3] = {std::size_t(img.height()), std::size_t(img.width()),
                                  std::size_t(img.channels())};
    return {img.data(), 3, shape, self};
}

// The number of threads from Python: an int >= 0 (0 means automatic). A bool is refused (True is not
// "one thread"), like a name is wanted for set_simd and not a bool.
int thread_number(nb::handle n) {
    if (PyBool_Check(n.ptr()) || !PyLong_Check(n.ptr()))
        throw nb::type_error("the number of threads must be an int (0 means automatic)");
    const long v = PyLong_AsLong(n.ptr());
    if (v == -1 && PyErr_Occurred()) {  // does not fit a long
        PyErr_Clear();
        throw std::invalid_argument("the number of threads is too large");
    }
    if (v < 0 || v > INT_MAX) throw std::invalid_argument("the number of threads must be >= 0 (0 means automatic)");
    return int(v);
}

}  // namespace

void bind_image(nb::module_& m) {
    using stb::image;
    using stb::resize_filter;
    using stb::resizer;
    using release = nb::call_guard<nb::gil_scoped_release>;  // the C++ call runs without the GIL

    m.attr("DEFAULT_MAX_BYTES") = stb::default_max_decode_bytes;

    nb::enum_<stb::pixel_format>(m, "PixelFormat",
                                 "What one pixel holds. Functions that take a PixelFormat also take its name:\n"
                                 "\"gray\", \"gray_alpha\", \"rgb\" or \"rgba\".")
        .value("GRAY", stb::pixel_format::gray)
        .value("GRAY_ALPHA", stb::pixel_format::gray_alpha)
        .value("RGB", stb::pixel_format::rgb)
        .value("RGBA", stb::pixel_format::rgba);

    nb::enum_<stb::blend_mode>(m, "BlendMode",
                               "How Image.blend mixes an overlay into the pixels below it. Functions that take a "
                               "BlendMode also take its lower-case name, e.g. \"multiply\".")
        .value("NORMAL", stb::blend_mode::normal)
        .value("MULTIPLY", stb::blend_mode::multiply)
        .value("SCREEN", stb::blend_mode::screen)
        .value("OVERLAY", stb::blend_mode::overlay)
        .value("DARKEN", stb::blend_mode::darken)
        .value("LIGHTEN", stb::blend_mode::lighten)
        .value("ADD", stb::blend_mode::add)
        .value("DIFFERENCE", stb::blend_mode::difference)
        .value("EXCLUSION", stb::blend_mode::exclusion)
        .value("COLOR_DODGE", stb::blend_mode::color_dodge)
        .value("COLOR_BURN", stb::blend_mode::color_burn)
        .value("HARD_LIGHT", stb::blend_mode::hard_light)
        .value("SOFT_LIGHT", stb::blend_mode::soft_light)
        .value("HUE", stb::blend_mode::hue)
        .value("SATURATION", stb::blend_mode::saturation)
        .value("COLOR", stb::blend_mode::color)
        .value("LUMINOSITY", stb::blend_mode::luminosity);

    nb::enum_<stb::composite_op>(m, "CompositeOp",
                                 "How Image.blend shares the alpha between the overlay and the pixels below (the\n"
                                 "Porter-Duff operators). Functions that take a CompositeOp also take its lower-case\n"
                                 "name, e.g. \"source_in\".")
        .value("CLEAR", stb::composite_op::clear)
        .value("SOURCE", stb::composite_op::source)
        .value("DESTINATION", stb::composite_op::destination)
        .value("SOURCE_OVER", stb::composite_op::source_over)
        .value("DESTINATION_OVER", stb::composite_op::destination_over)
        .value("SOURCE_IN", stb::composite_op::source_in)
        .value("DESTINATION_IN", stb::composite_op::destination_in)
        .value("SOURCE_OUT", stb::composite_op::source_out)
        .value("DESTINATION_OUT", stb::composite_op::destination_out)
        .value("SOURCE_ATOP", stb::composite_op::source_atop)
        .value("DESTINATION_ATOP", stb::composite_op::destination_atop)
        .value("EXCLUSIVE_OR", stb::composite_op::exclusive_or)
        .value("PLUS_LIGHTER", stb::composite_op::plus_lighter);

    nb::enum_<stb::align>(m, "Align",
                          "Where the shorter images of Image.hstack / vstack sit across the stack. Functions that "
                          "take an Align also take \"start\", \"center\" or \"end\".")
        .value("START", stb::align::start)
        .value("CENTER", stb::align::center)
        .value("END", stb::align::end);

    // plain tuples (width, height, format, orientation); the Python package wraps them in ImageInfo.
    m.def(
        "info_bytes",
        [](const bytes_in& data) {
            stb::image_info i;
            {
                nb::gil_scoped_release unlock;  // read without holding the GIL
                i = stb::image_info::read_bytes(data.data(), data.size());
            }
            return std::make_tuple(i.width, i.height, i.format, i.orientation);
        },
        "data"_a);
    m.def(
        "info_file",
        [](const stb::path& path) {
            stb::image_info i;
            {
                nb::gil_scoped_release unlock;
                i = stb::image_info::read_file(path);
            }
            return std::make_tuple(i.width, i.height, i.format, i.orientation);
        },
        "path"_a);

    m.def("simd_backends", &stb::simd_backends,
          "The SIMD backends convert / composite / flatten can run on this CPU, best first, e.g.\n"
          "['avx2', 'sse2', 'scalar'] (x86-64) or ['neon', 'scalar'] (arm64). All give identical\n"
          "results; they differ in speed. 'scalar' (the plain reference) is always last.");
    m.def("simd_name", &stb::simd_name, "The SIMD backend in use: the first of simd_backends() unless changed.");
    m.def(
        "set_simd",
        [](std::string_view name) {
            if (!stb::set_simd(name)) {
                std::string have;
                for (const auto& b : stb::simd_backends()) have += (have.empty() ? "'" : ", '") + b + "'";
                throw std::invalid_argument("unknown or unavailable SIMD backend '" + std::string(name) +
                                            "' (available: " + have + ", or 'auto')");
            }
        },
        "name"_a,
        "Choose the SIMD backend by name (one of simd_backends()), or 'auto' for the default.\n"
        "ValueError for an unknown or unavailable name (for example 'avx2' on a CPU without it).\n"
        "The environment variable LIBSTB_SIMD=<name> chooses the initial one.");
    // `with libstb.simd("scalar"):`: the backend for this thread only (stb::simd_scope).
    struct SimdContext {
        std::string name;
        std::optional<stb::simd_scope> scope;
        std::thread::id owner;
    };
    nb::class_<SimdContext>(m, "_SimdContext")
        .def("__init__",
             [](SimdContext* self, std::string name) {
                 const auto have = stb::simd_backends();
                 if (name != "auto" && std::find(have.begin(), have.end(), name) == have.end()) {
                     std::string list;
                     for (const auto& b : have) list += (list.empty() ? "'" : ", '") + b + "'";
                     throw std::invalid_argument("unknown or unavailable SIMD backend '" + name +
                                                 "' (available: " + list + ", or 'auto')");
                 }
                 new (self) SimdContext{std::move(name), std::nullopt, {}};
             },
             "name"_a)
        .def("__enter__",
             [](nb::handle self) {
                 auto& c = nb::cast<SimdContext&>(self);
                 if (c.scope) throw std::runtime_error("this simd() context is already active");
                 c.owner = std::this_thread::get_id();
                 c.scope.emplace(c.name);
                 return self;
             })
        .def("__exit__", [](SimdContext& c, nb::args) {
            if (!c.scope) return false;
            if (c.owner != std::this_thread::get_id())
                throw std::runtime_error("a simd() context must be left on the thread that entered it");
            c.scope.reset();
            return false;
        });

    // Threads (stb/threads.hpp): how many one call may use.
    m.def("thread_count", &stb::thread_count,
          "The most threads (the calling one included) that one call made on this thread may use: 1 or\n"
          "more. A ceiling, not a demand: a call with little work never starts a thread (so far only\n"
          "Image.resize / Resizer.resize use them). Results do not depend on it.");
    m.def(
        "set_threads", [](nb::handle n) { stb::set_threads(thread_number(n)); }, "n"_a.none(),
        "Set the ceiling for the whole process: 0 is automatic (the default: the CPUs this process may\n"
        "use), 1 never uses another thread, n at most n. ValueError for a negative number, TypeError\n"
        "for anything but an int. The environment variable LIBSTB_THREADS=auto|off|<n> chooses the\n"
        "initial one. Set 1 when your program already runs one worker per CPU.");
    // `with libstb.threads(1):`: the ceiling for this thread only (stb::thread_scope).
    struct ThreadsContext {
        int n;
        std::optional<stb::thread_scope> scope;
        std::thread::id owner;
    };
    nb::class_<ThreadsContext>(m, "_ThreadsContext")
        .def("__init__", [](ThreadsContext* self, nb::handle n) { new (self) ThreadsContext{thread_number(n), std::nullopt, {}}; }, "n"_a.none())
        .def("__enter__",
             [](nb::handle self) {
                 auto& c = nb::cast<ThreadsContext&>(self);
                 if (c.scope) throw std::runtime_error("this threads() context is already active");
                 c.owner = std::this_thread::get_id();
                 c.scope.emplace(c.n);
                 return self;
             })
        .def("__exit__", [](ThreadsContext& c, nb::args) {
            if (!c.scope) return false;
            if (c.owner != std::this_thread::get_id())
                throw std::runtime_error("a threads() context must be left on the thread that entered it");
            c.scope.reset();
            return false;
        });

    // The native Image *is* stb::image: every method below is the C++ member.
    nb::class_<image>(m, "Image", nb::type_slots(image_slots),
                      "An 8-bit image: height x width x channels (1..4) uint8 pixels.\n\n"
                      "Image(array) takes a uint8 array of shape (H, W) or (H, W, 1..4). A writable,\n"
                      "C-contiguous array is used in place, not copied (the image and the array then\n"
                      "share their pixels); any other array (read-only, strided) is copied. Call\n"
                      "img.copy() for an independent image.\n"
                      "Image.open(path) decodes a file and Image.decode(data) encoded bytes. memoryview(img) is a no-copy\n"
                      "3-D view of the pixels; `.numpy()` is the same as a numpy ndarray (needs numpy).")
        .def(
            "__init__", [](image* self, nb::handle array) { new (self) image(image_from_array(array)); },
            "array"_a)

        // --- copying is explicit ---
        .def("copy", &image::copy, release(),
             "An independent image that owns its own pixels (a deep copy).")
        .def("__copy__", &image::copy, release())
        .def("__deepcopy__", [](const image& i, nb::handle) { return i.copy(); }, "memo"_a)

        // --- reductions: over the raw values (a level, not level / max); the norms are those of numpy.linalg.norm for each channel ---
        .def("sum", [](const image& i) { return i.sum(); }, "The sum of all the values (every channel), exact; 0 for an empty image.")
        .def("mean", [](const image& i) { return i.mean(); }, "The mean of all the values (every channel). Raises ValueError for an empty image.")
        .def("min", [](const image& i) { return i.min(); }, "The smallest value. Raises ValueError for an empty image.")
        .def("max", [](const image& i) { return i.max(); }, "The largest value. Raises ValueError for an empty image.")
        .def("abs_sum", [](const image& i) { return i.abs_sum(); }, "The sum of |v| over all the values.")
        .def("abs_max", [](const image& i) { return i.abs_max(); }, "The largest |v|; 0 for an empty image.")
        .def("norm_sq", [](const image& i) { return i.norm_sq(); }, "The sum of v * v over all the values (its square root is the Euclidean norm).")
        .def("norm1", [](const image& i) { return per_channel(i.norm1()); },
             "The matrix 1-norm of each channel (the largest column sum of |v|): a float for one channel, else a tuple with one float for each.")
        .def("norm_inf", [](const image& i) { return per_channel(i.norm_inf()); },
             "The matrix inf-norm of each channel (the largest row sum of |v|): a float for one channel, else a tuple.")
        .def("norm_fro", [](const image& i) { return per_channel(i.norm_fro()); },
             "The Frobenius norm of each channel (sqrt of the sum of v * v): a float for one channel, else a tuple.")
        .def("norm2", [](const image& i) { return per_channel(i.norm2()); },
             "The spectral norm of each channel (its largest singular value): a float for one channel, else a tuple.")
        .def("norm_nuc", [](const image& i) { return per_channel(i.norm_nuc()); },
             "The nuclear norm of each channel (the sum of its singular values): a float for one channel, else a tuple.")
        .def("singular_values", [](const image& i, int channel) { return i.singular_values(channel); }, "channel"_a = 0,
             "All the singular values of one channel, the largest first. Costs O(m n min(m, n)) for each sweep: seconds for 1000 x 1000.")
        .def("equal", [](const image& a, const image& b) { return a.equal(b); }, "other"_a,
             "True if the other image has the same size and channels and equal values.")
        .def("allclose", [](const image& a, const image& b, double atol, double rtol) { return a.allclose(b, atol, rtol); }, "other"_a,
             "atol"_a = 1e-8, "rtol"_a = 1e-5, "|a - b| <= atol + rtol * |b| for every value, as numpy.allclose; False for another shape.")
        .def("diff_inf", [](const image& a, const image& b) { return a.diff_inf(b); }, "other"_a,
             "The largest |a - b|. Raises ValueError for another shape.")

        // --- decoding: open(path, *, ...) and decode(bytes-like, *, ...) ---
        // The format is read (needs the GIL) before the decode, which runs without it.
        .def_static(
            "open",
            [](nb::handle source, nb::handle format, bool flip, std::size_t max_bytes, bool exif_orient) {
                // bytes, bytearray, memoryview, an array: the encoded image itself, not a path.
                if (PyObject_CheckBuffer(source.ptr()))
                    throw nb::type_error("Image.open takes a path (str or os.PathLike); for encoded bytes use Image.decode");
                const stb::loader ld = apply_settings(stb::loader(path_of(source)), format, flip, max_bytes, exif_orient);
                nb::gil_scoped_release unlock;
                return ld.run();
            },
            "source"_a, nb::kw_only(), "format"_a = nb::none(), "flip"_a = false,
            "max_bytes"_a = stb::default_max_decode_bytes, "exif_orient"_a = false,
            "Decode an image from a file path (str or os.PathLike). For encoded bytes use Image.decode.\n\n"
            "format      : None keeps the file's format; a PixelFormat (or its name) converts.\n"
            "flip        : flip vertically while decoding.\n"
            "exif_orient : apply the EXIF orientation of a JPEG or PNG, so a phone photo comes out\n"
            "              upright (width and height may swap; a flip is applied after it).\n"
            "max_bytes   : refuse images whose decoded size would exceed this (checked from the\n"
            "              header, before any pixel allocation).\n\n"
            "The same settings as Loader(source).format(..).flip(..).exif_orient(..).max_bytes(..).run().\n"
            "Raises TypeError (not a path), ValueError (bad arguments), DecodeError, LimitError,\n"
            "OSError (unreadable file).")
        .def_static(
            "decode",
            [](const bytes_in& data, nb::handle format, bool flip, std::size_t max_bytes, bool exif_orient) {
                const stb::loader ld = apply_settings(stb::loader(data.data(), data.size()), format, flip, max_bytes, exif_orient);
                nb::gil_scoped_release unlock;
                return ld.run();
            },
            "data"_a, nb::kw_only(), "format"_a = nb::none(), "flip"_a = false,
            "max_bytes"_a = stb::default_max_decode_bytes, "exif_orient"_a = false,
            "Decode an image from encoded bytes (bytes, bytearray, memoryview). For a file use Image.open.\n\n"
            "The settings are those of Image.open.\n"
            "Raises TypeError (not bytes-like), ValueError (bad arguments), DecodeError, LimitError.")

        // --- DLPack import: Image.from_dlpack(x), the mirror of np.from_dlpack(img) ---
        .def_static(
            "from_dlpack",
            [](nb::handle obj, bool copy) {
                if (!nb::hasattr(obj, "__dlpack__"))
                    throw nb::type_error("Image.from_dlpack needs an object with __dlpack__ "
                                         "(a torch/jax/cupy/numpy array, another Image, ...)");
                image img = image_from_array(obj);
                return copy ? img.copy() : std::move(img);
            },
            "obj"_a, nb::kw_only(), "copy"_a = false,
            "An Image from any object that implements DLPack: a torch, jax, cupy or numpy array...\n\n"
            "The array must be uint8 with shape (H, W) or (H, W, 1..4). Like Image(array), a\n"
            "writable C-contiguous CPU array is shared, not copied (the image keeps it alive);\n"
            "read-only or strided ones are copied. copy=True always gives an independent image.\n"
            "Raises TypeError (no __dlpack__, not uint8), ValueError (bad shape).")

        // --- resizing: resizer=None (default), a Resizer, a Resizer.Filter, or a filter name ---
        .def("resize", nb::overload_cast<int, int, const resizer*>(&image::resize, nb::const_),
             "width"_a, "height"_a, "resizer"_a.none() = nb::none(), release(),
             "A new Image of the given size (this one is not modified).\n\n"
             "resizer: None (default Resizer()), a Resizer, a Resizer.Filter, or a filter name such\n"
             "as \"nearest\", \"linear\", \"cubic\", \"bspline\", \"mitchell\", \"box\", \"auto\".\n"
             "A name or Filter is shorthand for Resizer(name); use a Resizer to also set\n"
             "edge/srgb/max_bytes.\n\n"
             "Raises ValueError (bad size or unknown filter name), LimitError (result too large).")
        .def("resize", nb::overload_cast<int, int, resize_filter>(&image::resize, nb::const_),
             "width"_a, "height"_a, "resizer"_a, release())
        .def("resize", nb::overload_cast<int, int, std::string_view>(&image::resize, nb::const_),
             "width"_a, "height"_a, "resizer"_a, release())

        // --- geometry: each returns a new Image, this one is not modified ---
        .def("crop", &image::crop, "x"_a, "y"_a, "width"_a, "height"_a, release(),
             "The width x height rectangle whose top-left corner is (x, y).\n\n"
             "Raises ValueError if the rectangle is not inside the image.")
        .def("flip_horizontal", &image::flip_horizontal, release(), "Mirror left <-> right.")
        .def("flip_vertical", &image::flip_vertical, release(), "Mirror top <-> bottom.")
        .def("rotate90", [](const image& self, int turns) { return self.rotate90(turns); }, "turns"_a = 1, release(),
             "Rotate by `turns` quarter turns counter-clockwise, like numpy.rot90 and Pillow's\n"
             "ROTATE_90 (negative: clockwise).\n"
             "Width and height swap for an odd number of turns.")
        .def("transpose", &image::transpose, release(),
             "Swap rows and columns (mirror across the main diagonal); width and height swap.")
        .def("orient", [](const image& self, int orientation) { return self.orient(orientation); }, "orientation"_a, release(),
             "The upright version of an image stored with this EXIF orientation (1..8, see\n"
             "libstb.exif_orientation): the transform a viewer applies. 1 is a copy.")
        .def(
            "pad",
            [](const image& i, int left, int top, int right, int bottom, nb::handle fill) {
                const auto f = colour_of<4>(fill, std::size_t(i.channels()), "fill");
                nb::gil_scoped_release unlock;
                return i.pad(left, top, right, bottom, f);
            },
            "left"_a = 0, "top"_a = 0, "right"_a = 0, "bottom"_a = 0, nb::kw_only(), "fill"_a = 0,
            "A larger Image with this one inside a border of the given widths (all >= 0).\n\n"
            "fill: the border value, an int for every channel or one value per channel,\n"
            "e.g. (255, 255, 255) for white on RGB or (0, 0, 0, 0) for transparent on RGBA.")
        .def("thumbnail", nb::overload_cast<int, int, const resizer*>(&image::thumbnail, nb::const_),
             "max_width"_a, "max_height"_a, "resizer"_a.none() = nb::none(), release(),
             "Shrink to fit inside max_width x max_height, keeping the aspect ratio. An image\n"
             "that already fits is copied, never enlarged. `resizer` is as in resize().")
        .def("thumbnail", nb::overload_cast<int, int, resize_filter>(&image::thumbnail, nb::const_),
             "max_width"_a, "max_height"_a, "resizer"_a, release())
        .def("thumbnail", nb::overload_cast<int, int, std::string_view>(&image::thumbnail, nb::const_),
             "max_width"_a, "max_height"_a, "resizer"_a, release())

        // --- channels and alpha ---
        .def("convert",
             [](const image& self, nb::handle format) {
                 const stb::pixel_format f = to_format(format);
                 nb::gil_scoped_release unlock;
                 return self.convert(f);
             },
             "format"_a,
             "The same pixels as a PixelFormat (or its name: \"gray\", \"gray_alpha\", \"rgb\", \"rgba\").\n\n"
             "Gray is 0.299 R + 0.587 G + 0.114 B on the stored values (no gamma, as in Pillow),\n"
             "a missing alpha is 255, and a dropped alpha is discarded: use flatten() to blend it\n"
             "onto a background instead. The same format gives a copy.")
        .def(
            "split",
            [](const image& i) {
                std::vector<image> planes;
                {
                    nb::gil_scoped_release unlock;
                    planes = i.split();
                }
                nb::list out;
                for (auto& p : planes) out.append(nb::cast(std::move(p)));
                return nb::tuple(out);
            },
            "A tuple with one single-channel Image per channel.")
        .def_static(
            "merge",
            [](nb::iterable channels) {
                std::vector<nb::object> keep;  // the Images stay alive while we point at them
                std::vector<const image*> ptrs;
                for (nb::handle h : channels) {
                    image* p = nullptr;
                    if (!nb::try_cast<image*>(h, p, /*convert=*/false) || !p)
                        throw nb::type_error("Image.merge needs Image objects");
                    keep.push_back(nb::borrow(h));
                    ptrs.push_back(p);
                }
                nb::gil_scoped_release unlock;
                return image::merge(ptrs);
            },
            "channels"_a,
            "One Image from 1 to 4 single-channel Images of the same size, in channel order\n"
            "(the inverse of split()). Raises ValueError otherwise.")
        .def(
            "blend",
            [](const image& i, const image& overlay, int x, int y, nb::handle mode, float opacity, nb::handle op) {
                const stb::blend_mode m = to_blend_mode(mode);
                const stb::composite_op o = to_composite_op(op);
                nb::gil_scoped_release unlock;
                return i.copy().blend(overlay, x, y, m, opacity, o);
            },
            "overlay"_a, "x"_a = 0, "y"_a = 0, "mode"_a = "normal", "opacity"_a = 1.0f, "op"_a = "source_over",
            "A new Image: this one with `overlay` blended on top at (x, y). `mode` is a BlendMode or its name\n"
            "(\"normal\" is the usual \"over\" operator with straight alpha; \"multiply\", \"screen\", \"overlay\",\n"
            "\"darken\", \"lighten\", \"add\", \"difference\", \"exclusion\", \"color_dodge\", \"color_burn\", \"hard_light\", \"soft_light\", \"hue\", \"saturation\", \"color\" and \"luminosity\" are the Photoshop modes of those names), and\n"
            "`opacity` (0..1) scales the overlay's alpha. `op` is a CompositeOp or its name (\"source_over\", the\n"
            "usual \"over\", by default; the other Porter-Duff operators work inside the overlay's rectangle only). The overlay may hang over the edges (it is\n"
            "clipped) and may have any channel count: without alpha it is opaque, gray is replicated\n"
            "into colour. The result has this image's channel count; if that has no alpha, the\n"
            "overlay's alpha just weights the blend. ValueError for an unknown mode or operator, or an opacity outside 0..1.")
        .def(
            "fill",
            [](const image& i, nb::handle color, int x, int y, std::optional<int> width, std::optional<int> height) {
                const stb::color c = text_colour(color);
                nb::gil_scoped_release unlock;
                return i.copy().fill(c, x, y, width.value_or(i.width()), height.value_or(i.height()));
            },
            "color"_a, "x"_a = 0, "y"_a = 0, "width"_a = nb::none(), "height"_a = nb::none(),
            "A new Image with every pixel, or the rectangle (x, y, width, height) clipped to the image,\n"
            "overwritten with `color`: a Color, (r, g, b), (r, g, b, a) or a string such as \"red\" or\n"
            "\"#ff8800\". No blending: the alpha is stored as is and dropped on a format without alpha; gray\n"
            "formats take the luma. width and height default to the rest of the image.")
        .def("alpha", &image::alpha, release(),
             "The alpha channel as a gray Image (a mask). ValueError if the image has no alpha.")
        .def("with_alpha", &image::with_alpha, "mask"_a, release(),
             "A new Image with `mask` (gray, the same size) as its alpha channel: GRAY -> GRAY_ALPHA, RGB -> RGBA,\n"
             "and an existing alpha is replaced. 0 hides a pixel, 255 shows it.")
        .def("premultiplied", &image::premultiplied, release(),
             "A new Image whose colour channels are multiplied by alpha (c * a / 255, truncated); RGBA and\n"
             "GRAY_ALPHA only, the other formats come back as a copy. The Image does not remember it is\n"
             "premultiplied: blend, the encoders and resize expect straight alpha, so call unpremultiplied()\n"
             "before using the result as an ordinary Image.")
        .def("unpremultiplied", &image::unpremultiplied, release(),
             "The inverse of premultiplied(): c * 255 / a (truncated); alpha 0 gives zeros. The round trip is\n"
             "not exact where alpha is small.")
        .def_static(
            "hstack",
            [](nb::iterable images, int gap, nb::handle background, nb::handle where) {
                return stack_images(images, gap, background, where, true);
            },
            "images"_a, "gap"_a = 0, "background"_a = stb::color::black(), "align"_a = "start",
            "Several Images side by side, `gap` pixels apart. The shorter ones sit at the \"start\" (top),\n"
            "\"center\" or \"end\" (bottom) (an Align or its name); the rest is `background` (a colour as in\n"
            "fill(), black by default). The result has colour if any input has and alpha if any has.")
        .def_static(
            "vstack",
            [](nb::iterable images, int gap, nb::handle background, nb::handle where) {
                return stack_images(images, gap, background, where, false);
            },
            "images"_a, "gap"_a = 0, "background"_a = stb::color::black(), "align"_a = "start",
            "Several Images one above the other, `gap` pixels apart. The narrower ones sit at the \"start\"\n"
            "(left), \"center\" or \"end\" (right); otherwise like hstack().")
        .def(
            "flatten",
            [](const image& i, nb::handle background) {
                const stb::color c = text_colour(background);
                const std::array<std::uint8_t, 3> bg{c.r(), c.g(), c.b()};
                nb::gil_scoped_release unlock;
                return i.flatten(bg);
            },
            "background"_a = stb::color::white(),
            "Blend the alpha channel onto a solid colour (a Color, a string such as \"white\", or (r, g, b); default\n"
            "white; its own alpha is ignored) and\n"
            "drop it: 2 -> 1 channel, 4 -> 3. An image without alpha is copied.")

        // --- encoding: to_* = the bytes of a file, write_* = the same written to `path` ---
        .def("to_png", &image::to_png, "compression"_a = stb::default_png_compression, release(),
             "PNG bytes. compression 1..9: higher is smaller and slower.")
        .def("to_jpg", &image::to_jpg, "quality"_a = stb::default_jpg_quality, release(),
             "JPEG bytes. quality 1..100; alpha, if any, is dropped.")
        .def("to_bmp", &image::to_bmp, release(), "BMP bytes.")
        .def("to_tga", &image::to_tga, "rle"_a = true, release(),
             "TGA bytes, run-length encoded unless rle=False.")
        .def("write_png", &image::write_png, "path"_a, "compression"_a = stb::default_png_compression,
             release(), "Write a PNG file (only after encoding succeeded).")
        .def("write_jpg", &image::write_jpg, "path"_a, "quality"_a = stb::default_jpg_quality, release(),
             "Write a JPEG file (only after encoding succeeded).")
        .def("write_bmp", &image::write_bmp, "path"_a, release(), "Write a BMP file.")
        .def("write_tga", &image::write_tga, "path"_a, "rle"_a = true, release(), "Write a TGA file.")
        .def("write", &image::write, "path"_a, release(),
             "Write to `path` in the format its extension names (.png .jpg .jpeg .bmp .tga,\n"
             "case-insensitive; ValueError otherwise), with default settings. For other\n"
             "settings call write_* directly.")

        // --- accessors and numpy interop ---
        .def_prop_ro("width", &image::width)
        .def_prop_ro("height", &image::height)
        .def_prop_ro("format", &image::format, "The PixelFormat of the pixels (GRAY for an empty image).")
        .def_prop_ro("channels", &image::channels, "Number of channels: 1 to 4 (0 for an empty image).")
        .def_prop_ro("shape",
                     [](const image& i) { return std::make_tuple(i.height(), i.width(), i.channels()); })
        // DLPack: np.from_dlpack(img), torch.from_dlpack(img), jax.numpy.from_dlpack(img),
        // cupy.from_dlpack(img) ... all zero-copy, and libstb imports none of them. The
        // pixels go out as nanobind's own DLPack object (no numpy needed) that keeps this
        // image alive; it speaks both capsule versions, so consumers get a writable view.
        // stream, max_version and dl_device are forwarded; copy=True exports a fresh copy.
        .def(
            "__dlpack__",
            [](nb::handle self, nb::args args, nb::kwargs kwargs) {
                // copy=True is ours to honour (nanobind refuses it): export a fresh copy.
                nb::object owner = nb::borrow(self);
                if (kwargs.contains("copy")) {
                    nb::object want_copy = kwargs["copy"];
                    nb::del(kwargs["copy"]);
                    if (!want_copy.is_none() && nb::cast<bool>(want_copy))
                        owner = nb::cast(nb::cast<stb::image&>(self).copy());
                }
                auto& img = nb::cast<stb::image&>(owner);
                const std::size_t shape[3] = {std::size_t(img.height()), std::size_t(img.width()),
                                              std::size_t(img.channels())};
                nb::ndarray<nb::array_api, std::uint8_t, nb::ndim<3>, nb::device::cpu> a(
                    img.data(), 3, shape, owner);
                return nb::cast(a).attr("__dlpack__")(*args, **kwargs);
            },
            "DLPack export of the pixels (uint8, shape (height, width, channels), no copy).\n"
            "Use np.from_dlpack(img), torch.from_dlpack(img), jax.numpy.from_dlpack(img), ...")
        .def("__dlpack_device__", [](const image&) { return std::make_tuple(1, 0); },  // kDLCPU, device 0
             "(device type, device id): always the CPU.")
        .def(
            "tobytes",
            [](const image& i) {
                return nb::bytes(reinterpret_cast<const char*>(i.data()),
                                 std::size_t(i.height()) * std::size_t(i.width()) * std::size_t(i.channels()));
            },
            "The pixels as bytes, row-major (height, width, channels). A copy; needs no numpy.")
        .def("__array__",
             [](nb::handle self, nb::object dtype, nb::object copy) -> nb::object {
                 nb::object a = nb::cast(pixels_of(self));
                 if (!dtype.is_none()) {
                     nb::module_ np = nb::module_::import_("numpy");
                     if (!np.attr("dtype")(dtype).equal(np.attr("dtype")("uint8")))
                         return a.attr("astype")(dtype);  // always a copy
                 }
                 if (!copy.is_none() && nb::cast<bool>(copy)) return a.attr("copy")();
                 return a;
             },
             "dtype"_a = nb::none(), "copy"_a = nb::none())
        .def_prop_ro(
            "__array_interface__",
            [](nb::handle self) {
                const auto& i = nb::cast<const image&>(self);
                nb::dict d;
                d["version"] = 3;
                // A gray image is reported as (H, W): the shape Pillow (and NumPy's own
                // conventions for single-channel images) expect. np.asarray(img) and
                // img.numpy() still give (H, W, 1): NumPy reads the buffer protocol first.
                d["shape"] = i.channels() == 1 ? nb::make_tuple(i.height(), i.width())
                                               : nb::make_tuple(i.height(), i.width(), i.channels());
                d["typestr"] = "|u1";
                d["data"] = nb::make_tuple(reinterpret_cast<std::uintptr_t>(i.data()), false);
                d["strides"] = nb::none();
                return d;
            },
            "NumPy's array interface (version 3): lets Pillow, and anything else that reads it,\n"
            "take the pixels: PIL.Image.fromarray(img). Keep the Image alive while using the address.")
        .def("numpy",
             [](nb::handle self, nb::object dtype, bool copy) -> nb::object {
                 return self.attr("__array__")(dtype, copy);
             },
             nb::kw_only(), "dtype"_a = nb::none(), "copy"_a = false,
             "The pixels as an ndarray: a view (no copy) unless copy=True or the requested\n"
             "dtype differs from uint8.")
        .def("__repr__", [](const image& i) {
            const std::string_view format = stb::pixel_format_name(i.format());
            return stb::sformat("Image(width=%d, height=%d, format=%.*s)", i.width(), i.height(), int(format.size()), format.data());
        });

    // premultiplied_image: the pixels a rasterizer draws into (0xAARRGGBB words), a type of its own so that
    // nothing that expects straight alpha can be called on it. It cannot view a Python object, so it needs
    // no garbage-collector support.
    nb::class_<stb::premultiplied_image>(
        m, "PremultipliedImage",
        "Pixels multiplied by alpha, one 32-bit word 0xAARRGGBB per pixel (what rasterizers draw into).\n\n"
        "A separate type from Image, which always holds straight alpha: it has no blend, encoder or resize.\n"
        "PremultipliedImage.from_image(img) converts in, .to_image() converts back to straight RGBA.\n"
        "np.asarray(p) is a no-copy (height, width) uint32 view (needs numpy); keep p alive while using it.")
        .def(nb::init<int, int>(), "width"_a, "height"_a,
             "A transparent (all zero) image. ValueError unless width and height are >= 1.")
        .def_static("from_image", &stb::premultiplied_image::from_image, "image"_a, release(),
                    "Premultiply an Image of any format (GRAY, GRAY_ALPHA and RGB are taken as RGBA, opaque).")
        .def("to_image", &stb::premultiplied_image::to_image, release(),
             "A new straight-alpha RGBA Image (colour precision is lost where alpha is small).")
        .def("copy", &stb::premultiplied_image::copy, release(), "A deep copy that owns its pixels.")
        .def_prop_ro("width", &stb::premultiplied_image::width)
        .def_prop_ro("height", &stb::premultiplied_image::height)
        .def_prop_ro("stride", &stb::premultiplied_image::stride, "Bytes between the starts of two rows (0 when empty).")
        .def_prop_ro("empty", &stb::premultiplied_image::empty)
        .def_prop_ro(
            "__array_interface__",
            [](const stb::premultiplied_image& p) {
                if (p.empty()) throw std::invalid_argument("an empty PremultipliedImage has no pixels");
                const std::uint16_t one = 1;
                const bool little = *reinterpret_cast<const std::uint8_t*>(&one) == 1;
                nb::dict d;
                d["version"] = 3;
                d["shape"] = nb::make_tuple(p.height(), p.width());
                d["typestr"] = little ? "<u4" : ">u4";
                d["data"] = nb::make_tuple(reinterpret_cast<std::uintptr_t>(p.data()), false);
                d["strides"] = nb::make_tuple(p.stride(), 4);
                return d;
            },
            "NumPy's array interface (version 3): a (height, width) uint32 view of the pixels, rows `stride`\n"
            "bytes apart. Keep the PremultipliedImage alive while using the address.")
        .def("__repr__", [](const stb::premultiplied_image& p) {
            return stb::sformat("PremultipliedImage(width=%d, height=%d)", p.width(), p.height());
        });

    // Decoding with settings: the source goes in the constructor, every other setting is a call that
    // returns the loader, and run() does the work (and can be called again).
    nb::class_<py_loader>(
        m, "Loader",
        "Decodes an image with settings. The source (a path, or encoded bytes) goes in the constructor;\n"
        "every other setting is a call that returns the loader, so they chain, and run() decodes:\n\n"
        "    photo = Loader(\"holiday.jpg\").exif_orient().format(\"rgb\").max_bytes(1 << 26).run()\n\n"
        "A loader made from bytes keeps them alive (and a bytearray cannot be resized meanwhile).\n"
        "Image.open(path) and Image.decode(data) are the same with the settings as keyword arguments.")
        .def(
            "__init__",
            [](py_loader* self, nb::handle source) {
                bytes_in b;
                if (nb::try_cast(source, b, /*convert=*/false)) new (self) py_loader(std::move(b));
                else new (self) py_loader(path_of(source));
            },
            "source"_a,
            "source is a path (str or os.PathLike) or the encoded bytes (bytes, bytearray, memoryview).\n"
            "Raises TypeError for anything else.")
        .def(
            "format",
            [](py_loader& self, nb::handle format) -> py_loader& {
                self.ld.format(to_format(format));
                return self;
            },
            "format"_a, nb::rv_policy::none, "Convert to this PixelFormat (or its name). Default: keep the file's.")
        .def(
            "flip",
            [](py_loader& self, bool on) -> py_loader& {
                self.ld.flip(on);
                return self;
            },
            "on"_a = true, nb::rv_policy::none, "Flip vertically while decoding. Default off.")
        .def(
            "exif_orient",
            [](py_loader& self, bool on) -> py_loader& {
                self.ld.exif_orient(on);
                return self;
            },
            "on"_a = true, nb::rv_policy::none,
            "Apply the EXIF orientation of a JPEG or PNG, so a phone photo comes out upright. Width and height\n"
            "may swap; with flip, the orientation is applied first. Default off.")
        .def(
            "max_bytes",
            [](py_loader& self, std::size_t bytes) -> py_loader& {
                self.ld.max_bytes(bytes);
                return self;
            },
            "bytes"_a, nb::rv_policy::none,
            "Refuse images whose decoded size would exceed this (checked from the header, before any pixel\n"
            "allocation). Default DEFAULT_MAX_BYTES.")
        .def(
            "run", [](const py_loader& self) { return self.ld.run(); }, release(),
            "Decode. Raises ValueError, DecodeError, LimitError, OSError (unreadable file).");
}
