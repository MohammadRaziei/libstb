import os

import libstb as stb

os.makedirs("out", exist_ok=True)
camera = stb.Image.open("camera.png")
camera.write("out/original.png")


def mean(img):
    """The mean value of all the channels, as a whole number."""
    data = img.tobytes()
    return sum(data) // len(data)


def same(a, b):
    return "yes" if a.tobytes() == b.tobytes() else "no"


# gamma(img, g) gives a new image and leaves img as it was.
copy = stb.gamma(camera, 1.8)
print("original after gamma:", mean(camera), "the copy:", mean(copy))

# gamma_inplace(img, g) changes the pixels img already has: no second picture is made.
work = camera.copy()
stb.gamma_inplace(work, 1.8)
print("in place gives the same bytes:", same(work, copy))

# The method form returns the image itself, so in place calls chain. Alpha is never changed.
work.levels_inplace(0.1, 0.9).write("out/chained.png")
print("chained:", mean(work))

# The same for the morphology functions, on a mask.
mask = stb.threshold(camera, stb.otsu_threshold(camera))
se = stb.structuring_element("ellipse", 7)
eroded = stb.erode(mask, se)
stb.erode_inplace(mask, se)
print("erode in place gives the same bytes:", same(mask, eroded))
mask.write("out/eroded.png")
