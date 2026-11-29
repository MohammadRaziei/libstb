import os

import libstb as stb

os.makedirs("out", exist_ok=True)
img = stb.Image.open("chelsea.png")
w, h = img.width, img.height

# An affine warp takes the points of the source to the points of the result. Read the chain from the bottom up:
# move the center to the origin, scale, rotate, move it back.
m = stb.Matrix().translate(w / 2, h / 2).rotate(0.3).scale(0.7, 0.7).translate(-w / 2, -h / 2)
rotated = stb.warp_affine(img, m)  # outside the source is black, by default
rotated.write("out/rotated.png")
stb.warp_affine(img, m, edge="clamp").write("out/rotated_clamp.png")

# A perspective warp is given by four points and where they go.
corners = [(0, 0), (w, 0), (w, h), (0, h)]
leaning = [(60, 40), (w - 40, 0), (w - 10, h - 20), (10, h)]
homography = stb.Homography.from_quad(corners, leaning)
stb.warp_perspective(img, homography, w, h).write("out/leaning.png")
x, y = homography.map(w / 2, h / 2)
print(f"the center of the picture goes to ({round(x)}, {round(y)})")

# The other way: take the four corners of a tilted card and make them the corners of a flat picture.
card = [(70, 30), (w - 60, 10), (w - 30, h - 40), (40, h - 20)]
flat = stb.Homography.from_quad(card, [(0, 0), (240, 0), (240, 160), (0, 160)])
stb.warp_perspective(img, flat, 240, 160).write("out/straightened.png")
