import os

import libstb as stb

os.makedirs("out", exist_ok=True)

# The header alone: the size and the channels, with no pixel decoded.
for name in ("camera.png", "astronaut.png", "badge.png", "rocket.jpg"):
    info = stb.iminfo(name)
    print(f"{name}: {info.width}x{info.height}, {info.channels} channel(s)")

img = stb.Image.open("astronaut.png")
print("red of the pixel (0, 0):", img.tobytes()[0])

# Ask for another channel count while decoding.
gray = stb.Image.open("astronaut.png", format=stb.PixelFormat.GRAY)
rgba = stb.Image.open("astronaut.png", format=stb.PixelFormat.RGBA)
print(f"gray has {gray.channels}, rgba has {rgba.channels}")

# Or turn it over while decoding.
flipped = stb.Image.open("astronaut.png", flip=True)

gray.write("out/gray.png")
flipped.write("out/flipped.png")
