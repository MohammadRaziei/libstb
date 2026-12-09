#include <string>

#include "stb.h"


int main() {
    const stb::path out = "out";
    out.mkdirs();

    const stb::image img = stb::image::open("astronaut.png");
    stb::print(img.width(), "x", img.height());

    // Shrink with the default filter, then enlarge the tiny result with each filter by name.
    const stb::image tiny = img.resize(64, 64);
    tiny.write(out / "tiny.png");
    stb::print(tiny.width(), "x", tiny.height());

    for (const char* name : {"nearest", "linear", "cubic", "bspline", "mitchell"}) {
        tiny.resize(256, 256, name).write(out / (std::string(name) + ".png"));
    }
}
