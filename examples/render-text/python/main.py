import os

import libstb as stb

os.makedirs("out", exist_ok=True)

font = stb.Font.open("Vazirmatn-Regular.ttf")
size = 32  # the pixel height of the text

# Numbers in pixels for that height.
metrics = font.metrics(size)
print("ascent", round(metrics.ascent), "descent", round(metrics.descent))
print("advance of A:", round(font.advance("A", size)))
print("kerning of A and V:", round(font.kerning("A", "V", size)))
box = font.measure("Hello\nworld", size)  # '\n' starts a new line
print("two lines:", round(box.width), "x", round(box.height), "px,", box.lines, "lines")

# draw_text puts a text on a copy of the image; (x, y) is the top-left of the text.
photo = stb.Image.open("astronaut.png")
labeled = photo.draw_text("Hello\nworld", font, size, 20, 16, color="white")

# With another alignment, x is the middle or the right edge of every line.
labeled = labeled.draw_text("centered", font, 24, 256, 110, color="#ffcc00", align="center")
labeled = labeled.draw_text("right", font, 24, 492, 150, color="#ffcc00", align="right")

# Another face is just another Font.
bold = stb.Font.open("Vazirmatn-Bold.ttf")
labeled = labeled.draw_text("Bold", bold, 44, 20, 400, color="white")
labeled.write("out/labeled.png")

# render() gives a whole text as a 1-channel coverage bitmap, for your own colors or masks.
text = font.render("Hello", size)
print("coverage bitmap:", text.bitmap.width, "x", text.bitmap.height)
text.bitmap.write("out/coverage.png")

# One glyph, and a packed sheet of glyphs with the table a renderer needs.
glyph = font.render_glyph("A", size)
print("glyph A:", glyph.bitmap.width, "x", glyph.bitmap.height)
atlas = font.make_atlas("ABCabc123", size, 256, 256)
atlas.image.write("out/atlas.png")
a = atlas["A"]
print("A in the atlas:", a.x0, a.y0, a.x1, a.y1)
