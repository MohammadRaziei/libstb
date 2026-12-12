import os

import libstb as stb

os.makedirs("out", exist_ok=True)
img = stb.Image.open("sharif.jpg").thumbnail(256, 256)

# About 150 compact regions of similar color. The default method is SLICO.
regions = stb.superpixels(img, count=150)
print("regions:", regions.count)
print("the region of the top-left pixel:", regions.region_of(0, 0))

# The regions are drawn on a Canvas, as an item like the texts and the shapes: the borders on the picture first...
canvas = stb.Canvas(img)
canvas.add_regions(regions).borders("red")
canvas.finish().write("out/borders.png")

# ...and every region painted with its mean color.
canvas = stb.Canvas(img)
canvas.add_regions(regions).fill_mean()
canvas.finish().write("out/mean_color.png")

# A border of any color and any width in pixels, centred on the edge between two regions.
canvas = stb.Canvas(img)
canvas.add_regions(regions).borders(3, (0, 255, 160))
canvas.finish().write("out/thick_borders.png")

# Every region in a color of its own, to see the map itself.
canvas = stb.Canvas(img)
canvas.add_regions(regions).fill_colorize()
canvas.finish().write("out/colorized.png")

# What each region is made of: its size, its bounding box and its centroid. Here the largest one, and its mask.
stats = regions.stats  # one ComponentStat per region: area, x, y, width, height, cx, cy
largest = max(range(len(stats)), key=lambda r: stats[r].area)
big = stats[largest]
print(f"the largest region is {largest}: {big.area} pixels, box {big.x},{big.y} {big.width}x{big.height}")
regions.mask(largest).write("out/largest.png")

# One region on its own, on the canvas: the largest one in a translucent red, with a border of its own, over the mean colors of all.
canvas = stb.Canvas(img)
canvas.add_regions(regions).fill_mean().region(largest).fill((255, 0, 0, 160)).borders(2, "white")
canvas.finish().write("out/largest_highlight.png")

# A different method and a squarer shape: SLIC with a higher compactness.
squarer = stb.superpixels(img, count=150, compactness=30.0, method="slic")
canvas = stb.Canvas(img)
canvas.add_regions(squarer).borders((255, 255, 0))
canvas.finish().write("out/squarer.png")
print("regions with SLIC:", squarer.count)
