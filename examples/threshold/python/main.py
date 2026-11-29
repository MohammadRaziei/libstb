import os

import libstb as stb

os.makedirs("out", exist_ok=True)
camera = stb.Image.open("camera.png")


def white(mask):
    """How many pixels of a mask are 255."""
    return sum(1 for value in mask.tobytes() if value)


# A fixed level: 255 above it, 0 at or below it.
fixed = stb.threshold(camera, 128)
fixed.write("out/fixed.png")
print("level 128:", white(fixed), "white pixels")

# Otsu's method looks for the level that best separates two groups of pixels.
level = stb.otsu_threshold(camera)
otsu = stb.threshold(camera, level)
otsu.write("out/otsu.png")
print("otsu level:", level, "->", white(otsu), "white pixels")

# A local level: a pixel is white when it is brighter than the mean of its 31 x 31 neighbourhood, minus 5.
local = stb.adaptive_threshold(camera, 15, 5.0, "mean")
local.write("out/adaptive.png")
print("adaptive:", white(local), "white pixels")

# invert flips the result.
inverted = stb.threshold(camera, level, invert=True)
print("otsu and its inverse add up to", white(otsu) + white(inverted), "pixels of", camera.width * camera.height)
