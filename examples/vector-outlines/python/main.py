import math
import os

import libstb as stb

os.makedirs("out", exist_ok=True)

# A cream background of 360 x 240 pixels with an alpha channel.
img = stb.Image(memoryview(bytearray([250, 248, 240, 255] * (360 * 240))).cast("B", (240, 360, 4)))

# A heart from two cubic curves, filled, then outlined with a dashed line.
heart = stb.Outline().move_to(60, 190).cubic_to(-20, 120, 30, 40, 60, 90).cubic_to(90, 40, 140, 120, 60, 190).close()
img = img.fill_outline(heart, "#e63946")
img = img.stroke_outline(heart, "#1d3557", 3, cap="round", join="round", dashes=[8, 6])

# A star filled with the even-odd rule (a hole in the middle) and moved by a matrix.
star = stb.Outline()
for i in range(5):
    a = 2 * math.pi * (i * 2) / 5
    x, y = 50 * math.sin(a), -50 * math.cos(a)
    if i == 0:
        star.move_to(x, y)
    else:
        star.line_to(x, y)
star.close()
placed = stb.Matrix().translate(200, 90).rotate(0.2)
img = img.fill_outline(star, "#f4a261", rule="even_odd", matrix=placed)
img = img.stroke_outline(star, "#264653", 2, matrix=placed)

# Caps and joins side by side, and a rounded rectangle, through a canvas.
zigzag = stb.Outline().move_to(0, 40).line_to(25, 0).line_to(50, 40).line_to(75, 0)
canvas = stb.Canvas(img)
for i, (cap, join) in enumerate([("butt", "miter"), ("round", "round"), ("square", "bevel")]):
    canvas.add_outline(zigzag).no_fill().stroke(10, "#2a9d8f").cap(cap).join(join).transform(stb.Matrix.translation(255, 20 + 62 * i)).opacity(0.9)
canvas.add_outline(stb.Outline().add_rounded_rect(15, 15, 120, 40, 12)).fill((0, 0, 0, 40)).stroke(1.5, "#555555")
canvas.finish().write("out/outlines.png")
print("bounds of the heart:", [round(v) for v in heart.bounds])
