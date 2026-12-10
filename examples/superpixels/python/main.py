import os

import libstb as stb

os.makedirs("out", exist_ok=True)
img = stb.Image.open("sharif.jpg").thumbnail(256, 256)

# About 150 compact regions of similar color. The default method is SLICO.
regions = stb.superpixels(img, count=150)
print("regions:", regions.count)
print("the region of the top-left pixel:", regions.label(0, 0))

# The borders drawn on the picture, and every region painted with its mean color.
regions.borders().draw(img).write("out/borders.png")
regions.mean_color(img).write("out/mean_color.png")

# A border of any color and any width in pixels, centred on the edge between two regions.
regions.borders(color=(0, 255, 160), width=3).draw(img).write("out/thick_borders.png")

# Every region in a color of its own, to see the map itself.
regions.colorize().write("out/colorized.png")

# What each region is made of: its size, its bounding box and its centroid. Here the largest one, and its mask.
stats = regions.stats()  # one ComponentStat per region: area, x, y, width, height, cx, cy
largest = max(range(len(stats)), key=lambda r: stats[r].area)
big = stats[largest]
print(f"the largest region is {largest}: {big.area} pixels, box {big.x},{big.y} {big.width}x{big.height}")
regions.mask(largest).write("out/largest.png")

# A different method and a squarer shape: SLIC with a higher compactness.
squarer = stb.superpixels(img, count=150, compactness=30.0, method="slic")
squarer.borders(color=(255, 255, 0)).draw(img).write("out/squarer.png")
print("regions with SLIC:", squarer.count)
