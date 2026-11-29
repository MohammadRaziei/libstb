import os

import libstb as stb

os.makedirs("out", exist_ok=True)
font = stb.Font.open("Vazirmatn-Variable.ttf")

# A variable font is one file with design axes. This one has a single axis, the weight.
for axis in font.axes:
    print(f"axis {axis.tag}: {int(axis.min)} to {int(axis.max)}, default {int(axis.default)}")
print("weight now:", font.weight)

# with_weight() is a new Font that shares the file's bytes. The font you called it on does not change.
for weight in (100, 400, 900):
    print(f"width of 'Hello' at weight {weight}: {round(font.with_weight(weight).measure('Hello', 32).width)}")
print("the original is still at weight", font.weight)

# Five weights, and one in between with the axis by its name, on a flat background.
page = stb.Image.open("astronaut.png").crop(0, 0, 512, 330).fill((245, 243, 238))
for i, weight in enumerate((100, 300, 400, 700, 900)):
    page = page.draw_text(f"Hello, libstb {weight}", font.with_weight(weight), 36, 20, 10 + 52 * i, color="#1d3557")
page = page.draw_text("Hello, libstb 550", font.with_variation("wght", 550), 36, 20, 270, color="#e63946")
page.write("out/weights.png")

# A value outside the range is clamped to it; an axis the font does not have is an error.
print("weight 2000 is clamped to", font.with_weight(2000).weight)
try:
    font.with_variation("wdth", 80)
except ValueError:
    print("an axis the font does not have: rejected")

# A font that is not variable comes back unchanged.
regular = stb.Font.open("Vazirmatn-Regular.ttf")
print("a static font with_weight(700) has weight", regular.with_weight(700).weight, "and", len(regular.axes), "axes")
