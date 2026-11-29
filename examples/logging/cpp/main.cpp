#include <iostream>
#include <set>
#include <string>

#include "stb.h"

int main() {
    namespace lg = stb::logging;

    // libstb logs to a logger named "libstb" with children such as "libstb.decode".
    // It is silent unless a level lets its messages through.
    std::multiset<std::string> names;
    lg::logger& library = lg::get_logger("libstb");
    library.set_level(lg::level::debug);
    library.add_handler(lg::callback_handler([&](const lg::record& r) { names.insert(std::string(r.name)); }));

    const stb::image img = stb::image::open("astronaut.png").resize(3000, 2000);
    std::cout << "loggers heard: ";
    const std::set<std::string> unique(names.begin(), names.end());
    bool first = true;
    for (const std::string& name : unique) {
        std::cout << (first ? "" : ", ") << name;
        first = false;
    }
    std::cout << "\n";

    // A level silences it again.
    const std::size_t heard = names.size();
    library.set_level(lg::level::critical);
    img.resize(750, 500);
    std::cout << "new records at level critical: " << names.size() - heard << "\n";

    // Your own messages go through the same machinery.
    lg::logger& mine = lg::get_logger("myapp");
    mine.add_handler(lg::stream_handler(stdout)).set_formatter(lg::formatter("%(levelname)s %(name)s: %(message)s"));
    mine.set_level(lg::level::info);
    mine.info("done");
}
