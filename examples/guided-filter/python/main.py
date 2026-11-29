import os

import libstb as stb

os.makedirs("out", exist_ok=True)
img = stb.Image.open("astronaut.png").thumbnail(256, 256)

# guided_filter(img, radius, eps): smooths inside every (2 * radius + 1) square and keeps the edges of the guide.
# eps is in units of the full range squared: 1e-3 is gentle, and a larger value smooths more.
gentle = stb.guided_filter(img, 6, 0.001)
strong = stb.guided_filter(img, 6, 0.05)
blur = stb.gaussian_blur(img, 4.0)
gentle.write("out/gentle.png")
strong.write("out/strong.png")
blur.write("out/blur.png")
print(f"eps 0.001: mean absolute change {stb.mae(img, gentle):.2f}")
print(f"eps 0.05: mean absolute change {stb.mae(img, strong):.2f}")
print(f"gaussian blur, sigma 4: mean absolute change {stb.mae(img, blur):.2f}")

# The guide can be another picture of the same size, gray or color: here the edges of the gray version steer the smoothing.
guided = stb.guided_filter(img, 6, 0.01, img.convert(stb.PixelFormat.GRAY))
guided.write("out/gray_guide.png")
print("with a gray guide the result has", guided.channels, "channels")

# A radius of 0 changes nothing.
print("radius 0 changes the picture:", "no" if stb.guided_filter(img, 0, 0.01).tobytes() == img.tobytes() else "yes")
