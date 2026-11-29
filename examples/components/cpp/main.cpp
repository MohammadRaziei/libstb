#include <algorithm>
#include <filesystem>
#include <iostream>

#include "stb.h"

int main() {
    std::filesystem::create_directories("out");
    const stb::image camera = stb::image::open("camera.png");

    // A mask, with the specks removed.
    stb::image mask(stb::threshold(camera, std::uint8_t(stb::otsu_threshold(camera))));
    mask = stb::image(stb::morph_open(mask, stb::structuring_element(stb::morph_shape::ellipse, 5)));

    // Pieces of white that touch (four neighbours: up, down, left, right) are one piece.
    const stb::components pieces = stb::connected_components(mask);
    std::cout << "pieces: " << pieces.count << "\n";

    // stats has one entry per piece: area, bounding box and center of mass. stats[i] is the piece labelled i + 1.
    int largest = 0;
    for (const stb::component_stat& s : pieces.stats) largest = std::max(largest, s.area);
    std::cout << "largest piece: " << largest << " pixels\n";

    // A box around every piece of at least 2000 pixels, on the photograph.
    stb::canvas canvas(camera.convert(stb::pixel_format::rgb));
    int boxes = 0;
    for (const stb::component_stat& s : pieces.stats) {
        if (s.area >= 2000) {
            canvas.add_rect(s.x, s.y, s.width, s.height).no_fill().stroke(3, "#e63946");
            ++boxes;
        }
    }
    canvas.finish().write("out/boxes.png");
    std::cout << "boxes drawn: " << boxes << "\n";
    mask.write("out/mask.png");
}
