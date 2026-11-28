import os

import libstb as stb

os.makedirs("out", exist_ok=True)
photo = stb.Image.open("chelsea.png")
badge = stb.Image.open("badge.png")

# A blend mode says how the colors of the overlay mix with the colors below it.
modes = ["normal", "multiply", "screen", "overlay", "difference", "luminosity"]
tiles = [photo.blend(badge, 140, 70, mode=mode).thumbnail(225, 150) for mode in modes]
top = stb.Image.hstack(tiles[:3], gap=6, background="white")
bottom = stb.Image.hstack(tiles[3:], gap=6, background="white")
stb.Image.vstack([top, bottom], gap=6, background="white").write("out/modes.png")

# Opacity weakens the whole overlay.
photo.blend(badge, 140, 70, opacity=0.5).write("out/half.png")

# A mask is a gray image: 255 shows the overlay, 0 hides it. This one fades from left to right.
w, h = badge.width, badge.height
mask = stb.Image(memoryview(bytearray((x * 255) // (w - 1) for y in range(h) for x in range(w))).cast("B", (h, w)))
print("mask:", mask.width, "x", mask.height, ",", mask.channels, "channel")
faded = badge.convert(stb.PixelFormat.RGB).with_alpha(mask)
photo.blend(faded, 140, 70).write("out/faded.png")
print("alpha() gives the mask back:", "yes" if faded.alpha().tobytes() == mask.tobytes() else "no")

# A Porter-Duff operator says how the alpha is shared. destination_out cuts the overlay's shape out of the picture.
photo.convert(stb.PixelFormat.RGBA).blend(badge, 140, 70, op="destination_out").write("out/cutout.png")

# A canvas takes images too, with their own mode and opacity.
canvas = stb.Canvas(photo)
canvas.add_image(badge, 20, 20).blend("multiply").opacity(0.8)
canvas.add_image(badge, 260, 110).blend("screen").opacity(0.8)
canvas.finish().write("out/canvas_images.png")
