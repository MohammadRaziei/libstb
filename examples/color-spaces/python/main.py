import os

import libstb as stb

os.makedirs("out", exist_ok=True)
img = stb.Image.open("astronaut.png").thumbnail(256, 256)

# The channels of the result are (H, S, V), each from 0 to 255 in 8 bits.
hsv = stb.convert_color(img, "rgb", "hsv")
hue, saturation, value = hsv.split()
hue.write("out/hue.png")
saturation.write("out/saturation.png")
value.write("out/value.png")

# Change one plane, put the planes back together and convert to RGB again.
boosted = stb.convert_color(stb.Image.merge([hue, stb.gamma(saturation, 0.6), value]), "hsv", "rgb")
boosted.write("out/boosted.png")

# YCbCr is the color space of JPEG: Y is the brightness.
y, cb, cr = stb.convert_color(img, "rgb", "ycbcr").split()
y.write("out/luma.png")

# A round trip through a space gives back almost the same picture.
back = stb.convert_color(hsv, "hsv", "rgb")
print(f"round trip through hsv: mean absolute error {stb.mae(img, back):.2f}")
print(f"saturation boosted: mean absolute change {stb.mae(img, boosted):.2f}")
