import os

import libstb as stb

os.makedirs("out", exist_ok=True)
img = stb.Image.open("chelsea.png")

# to_* returns the bytes of a file; each format has its own setting.
print(f"png, compression 1: {len(img.to_png(compression=1))} bytes")
print(f"png, compression 9: {len(img.to_png(compression=9))} bytes")
for quality in (20, 60, 90):
    print(f"jpg, quality {quality}: {len(img.to_jpg(quality=quality))} bytes")
print(f"bmp: {len(img.to_bmp())} bytes")
print(f"tga, rle: {len(img.to_tga(rle=True))} bytes")

# write_* encodes and writes the file; write() picks the format from the extension.
img.write_png("out/best.png", compression=9)
img.write_jpg("out/q40.jpg", quality=40)
img.write_bmp("out/picture.bmp")
img.write_tga("out/picture.tga", rle=True)
img.write("out/default.jpeg")

# An extension libstb does not write is an error, never a guess.
try:
    img.write("out/picture.webp")
except ValueError:
    print("webp: rejected")

# PNG is lossless: the pixels come back exactly. JPEG is not, and quality decides how far off they are.
back = stb.Image.decode(img.to_png())
print("png round trip exact:", "yes" if back.tobytes() == img.tobytes() else "no")
for quality in (20, 90):
    jpeg = stb.Image.decode(img.to_jpg(quality=quality))
    worst = max(abs(a - b) for a, b in zip(jpeg.tobytes(), img.tobytes()))
    print(f"jpg quality {quality}: the worst channel value is off by {worst}")
