import os

import libstb as stb

os.makedirs("out", exist_ok=True)

badge = stb.Image.open("badge.png")  # RGBA: a disc with a soft, transparent rim
photo = stb.Image.open("chelsea.png")  # RGB
print("badge has", badge.channels, "channels, photo has", photo.channels)

# convert() changes the channel count.
gray = photo.convert(stb.PixelFormat.GRAY)
rgba = photo.convert(stb.PixelFormat.RGBA)
print("alpha that convert adds:", rgba.tobytes()[3])
print("channels after dropping alpha:", badge.convert(stb.PixelFormat.RGB).channels)

# split() gives one single-channel image per channel, merge() puts them back in any order.
r, g, b = photo.split()
swapped = stb.Image.merge([b, g, r])
print("split into", len(photo.split()), "images")

# blend() lays one image over another at (x, y): the usual "over". The overlay may hang over the edge.
placed = photo.blend(badge, 20, 30)
shaded = photo.blend(badge, 200, 30, mode="multiply", opacity=0.8)

# flatten() blends the alpha onto a color and drops it.
on_white = badge.flatten()
on_blue = badge.flatten((20, 40, 160))
print("flatten:", badge.channels, "->", on_white.channels, "channels")

gray.write("out/gray.png")
swapped.write("out/swapped.png")
placed.write("out/placed.png")
shaded.write("out/shaded.png")
on_white.write("out/on_white.png")
on_blue.write("out/on_blue.png")
