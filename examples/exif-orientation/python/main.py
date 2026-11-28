import os

import libstb as stb

os.makedirs("out", exist_ok=True)

# A phone held sideways stores the picture turned and writes a tag that says how to turn it back.
info = stb.iminfo("sideways.jpg")
print("orientation tag:", info.orientation)
print("stored size:", info.width, "x", info.height)

stored = stb.Image.open("sideways.jpg")  # the pixels as they are stored
upright = stb.Image.open("sideways.jpg", exif_orient=True)  # turned by the tag while decoding
print("with exif_orient:", upright.width, "x", upright.height)

# Or in two steps, when you want to look at the tag first.
manual = stored.orient(info.orientation)
print("orient():", manual.width, "x", manual.height)

# All eight values of the tag, applied to the upright picture.
tiles = [upright.orient(tag) for tag in range(1, 9)]
sheet = stb.Image.hstack(tiles, gap=6, background="white", align="center")

stored.write("out/stored.png")
upright.write("out/upright.png")
sheet.write("out/orientations.png")
