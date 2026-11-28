import os

import libstb as stb

os.makedirs("out", exist_ok=True)
font = stb.Font.open("Vazirmatn-Regular.ttf")

# A flat background of 512 x 300 pixels.
background = stb.Image(memoryview(bytearray([245, 243, 238] * (512 * 300))).cast("B", (300, 512, 3)))

canvas = stb.Canvas(background)
canvas.set_font(font, 14).set_color("#333333")

# One rounded square for each way of writing a color.
swatches = [
    ("name", "tomato"),
    ("#rrggbb", "#2a9d8f"),
    ("#rgb", "#f90"),
    ("(r, g, b)", (29, 53, 87)),
    ("(r, g, b, a)", (230, 57, 70, 128)),
]
for i, (label, color) in enumerate(swatches):
    x = 16 + i * 98
    canvas.add_rect(x, 16, 88, 88).fill(color).radius(14)
    canvas.add_text(label, x, 112)

# Fill and stroke, stroke only, and a line.
canvas.add_ellipse(16, 160, 130, 80).fill("#a8dadc").stroke(4, "#1d3557")
canvas.add_rect(170, 160, 130, 80).no_fill().stroke(4, "#e63946").radius(20)
canvas.add_line(330, 170, 490, 240).stroke(6, "#2a9d8f")
canvas.add_text("fill and stroke", 16, 250)
canvas.add_text("stroke only", 170, 250)
canvas.add_text("a line", 330, 250)

canvas.finish().write("out/shapes.png")
print("drawn:", len(swatches), "swatches and 3 shapes")
