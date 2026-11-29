import os

import libstb as stb

os.makedirs("out", exist_ok=True)
img = stb.Image.open("astronaut.png")

# A Resizer holds the settings of a resize: the filter, the edge, whether to blend in linear light, a size limit.
# resize(w, h) with no Resizer uses stb.Resizer(): the automatic filter, clamp, linear light.
linear = img.resize(64, 64, stb.Resizer("mitchell"))
plain = img.resize(64, 64, stb.Resizer("mitchell", srgb=False))
linear.write("out/linear_light.png")
plain.write("out/plain_srgb.png")
print(f"linear light against plain sRGB: mean absolute difference {stb.mae(linear, plain):.2f}")

# The edge says what lies outside the picture, which only matters near the border.
small = img.thumbnail(32, 32)
clamped = small.resize(256, 256, stb.Resizer("cubic", edge=stb.Resizer.Edge.CLAMP))
for name in ("clamp", "reflect", "wrap", "zero"):
    result = small.resize(256, 256, stb.Resizer("cubic", edge=getattr(stb.Resizer.Edge, name.upper())))
    result.write(f"out/edge_{name}.png")
    print(f"edge {name} against clamp: mean absolute difference {stb.mae(result, clamped):.2f}")

# One Resizer can be used again and again.
resizer = stb.Resizer("bspline")
sizes = [img.resize(w, w, resizer).width for w in (48, 96, 192)]
print("one resizer, three sizes:", sizes)

# A limit on the memory of the result, checked before anything is allocated.
try:
    img.resize(20000, 20000, stb.Resizer(max_bytes=1 << 20))
except stb.LimitError:
    print("20000 x 20000 over a 1 MiB limit: limit error")
