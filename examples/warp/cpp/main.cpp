#include <cmath>
#include <filesystem>
#include <iostream>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");
    const stb::image img = stb::image::open("chelsea.png");
    const float w = float(img.width()), h = float(img.height());

    // An affine warp takes the points of the source to the points of the result. Read the chain from the bottom up:
    // move the center to the origin, scale, rotate, move it back.
    const stb::matrix m = stb::matrix().translate(w / 2, h / 2).rotate(0.3f).scale(0.7f, 0.7f).translate(-w / 2, -h / 2);
    stb::warp_affine(img, m).write("out/rotated.png");  // outside the source is black, by default
    stb::warp_affine(img, m, 0, 0, stb::interpolation_method::bilinear, stb::edge_mode::clamp).write("out/rotated_clamp.png");

    // A perspective warp is given by four points and where they go.
    const stb::point corners[4] = {{0, 0}, {w, 0}, {w, h}, {0, h}};
    const stb::point leaning[4] = {{60, 40}, {w - 40, 0}, {w - 10, h - 20}, {10, h}};
    const auto homography = stb::homography::from_quad(corners, leaning);
    stb::warp_perspective(img, *homography, img.width(), img.height()).write("out/leaning.png");
    const stb::point p = homography->map(w / 2, h / 2);
    std::cout << "the center of the picture goes to (" << std::lround(p.x) << ", " << std::lround(p.y) << ")\n";

    // The other way: take the four corners of a tilted card and make them the corners of a flat picture.
    const stb::point card[4] = {{70, 30}, {w - 60, 10}, {w - 30, h - 40}, {40, h - 20}};
    const stb::point flat_corners[4] = {{0, 0}, {240, 0}, {240, 160}, {0, 160}};
    const auto flat = stb::homography::from_quad(card, flat_corners);
    stb::warp_perspective(img, *flat, 240, 160).write("out/straightened.png");
}
