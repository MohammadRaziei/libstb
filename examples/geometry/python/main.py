import os

import libstb as stb

os.makedirs("out", exist_ok=True)

# A cat, so every flip and turn is easy to see.
img = stb.Image.open("chelsea.png").thumbnail(240, 160)
print("source:", img.width, "x", img.height)

# The rectangle (x, y, width, height) has to lie inside the image.
face = img.crop(80, 20, 100, 100)
print("crop:", face.width, "x", face.height)

mirrored = img.flip_horizontal()
upside_down = img.flip_vertical()
turned = img.rotate90()  # one quarter turn counter-clockwise
print("rotate90:", turned.width, "x", turned.height)
transposed = img.transpose()  # swap rows and columns

# A border of the given widths: left, top, right, bottom.
framed = img.pad(10, 10, 10, 10, fill=(255, 255, 255))
print("pad:", framed.width, "x", framed.height)

# A thumbnail fits in the box and never enlarges.
small = img.thumbnail(64, 64)
print("thumbnail:", small.width, "x", small.height)
print("already small enough:", img.thumbnail(1000, 1000).width, "x", img.thumbnail(1000, 1000).height)

# Nothing above changed the source.
print("source:", img.width, "x", img.height)

sheet = stb.Image.hstack([img, mirrored, upside_down, turned, transposed, framed], gap=8, background="white", align="center")
sheet.write("out/geometry.png")
face.write("out/face.png")
