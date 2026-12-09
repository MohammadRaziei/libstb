#include <vector>

#include "stb.h"

int main() {
    stb::path("out").mkdirs();

    const stb::image badge = stb::image::open("badge.png");  // RGBA: a disc with a soft, transparent rim
    const stb::image photo = stb::image::open("chelsea.png");  // RGB
    stb::print("badge has ", badge.channels(), " channels, photo has ", photo.channels());

    // convert() changes the channel count.
    const stb::image gray = photo.convert(stb::pixel_format::gray);
    const stb::image rgba = photo.convert(stb::pixel_format::rgba);
    stb::print("alpha that convert adds: ", int(rgba(0, 0, 3)));
    stb::print("channels after dropping alpha: ", badge.convert(stb::pixel_format::rgb).channels());

    // split() gives one single-channel image per channel, merge() puts them back in any order.
    const std::vector<stb::image> planes = photo.split();
    const stb::image swapped = stb::image::merge(std::vector<const stb::image*>{&planes[2], &planes[1], &planes[0]});
    stb::print("split into ", planes.size(), " images");

    // blend() lays one image over another at (x, y): the usual "over". It changes the image it is called on, so copy first.
    const stb::image placed = photo.copy().blend(badge, 20, 30);
    const stb::image shaded = photo.copy().blend(badge, 200, 30, stb::blend_mode::multiply, 0.8f);

    // flatten() blends the alpha onto a color and drops it.
    const stb::image on_white = badge.flatten();
    const stb::image on_blue = badge.flatten({20, 40, 160});
    stb::print("flatten: ", badge.channels(), " -> ", on_white.channels(), " channels");

    gray.write("out/gray.png");
    swapped.write("out/swapped.png");
    placed.write("out/placed.png");
    shaded.write("out/shaded.png");
    on_white.write("out/on_white.png");
    on_blue.write("out/on_blue.png");
}
