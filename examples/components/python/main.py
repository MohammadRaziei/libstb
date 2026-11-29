import os

import libstb as stb

os.makedirs("out", exist_ok=True)
camera = stb.Image.open("camera.png")

# A mask, with the specks removed.
mask = stb.threshold(camera, stb.otsu_threshold(camera))
mask = stb.morph_open(mask, stb.structuring_element("ellipse", 5))

# Pieces of white that touch (four neighbours: up, down, left, right) are one piece.
pieces = stb.connected_components(mask)
print("pieces:", pieces.count)

# stats has one row per piece: area, x, y, width, height, and the center of mass. Row i is the piece labelled i + 1.
rows = pieces.stats
areas = [int(row[0]) for row in rows]
print("largest piece:", max(areas), "pixels")

# A box around every piece of at least 2000 pixels, on the photograph.
canvas = stb.Canvas(camera.convert(stb.PixelFormat.RGB))
boxes = 0
for area, x, y, width, height, cx, cy in rows:
    if area >= 2000:
        canvas.add_rect(int(x), int(y), int(width), int(height)).no_fill().stroke(3, "#e63946")
        boxes += 1
canvas.finish().write("out/boxes.png")
print("boxes drawn:", boxes)
mask.write("out/mask.png")
