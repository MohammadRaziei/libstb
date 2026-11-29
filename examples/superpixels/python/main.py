import os

import libstb as stb

os.makedirs("out", exist_ok=True)
img = stb.Image.open("astronaut.png").thumbnail(256, 256)

# About 150 compact regions of similar color. The default method is SLICO.
regions = stb.superpixels(img, count=150)
print("regions:", regions.count)
print("the region of the top-left pixel:", regions.label(0, 0))

# The borders drawn on the picture, and every region painted with its mean color.
regions.overlay(img).write("out/borders.png")
regions.mean_color(img).write("out/mean_color.png")

# A different method and a squarer shape: SLIC with a higher compactness.
squarer = stb.superpixels(img, count=150, compactness=30.0, method="slic")
squarer.overlay(img, color=(255, 255, 0)).write("out/squarer.png")
print("regions with SLIC:", squarer.count)
