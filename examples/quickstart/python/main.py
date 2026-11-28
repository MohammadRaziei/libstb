import os

import libstb as stb

os.makedirs("out", exist_ok=True)

img = stb.Image.open("astronaut.png")
print(img.width, img.height, img.channels)

# The thumbnail fits inside the box and keeps the proportions.
thumb = img.thumbnail(128, 128)
print(thumb.width, thumb.height)

thumb.write_jpg("out/thumbnail.jpg", quality=85)
