import os

import libstb as stb

os.makedirs("out", exist_ok=True)
camera = stb.Image.open("camera.png")


def mean(img):
    """The mean value of all the channels, as a whole number."""
    data = img.tobytes()
    return sum(data) // len(data)


print("original:", mean(camera))

# Each call returns a new image. Brightness only changes in the default "luma" mode, so the colors of a photo do not shift.
results = {
    "equalize": stb.equalize(camera),  # every level used about as often
    "auto_contrast": stb.auto_contrast(camera, 2.0),  # drop the darkest and brightest 2 percent, stretch the rest
    "clahe": stb.clahe(camera, 3.0, 8),  # equalize each of 8 x 8 tiles, with the histogram cut at 3 times the mean
    "gamma": stb.gamma(camera, 1.8),  # above 1 brightens the middle
    "levels": stb.levels(camera, 0.15, 0.85),  # 0.15 becomes black and 0.85 becomes white
}
for name, result in results.items():
    result.write(f"out/{name}.png")
    print(f"{name}: {mean(result)}")

# Give one picture the tones of another: the histogram of the astronaut follows the one of the cat.
astronaut = stb.Image.open("astronaut.png")
chelsea = stb.Image.open("chelsea.png")
matched = stb.match_histogram(astronaut, chelsea)
matched.write("out/matched.png")
print(f"match_histogram: {mean(astronaut)} -> {mean(matched)}, the cat has {mean(chelsea)}")
