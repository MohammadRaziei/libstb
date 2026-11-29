#include <cmath>
#include <filesystem>
#include <iostream>
#include <utility>

#include "stb.h"

static void print_box(const char* what, const stb::outline_bounds& b) {
    std::cout << what << ": (" << std::lround(b.x0) << ", " << std::lround(b.y0) << ", " << std::lround(b.x1) << ", " << std::lround(b.y1) << ")\n";
}

int main() {
    std::filesystem::create_directories("out");

    // A matrix is built by calls that each apply to a point first; read the chain from the bottom up.
    const stb::matrix m = stb::matrix().translate(100, 50).rotate(0.5f).scale(2, 2);
    std::cout << "a new matrix is the identity: " << (stb::matrix().is_identity() ? "yes" : "no") << " | this one: " << (m.is_identity() ? "yes" : "no") << "\n";

    const stb::point p = m.map(10, 0);
    std::cout << "(10, 0) goes to (" << std::lround(p.x) << ", " << std::lround(p.y) << ")\n";
    const stb::point in[2] = {{0, 0}, {40, 0}};
    stb::point out[2];
    m.map(in, out, 2);
    std::cout << "two points at once: [(" << std::lround(out[0].x) << ", " << std::lround(out[0].y) << "), (" << std::lround(out[1].x) << ", " << std::lround(out[1].y) << ")]\n";

    // A box mapped through a rotation is the box around its four corners: larger than the box.
    const stb::outline_bounds mapped = m.map_rect({0, 0, 40, 20});
    std::cout << "the box (0, 0, 40, 20) becomes (" << std::lround(mapped.x0) << ", " << std::lround(mapped.y0) << ", " << std::lround(mapped.x1) << ", "
              << std::lround(mapped.y1) << ")\n";

    // Matrices combine: then() applies this one first and the next second. inverse() undoes one, or is empty.
    const stb::point g = stb::matrix::scaling(2).then(stb::matrix::translation(5, 0)).map(1, 0);
    std::cout << "scale 2 then move 5: (1, 0) goes to (" << std::lround(g.x) << ", " << std::lround(g.y) << ")\n";
    const stb::point back = m.inverse()->map(m.map(10, 0));
    std::cout << "inverse undoes it: (10, 0) comes back as (" << std::lround(back.x) << ", " << std::lround(back.y) << ")\n";
    std::cout << "a matrix that flattens has no inverse: " << (stb::matrix::scaling(0, 1).inverse().has_value() ? "no" : "yes") << "\n";

    // An outline has two boxes: the one around all its points, control points included, and the exact one of what it draws.
    stb::outline heart;
    heart.move_to(60, 190).cubic_to(-20, 120, 30, 40, 60, 90).cubic_to(90, 40, 140, 120, 60, 190).close();
    const stb::outline_bounds control = *heart.bounds();
    const stb::outline_bounds exact = *heart.tight_bounds();
    print_box("control box", control);
    print_box("exact box", exact);
    const stb::point pen = *heart.current_point();
    std::cout << "the pen is at: (" << std::lround(pen.x) << ", " << std::lround(pen.y) << ")\n";
    print_box("moved copy, exact box", *heart.transformed(stb::matrix().translate(60, 0)).tight_bounds());

    // Both boxes on the heart. A canvas rectangle takes whole pixels.
    stb::image img(260, 220, stb::pixel_format::rgba);
    img.fill(stb::color(250, 248, 240));
    stb::canvas canvas(img);
    canvas.add_outline(heart).fill("#f4a9a8");
    const std::pair<stb::outline_bounds, const char*> boxes[] = {{control, "#e63946"}, {exact, "#1d3557"}};
    for (const auto& [box, color] : boxes) {
        const int x0 = int(std::lround(box.x0)), y0 = int(std::lround(box.y0)), x1 = int(std::lround(box.x1)), y1 = int(std::lround(box.y1));
        canvas.add_rect(x0, y0, x1 - x0, y1 - y0).no_fill().stroke(1.5f, color);
    }
    canvas.finish().write("out/bounds.png");
}
