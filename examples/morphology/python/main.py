import os

import libstb as stb

os.makedirs("out", exist_ok=True)
camera = stb.Image.open("camera.png")
mask = stb.threshold(camera, stb.otsu_threshold(camera))
mask.write("out/mask.png")


def white(image):
    return sum(1 for value in image.tobytes() if value)


# The structuring element is the neighbourhood every pixel looks at: here an ellipse, 7 pixels across.
se = stb.structuring_element("ellipse", 7)

results = {
    "erode": stb.erode(mask, se),  # white shrinks: small white specks disappear
    "dilate": stb.dilate(mask, se),  # white grows: small black holes disappear
    "open": stb.morph_open(mask, se),  # erode then dilate: removes specks, keeps the shape
    "close": stb.morph_close(mask, se),  # dilate then erode: fills holes, keeps the shape
    "gradient": stb.morph_gradient(mask, se),  # dilate minus erode: the outline
}
print("mask:", white(mask), "white pixels")
for name, result in results.items():
    result.write(f"out/{name}.png")
    print(f"{name}: {white(result)}")

# On a gray picture the same calls work on the levels: the top hat keeps what is brighter than its surroundings.
stb.top_hat(camera, stb.structuring_element("rect", 15)).write("out/top_hat.png")
