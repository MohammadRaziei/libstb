import os

import libstb as stb

os.makedirs("out", exist_ok=True)
font = stb.Font.open("Vazirmatn-Regular.ttf")

# The font's own grid, and what it holds.
d = font.design_metrics
print("units per em:", d.units_per_em)
print("glyphs:", font.glyph_count, "faces:", stb.Font.face_count("Vazirmatn-Regular.ttf"))

# A character is a glyph index (0 is "no glyph"). Metrics and outlines are in font units, with y pointing up.
a, v = font.glyph_index("A"), font.glyph_index("V")
print("A is glyph", a, "with advance", round(font.glyph_info(a).advance))
print("outline of A:", len(font.outline(a)), "commands")
for mode in ("none", "kern_table", "automatic"):
    print(f"kerning of A and V ({mode}):", round(font.glyph_kerning(a, v, mode)))

# Shaping decides which glyphs a text becomes, in visual order, left to right on the page.
print("shape AV:", len(font.shape("AV")), "glyphs")
persian = "سلام دنیا"
shaped = font.shape(persian)
print("shape Persian:", len(shaped), "glyphs, the first from byte", shaped[0].cluster)


def draw_text(img, text, size, x, baseline, color, angle=0.0):
    """Draws `text` as vector outlines; the first pen position is (x, baseline). `angle` is in radians, clockwise."""
    d = font.design_metrics
    scale = size / (d.ascent - d.descent)  # font units to pixels
    pitch = (d.ascent - d.descent + d.line_gap) * scale  # from one baseline to the next
    pen, line = 0.0, 0
    for g in font.shape(text):
        if g.glyph == 0:  # a line break
            line, pen = line + 1, 0.0
            continue
        # Each call applies to a point first: scale and flip y, place the glyph on the line, turn the line, put it on the image.
        m = (
            stb.Matrix()
            .translate(x, baseline)
            .rotate(angle)
            .translate((pen + g.x_offset) * scale, line * pitch - g.y_offset * scale)
            .scale(scale, -scale)
        )
        img = img.fill_outline(stb.Outline(font.outline(g.glyph)), color, matrix=m)
        pen += g.x_advance
    return img


img = stb.Image.open("astronaut.png").crop(0, 0, 512, 300).fill((245, 243, 238))
img = draw_text(img, "Hello, AV kerning", 44, 20, 60, "#1e1e1e")
img = draw_text(img, persian, 44, 20, 120, "#1d3557")
img = draw_text(img, "one\ntwo lines", 30, 20, 175, "#e63946")
img = draw_text(img, "tilted text", 40, 230, 270, "#2a9d8f", angle=-0.35)
img.write("out/vector_text.png")
