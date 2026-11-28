import os

import libstb as stb

os.makedirs("out", exist_ok=True)

font = stb.Font.open("Vazirmatn-Regular.ttf")

# A flat background (the picture is painted over with one color).
page = stb.Image.open("astronaut.png").crop(0, 0, 512, 260).fill((245, 243, 238))

# Write the text as you would type it. The letters join, the ligatures form and the line runs right to left.
page = page.draw_text("سلام دنیا", font, 56, 492, 20, color="#1d3557", align="right")
page = page.draw_text("مرحبا بالعالم", font, 40, 492, 100, color="#e63946", align="right")

# Mixed text keeps each script in its own order.
page = page.draw_text("libstb یعنی کتابخانه 2026", font, 32, 492, 170, color="#2a9d8f", align="right")
page.write("out/persian.png")

print("the font has the letter seen:", "yes" if font.has_glyph("س") else "no")
print("width of the first line:", round(font.measure("سلام دنیا", 56).width))
