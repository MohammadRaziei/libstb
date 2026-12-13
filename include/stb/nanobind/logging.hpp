// The bridge from stb::logging to Python's `logging`, for a Python extension built on libstb.
//
//   #include <stb/nanobind/logging.hpp>
//   NB_MODULE(novasvg_py, m) { stb::nanobind::logging_bridge(true, "novasvg"); ... }
//
// A callback_handler on the logger `name` hands every record of its tree (the whole "novasvg.*" tree propagates to
// it) to logging.getLogger(record.name).log(levelno, message). Levels are numerically the same in both worlds, and
// the dotted names ("novasvg.svg") become the same hierarchy in Python, so there is nothing to translate. Filtering
// belongs to Python: while a bridge is installed the C++ logger is opened to debug (unless its environment
// variable is set, NOVASVG_LOG for "novasvg": an explicit choice of the user is kept), and the Python logger's
// level decides what is shown.
//
// It belongs in the extension that owns the logger tree, not in libstb's Python module: the records of a logger
// are in the registry of the libstb the extension is linked with, and a handler is only seen there. A libstb
// that is a shared library has one registry in the process, but the musllinux wheel of libstb has its own static
// copy of the core inside libstb_py (so `libstb.logging_bridge(True, "novasvg")` would listen to the wrong one).
// An extension that calls logging_bridge() always listens to the registry it logs to.
//
// Header-only; needs nanobind's headers, which the including project provides (as for stb/nanobind/path.hpp).
// Call it with the GIL held (at module initialization, or from a function Python calls). Call it once per tree.
#pragma once

#include <nanobind/nanobind.h>
#include <nanobind/stl/string.h>

#include <cctype>
#include <map>
#include <string>

#include "stb/logging.hpp"
#include "stb/util.hpp"

namespace stb::nanobind {

namespace detail {

namespace nb = ::nanobind;

struct bridge {
    stb::logging::callback_handler* handler;  // owned by the logger
    stb::logging::level previous_level;       // the logger's level before install
};

// What a record needs from Python, made once. Python's own loggers are looked up once per name and kept, and a record
// is built into Python strings only when that logger is enabled for it: when Python's level filters it out (the usual
// case at WARNING) the cost is one cached dict lookup and one isEnabledFor call. It is freed by an atexit hook, while
// the interpreter is still whole: the hook first removes the handlers, so no record can arrive any more, then drops
// these references under the GIL. A destructor of a static would run after the interpreter is gone and touch it.
struct state {
    nb::object get_logger;                    // logging.getLogger
    nb::dict loggers;                         // record name -> logging.Logger
    std::map<std::string, bridge> bridges;    // logger name -> its bridge
};

inline state*& instance() {
    static state* s = nullptr;
    return s;
}

// "libstb" -> LIBSTB_LOG, "novasvg" -> NOVASVG_LOG, "my.lib" -> MY_LIB_LOG.
inline std::string env_name(const std::string& logger) {
    std::string out;
    for (char ch : logger) out += std::isalnum(static_cast<unsigned char>(ch)) ? static_cast<char>(std::toupper(static_cast<unsigned char>(ch))) : '_';
    return out + "_LOG";
}

inline void forward(const stb::logging::record& r) {
    // Never throw into libstb (a logger must not make the call that logs fail), never touch Python once it is shut down
    // (Py_IsFinalizing is not in the stable ABI an extension is built for; Py_IsInitialized turns false early enough in
    // Py_FinalizeEx).
    if (!Py_IsInitialized()) return;
    try {
        nb::gil_scoped_acquire gil;
        state* s = instance();
        if (s == nullptr) return;  // read under the GIL: the atexit hook frees it under the GIL too
        const nb::str name(r.name.data(), r.name.size());
        nb::object lg;
        if (PyObject* hit = PyDict_GetItemWithError(s->loggers.ptr(), name.ptr())) {  // borrowed
            lg = nb::borrow(hit);
        } else {
            if (PyErr_Occurred()) throw nb::python_error();
            lg = s->get_logger(name);
            s->loggers[name] = lg;
        }
        const int level = static_cast<int>(r.levelno);
        if (!nb::cast<bool>(lg.attr("isEnabledFor")(level))) return;
        lg.attr("log")(level, nb::str(r.message.data(), r.message.size()));
    } catch (...) {
    }
}

inline void remove_all(state& s) {
    for (auto it = s.bridges.begin(); it != s.bridges.end(); it = s.bridges.begin()) {
        stb::logging::logger& lg = stb::logging::get_logger(it->first);
        lg.remove_handler(*it->second.handler);
        if (stb::env(env_name(it->first).c_str()).empty()) lg.set_level(it->second.previous_level);
        s.bridges.erase(it);
    }
}

}  // namespace detail

// The same name and arguments as libstb.logging_bridge(enabled, name) of the Python module.
// enabled = true: send the records of the logger `name` and everything below it to Python's `logging`, under the same
// names. enabled = false: stop doing so (the logger goes back to its own output, the environment variable NAME_LOG
// and stderr). Doing either twice is harmless.
inline void logging_bridge(bool enabled, const std::string& name) {
    namespace nb = ::nanobind;
    detail::state*& s = detail::instance();
    if (s == nullptr) {
        if (!enabled) return;
        s = new detail::state{nb::module_::import_("logging").attr("getLogger"), nb::dict(), {}};
        // At interpreter exit: stop the bridges, then release the Python objects they hold (they would otherwise stay
        // referenced for ever). Runs with the GIL, before finalization starts.
        nb::module_::import_("atexit").attr("register")(nb::cpp_function([] {
            detail::state*& st = detail::instance();
            if (st == nullptr) return;
            detail::remove_all(*st);
            delete st;
            st = nullptr;
        }));
    }
    stb::logging::logger& lg = stb::logging::get_logger(name);
    const auto it = s->bridges.find(name);
    if (enabled == (it != s->bridges.end())) return;
    const bool keep_level = !stb::env(detail::env_name(name).c_str()).empty();
    if (enabled) {
        const stb::logging::level previous = lg.get_level();
        s->bridges[name] = {&lg.add_handler(stb::logging::callback_handler(detail::forward)), previous};
        if (!keep_level) lg.set_level(stb::logging::level::debug);
    } else {
        lg.remove_handler(*it->second.handler);
        if (!keep_level) lg.set_level(it->second.previous_level);
        s->bridges.erase(it);
    }
}

}  // namespace stb::nanobind
