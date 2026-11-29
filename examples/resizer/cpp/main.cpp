#include <filesystem>
#include <iomanip>
#include <iostream>
#include <string>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");
    const stb::image img = stb::image::open("astronaut.png");
    std::cout << std::fixed << std::setprecision(2);

    // A resizer holds the settings of a resize: the filter, the edge, whether to blend in linear light, a size limit.
    // resize(w, h) with no resizer uses a default one: the automatic filter, clamp, linear light.
    const stb::resizer linear_light(stb::resize_filter::mitchell);
    const stb::resizer plain_srgb = stb::resizer(stb::resize_filter::mitchell).srgb(false);
    const stb::image linear = img.resize(64, 64, &linear_light);
    const stb::image plain = img.resize(64, 64, &plain_srgb);
    linear.write("out/linear_light.png");
    plain.write("out/plain_srgb.png");
    std::cout << "linear light against plain sRGB: mean absolute difference " << stb::mae(linear, plain) << "\n";

    // The edge says what lies outside the picture, which only matters near the border.
    const stb::image small = img.thumbnail(32, 32);
    const stb::resizer clamp_cubic = stb::resizer(stb::resize_filter::catmull_rom).edge(stb::resize_edge::clamp);
    const stb::image clamped = small.resize(256, 256, &clamp_cubic);
    const std::pair<const char*, stb::resize_edge> edges[] = {
        {"clamp", stb::resize_edge::clamp}, {"reflect", stb::resize_edge::reflect}, {"wrap", stb::resize_edge::wrap}, {"zero", stb::resize_edge::zero}};
    for (const auto& [name, edge] : edges) {
        const stb::resizer r = stb::resizer(stb::resize_filter::catmull_rom).edge(edge);
        const stb::image result = small.resize(256, 256, &r);
        result.write(std::string("out/edge_") + name + ".png");
        std::cout << "edge " << name << " against clamp: mean absolute difference " << stb::mae(result, clamped) << "\n";
    }

    // One resizer can be used again and again.
    const stb::resizer resizer(stb::resize_filter::cubic_bspline);
    std::cout << "one resizer, three sizes:";
    for (int w : {48, 96, 192}) std::cout << (w == 48 ? " [" : ", ") << img.resize(w, w, &resizer).width();
    std::cout << "]\n";

    // A limit on the memory of the result, checked before anything is allocated.
    try {
        const stb::resizer limited = stb::resizer().max_bytes(1 << 20);
        img.resize(20000, 20000, &limited);
    } catch (const stb::limit_error&) {
        std::cout << "20000 x 20000 over a 1 MiB limit: limit error\n";
    }
}
