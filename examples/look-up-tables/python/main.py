import os

import libstb as stb

os.makedirs("out", exist_ok=True)
camera = stb.Image.open("camera.png")

# A look-up table has one entry for every level, 0 to 255: the new value of each pixel that has that level.
tables = {
    "invert": bytes(255 - v for v in range(256)),
    "posterize": bytes(v // 64 * 85 for v in range(256)),  # four levels: 0, 85, 170, 255
    "solarize": bytes(v if v < 128 else 255 - v for v in range(256)),  # bright values are folded back
    "smooth": bytes(v * v * (3 * 255 - 2 * v) // (255 * 255) for v in range(256)),  # an S curve: more contrast in the middle
}
for name, table in tables.items():
    stb.apply_lut(camera, table).write(f"out/{name}.png")

# The same picture through the table of a built-in tone function: gamma() is a table.
by_function = stb.gamma(camera, 1.8)
by_table = stb.apply_lut(camera, stb.gamma_lut(1.8))
print("gamma(1.8) is apply_lut of gamma_lut(1.8):", "yes" if by_function.tobytes() == by_table.tobytes() else "no")

# Applying a table is the same work for any picture of the same depth, however slow the table was to make.
print("invert twice gives the picture back:", "yes" if stb.apply_lut(stb.apply_lut(camera, tables["invert"]), tables["invert"]).tobytes() == camera.tobytes() else "no")
