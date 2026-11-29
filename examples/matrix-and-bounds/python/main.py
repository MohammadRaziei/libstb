import os

import libstb as stb

os.makedirs("out", exist_ok=True)

# A matrix is built by calls that each apply to a point first; read the chain from the bottom up.
m = stb.Matrix().translate(100, 50).rotate(0.5).scale(2, 2)
print("a new matrix is the identity:", "yes" if stb.Matrix().is_identity else "no", "| this one:", "yes" if m.is_identity else "no")

x, y = m.map(10, 0)
print(f"(10, 0) goes to ({round(x)}, {round(y)})")
print("two points at once:", [(round(px), round(py)) for px, py in m.map_points([(0, 0), (40, 0)])])

# A box mapped through a rotation is the box around its four corners: larger than the box.
x0, y0, x1, y1 = m.map_rect(0, 0, 40, 20)
print(f"the box (0, 0, 40, 20) becomes ({round(x0)}, {round(y0)}, {round(x1)}, {round(y1)})")

# Matrices combine: then() applies this one first and the next second. inverse() undoes one, or is None.
grow_then_move = stb.Matrix.scaling(2).then(stb.Matrix.translation(5, 0))
print("scale 2 then move 5: (1, 0) goes to", tuple(round(v) for v in grow_then_move.map(1, 0)))
back = m.inverse().map(*m.map(10, 0))
print("inverse undoes it: (10, 0) comes back as", tuple(round(v) for v in back))
print("a matrix that flattens has no inverse:", "yes" if stb.Matrix.scaling(0, 1).inverse() is None else "no")

# An outline has two boxes: the one around all its points, control points included, and the exact one of what it draws.
heart = stb.Outline().move_to(60, 190).cubic_to(-20, 120, 30, 40, 60, 90).cubic_to(90, 40, 140, 120, 60, 190).close()
control = heart.bounds
exact = heart.tight_bounds
print("control box:", tuple(round(v) for v in control))
print("exact box:", tuple(round(v) for v in exact))
print("the pen is at:", tuple(round(v) for v in heart.current_point))
moved = heart.transformed(stb.Matrix().translate(60, 0))
print("moved copy, exact box:", tuple(round(v) for v in moved.tight_bounds))

# Both boxes on the heart. A canvas rectangle takes whole pixels.
img = stb.Image(memoryview(bytearray([250, 248, 240, 255] * (260 * 220))).cast("B", (220, 260, 4)))
canvas = stb.Canvas(img)
canvas.add_outline(heart).fill("#f4a9a8")
for box, color in ((control, "#e63946"), (exact, "#1d3557")):
    x0, y0, x1, y1 = (round(v) for v in box)
    canvas.add_rect(x0, y0, x1 - x0, y1 - y0).no_fill().stroke(1.5, color)
canvas.finish().write("out/bounds.png")
