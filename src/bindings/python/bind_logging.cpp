#include <nanobind/stl/string.h>

#include <string>

#include "binding.hpp"
#include "stb/logging.hpp"
#include "stb/nanobind/logging.hpp"

// The bridge from stb::logging to Python's `logging` is stb/nanobind/logging.hpp (part of the installed SDK, so that a
// binding built on libstb bridges its own tree from its own module). Here it bridges "libstb".

void bind_logging(nb::module_& m) {
    m.def("logging_bridge", [](bool enabled, const std::string& name) { stb::nanobind::logging_bridge(enabled, name); },
          nb::arg("enabled"), nb::arg("name") = "libstb",
          "Send the log records of the C++ logger `name` and everything below it to Python's `logging`, under\n"
          "the same names (True: the state of \"libstb\" after `import libstb`), or stop doing so (False: the\n"
          "logger goes back to its own output, the environment variable NAME_LOG and stderr). It is for the tree\n"
          "of this module: a Python extension built on libstb bridges its own tree from its own module, with\n"
          "stb::nanobind::logging_bridge(true, \"novasvg\") of <stb/nanobind/logging.hpp>.");

    // Private: lets the tests emit a record through the C++ side of the bridge.
    m.def("_log", [](const std::string& name, int level, const std::string& message) {
        stb::logging::get_logger(name).log(static_cast<stb::logging::level>(level), "%s", message.c_str());
    });

    stb::nanobind::logging_bridge(true, "libstb");
}
