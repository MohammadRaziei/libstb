#include <cmath>
#include <filesystem>
#include <iostream>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");

    // A cream background of 360 x 240 pixels with an alpha channel.
    stb::image img(360, 240, stb::pixel_format::rgba);
    img.fill(stb::color(250, 248, 240));

    // A heart from two cubic curves, filled, then outlined with a dashed line.
    stb::outline heart;
    heart.move_to(60, 190).cubic_to(-20, 120, 30, 40, 60, 90).cubic_to(90, 40, 140, 120, 60, 190).close();
    stb::fill(img, heart, stb::color("#e63946"));
    stb::stroke_style dashed{3.f};
    dashed.cap = stb::line_cap::round;
    dashed.join = stb::line_join::round;
    dashed.dashes = {8.f, 6.f};
    stb::stroke(img, heart, stb::color("#1d3557"), dashed);

    // A star filled with the even-odd rule (a hole in the middle) and moved by a matrix.
    stb::outline star;
    for (int i = 0; i < 5; ++i) {
        const float a = 2.f * 3.14159265f * float(i * 2) / 5.f;
        const float x = 50.f * std::sin(a), y = -50.f * std::cos(a);
        if (i == 0) star.move_to(x, y);
        else star.line_to(x, y);
    }
    star.close();
    const stb::matrix placed = stb::matrix().translate(200, 90).rotate(0.2f);
    stb::painter(img, star, stb::color("#f4a261")).transform(placed).fill(stb::fill_rule::even_odd);
    stb::painter(img, star, stb::color("#264653")).transform(placed).stroke(stb::stroke_style{2.f});

    // Caps and joins side by side, and a rounded rectangle, through a canvas.
    stb::outline zigzag;
    zigzag.move_to(0, 40).line_to(25, 0).line_to(50, 40).line_to(75, 0);
    stb::canvas canvas(img);
    const stb::line_cap caps[] = {stb::line_cap::butt, stb::line_cap::round, stb::line_cap::square};
    const stb::line_join joins[] = {stb::line_join::miter, stb::line_join::round, stb::line_join::bevel};
    for (int i = 0; i < 3; ++i) {
        canvas.add_outline(zigzag).no_fill().stroke(10, "#2a9d8f").cap(caps[i]).join(joins[i]).transform(stb::matrix::translation(255.f, 20.f + 62.f * float(i))).opacity(0.9f);
    }
    const stb::outline rounded = stb::outline().add_rounded_rect(15, 15, 120, 40, 12);
    canvas.add_outline(rounded).fill({0, 0, 0, 40}).stroke(1.5f, "#555555");
    canvas.finish().write("out/outlines.png");
    const auto b = heart.bounds();  // empty for an empty outline
    std::cout << "bounds of the heart: [" << std::lround(b->x0) << ", " << std::lround(b->y0) << ", " << std::lround(b->x1) << ", " << std::lround(b->y1) << "]\n";
}
