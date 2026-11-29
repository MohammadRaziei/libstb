import os

from PIL import Image as PILImage
from PIL import ImageDraw, ImageFilter

import libstb as stb

os.makedirs("out", exist_ok=True)
img = stb.Image.open("chelsea.png")

# libstb -> Pillow: the mode follows the channel count (L, LA, RGB, RGBA).
pil = img.to_pil()
print("to_pil:", pil.mode, pil.size)
print("gray and alpha:", img.convert(stb.PixelFormat.GRAY).to_pil().mode, img.convert(stb.PixelFormat.RGBA).to_pil().mode)

# L and RGBA are not copied: the Pillow image looks at the pixels of the Image. LA and RGB are copied.
rgba = stb.Image.open("badge.png")
shared = rgba.to_pil()
snapshot = shared.copy()  # a copy of the Pillow image is independent
rgba.numpy()[0, 0] = (255, 0, 0, 255)
print("RGBA is shared:", "yes" if shared.getpixel((0, 0)) == (255, 0, 0, 255) else "no")
print("its .copy() is not:", "yes" if snapshot.getpixel((0, 0)) != (255, 0, 0, 255) else "no")

# Pillow -> libstb, with the same pixels.
back = stb.Image.from_pil(pil)
print("from_pil, same pixels:", "yes" if back.tobytes() == img.tobytes() else "no")

# Use each library for what it is good at: libstb for the fast decode, resize and encode, Pillow for the rest of its toolbox.
canvas = img.thumbnail(160, 120).to_pil().filter(ImageFilter.GaussianBlur(1.2))
ImageDraw.Draw(canvas).rectangle((8, 8, 60, 34), outline=(255, 255, 255))
stb.Image.from_pil(canvas).write("out/pillow_round_trip.png")

# from_pil converts the modes that hold 8-bit colors another way, and refuses the rest rather than guess a scale.
for mode in ("P", "1", "CMYK"):
    print(f"from_pil {mode}:", stb.Image.from_pil(PILImage.new(mode, (4, 3))).channels, "channels")
try:
    stb.Image.from_pil(PILImage.new("F", (4, 3)))
except TypeError:
    print("from_pil F: TypeError")
