import os

import libstb as stb

os.makedirs("out", exist_ok=True)
img = stb.Image.open("astronaut.png").thumbnail(256, 256)

# Each filter returns a new image and leaves its input alone.
results = {
    "gaussian": stb.gaussian_blur(img, 3.0),  # sigma, in pixels
    "box": stb.box_blur(img, 4),  # radius
    "median": stb.median_filter(img, 2),  # radius
    "bilateral": stb.bilateral_filter(img, 5, 3.0, 0.1),  # radius, sigma_space, sigma_range (0 to 1)
    "unsharp": stb.unsharp_mask(img, 2.0, 1.5),  # sigma, amount
    "pixelize": stb.pixelize(img, 12),  # block size
}
for name, result in results.items():
    result.write(f"out/{name}.png")
    print(f"{name}: mean absolute change {stb.mae(img, result):.2f}")

# Canny finds edges: a gray mask, 255 on an edge, one pixel wide.
edges = stb.canny(img.convert(stb.PixelFormat.GRAY), 0.1, 0.2, 1.0)
edges.write("out/canny.png")

# The edge mode says what lies outside the picture when a filter reaches past the border.
zero = stb.gaussian_blur(img, 10.0, edge="zero")
mirror = stb.gaussian_blur(img, 10.0, edge="mirror")
print(f"zero against mirror at the border: {stb.mae(zero, mirror):.2f}")
