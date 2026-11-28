#include <filesystem>
#include <iostream>
#include <utility>
#include <vector>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");
    const stb::image photo = stb::image::open("chelsea.png");
    const stb::image badge = stb::image::open("badge.png");

    // A blend mode says how the colors of the overlay mix with the colors below it. blend() changes the image it is called on, so copy first.
    const stb::blend_mode modes[] = {stb::blend_mode::normal,     stb::blend_mode::multiply,   stb::blend_mode::screen,
                                     stb::blend_mode::overlay,    stb::blend_mode::difference, stb::blend_mode::luminosity};
    std::vector<stb::image> tiles;
    for (const stb::blend_mode mode : modes) tiles.push_back(photo.copy().blend(badge, 140, 70, mode).thumbnail(225, 150));
    const stb::image top = stb::image::hstack(std::vector<const stb::image*>{&tiles[0], &tiles[1], &tiles[2]}, 6, "white");
    const stb::image bottom = stb::image::hstack(std::vector<const stb::image*>{&tiles[3], &tiles[4], &tiles[5]}, 6, "white");
    stb::image::vstack({&top, &bottom}, 6, "white").write("out/modes.png");

    // Opacity weakens the whole overlay.
    photo.copy().blend(badge, 140, 70, stb::blend_mode::normal, 0.5f).write("out/half.png");

    // A mask is a gray image: 255 shows the overlay, 0 hides it. This one fades from left to right.
    stb::image mask(badge.width(), badge.height(), stb::pixel_format::gray);
    for (int y = 0; y < mask.height(); ++y)
        for (int x = 0; x < mask.width(); ++x) mask(x, y) = std::uint8_t(x * 255 / (mask.width() - 1));
    std::cout << "mask: " << mask.width() << " x " << mask.height() << " , " << mask.channels() << " channel\n";
    const stb::image faded = badge.convert(stb::pixel_format::rgb).with_alpha(mask);
    photo.copy().blend(faded, 140, 70).write("out/faded.png");
    const stb::image back = faded.alpha();
    std::cout << "alpha() gives the mask back: " << (std::equal(back.data(), back.data() + mask.width() * mask.height(), mask.data()) ? "yes" : "no") << "\n";

    // A Porter-Duff operator says how the alpha is shared. destination_out cuts the overlay's shape out of the picture.
    photo.convert(stb::pixel_format::rgba).blend(badge, 140, 70, stb::blend_mode::normal, 1.0f, stb::composite_op::destination_out).write("out/cutout.png");

    // A canvas takes images too, with their own mode and opacity.
    stb::canvas canvas(photo);
    canvas.add_image(badge, 20, 20).blend(stb::blend_mode::multiply).opacity(0.8f);
    canvas.add_image(badge, 260, 110).blend(stb::blend_mode::screen).opacity(0.8f);
    canvas.finish().write("out/canvas_images.png");
}
