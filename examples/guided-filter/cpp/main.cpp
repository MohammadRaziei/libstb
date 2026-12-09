
#include "stb.h"

int main() {
    stb::path("out").mkdirs();
    const stb::image img = stb::image::open("astronaut.png").thumbnail(256, 256);

    // guided_filter(img, radius, eps): smooths inside every (2 * radius + 1) square and keeps the edges of the guide.
    // eps is in units of the full range squared: 1e-3 is gentle, and a larger value smooths more.
    const stb::image gentle = stb::guided_filter(img, 6, 0.001f);
    const stb::image strong = stb::guided_filter(img, 6, 0.05f);
    const stb::image blur = stb::gaussian_blur(img, 4.f);
    gentle.write("out/gentle.png");
    strong.write("out/strong.png");
    blur.write("out/blur.png");
    stb::print("eps 0.001: mean absolute change ", stb::sformat("%.2f", stb::mae(img, gentle)));
    stb::print("eps 0.05: mean absolute change ", stb::sformat("%.2f", stb::mae(img, strong)));
    stb::print("gaussian blur, sigma 4: mean absolute change ", stb::sformat("%.2f", stb::mae(img, blur)));

    // The guide can be another picture of the same size, gray or color: here the edges of the gray version steer the smoothing.
    // In C++ the guide comes before the radius.
    const stb::image guided = stb::guided_filter(img, img.convert(stb::pixel_format::gray), 6, 0.01f);
    guided.write("out/gray_guide.png");
    stb::print("with a gray guide the result has ", guided.channels(), " channels");

    // A radius of 0 changes nothing.
    const stb::image same = stb::guided_filter(img, 0, 0.01f);
    stb::print("radius 0 changes the picture: ", (same.equal(img) ? "no" : "yes"));
}
