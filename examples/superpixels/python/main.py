import os

import libstb as stb

os.makedirs("out", exist_ok=True)

# Step 1. The picture. A thumbnail keeps the example quick: the regions are found on any size.
img = stb.Image.open("sharif.jpg").thumbnail(256, 256)
print(f"picture: {img.width} x {img.height}")
img.write("out/input.png")

# Step 2. Cut it into about 150 compact regions of similar color. The default method is SLICO.
regions = stb.superpixels(img, count=150)
print(f"regions: {regions.count}")
print(f"the region of the top-left pixel: {regions.region_of(0, 0)}")
print(f"the labels: {regions.labels.shape}")  # one region number for every pixel, (height, width)

# Step 3. The borders between the regions, drawn on a Canvas. With no argument: one pixel wide, in the canvas color (black).
canvas = stb.Canvas(img)
canvas.add_regions(regions).borders()
canvas.finish().write("out/borders_default.png")

# The color is a name...
canvas = stb.Canvas(img)
canvas.add_regions(regions).borders("red")
canvas.finish().write("out/borders.png")

# ...or "#rrggbb" (a tuple (0, 255, 160) is the same color)...
canvas = stb.Canvas(img)
canvas.add_regions(regions).borders("#00ffa0")
canvas.finish().write("out/borders_hex.png")

# ...and a fourth number is its alpha: 128 lets half of the picture through.
canvas = stb.Canvas(img)
canvas.add_regions(regions).borders((255, 255, 0, 128))
canvas.finish().write("out/borders_translucent.png")

# The width comes first, in pixels, centred on the edge between two regions.
canvas = stb.Canvas(img)
canvas.add_regions(regions).borders(3, "#00ffa0")
canvas.finish().write("out/thick_borders.png")

canvas = stb.Canvas(img)
canvas.add_regions(regions).borders(6, "white")
canvas.finish().write("out/borders_width_6.png")

# Step 4. Fill the regions: every region in the mean color of the picture below it...
canvas = stb.Canvas(img)
canvas.add_regions(regions).fill_mean()
canvas.finish().write("out/mean_color.png")

# ...with the borders on top of it...
canvas = stb.Canvas(img)
canvas.add_regions(regions).fill_mean().borders(1, "white")
canvas.finish().write("out/mean_color_borders.png")

# ...or every region in a color of its own, to see the map itself...
canvas = stb.Canvas(img)
canvas.add_regions(regions).fill_colorize()
canvas.finish().write("out/colorized.png")

# ...or in the colors of your own palette (region r gets palette[r % 5]).
canvas = stb.Canvas(img)
canvas.add_regions(regions).fill_colorize(["#264653", "#2a9d8f", "#e9c46a", "#f4a261", "#e76f51"])
canvas.finish().write("out/palette.png")

# opacity() makes the item see-through, so the picture shows below the colors.
canvas = stb.Canvas(img)
canvas.add_regions(regions).fill_colorize().opacity(0.45)
canvas.finish().write("out/colorized_overlay.png")

# Step 5. One region. What each region is made of: its size, its bounding box and its centroid. Here the largest one.
stats = regions.stats  # one ComponentStat per region: area, x, y, width, height, cx, cy
largest = max(range(len(stats)), key=lambda r: stats[r].area)
big = stats[largest]
print(f"the largest region is {largest}: {big.area} pixels, box {big.x},{big.y} {big.width}x{big.height}")
regions.mask(largest).write("out/largest.png")  # a gray picture, 255 inside the region

# One region on its own on the canvas: translucent red with a border of its own, over the mean colors of all.
canvas = stb.Canvas(img)
canvas.add_regions(regions).fill_mean().region(largest).fill((255, 0, 0, 160)).borders(2, "white")
canvas.finish().write("out/largest_highlight.png")

# The region under a pixel: its number, and fill_region() paints it and goes on with the item.
window = regions.region_of(180, 110)
print(f"the region of pixel (180, 110): {window}, {stats[window].area} pixels")
canvas = stb.Canvas(img)
canvas.add_regions(regions).borders(1, "white").fill_region(window, (255, 0, 0, 160))
canvas.finish().write("out/pixel_region.png")

# Which regions touch it: neighbors() lists them, and regions() styles all of them at once.
touching = regions.neighbors(window)
print(f"the region {window} touches {len(touching)} regions: [{', '.join(map(str, touching))}]")
canvas = stb.Canvas(img)
canvas.add_regions(regions).borders(1, "white").regions(touching).fill((0, 120, 255, 140)).region(window).fill((255, 0, 0, 160))
canvas.finish().write("out/pixel_neighbors.png")

# All the pairs that touch, with the length of their common border: the graph of the regions.
edges = regions.adjacency
longest = max(edges, key=lambda e: e.length)
print(f"{len(edges)} pairs of regions touch, the longest border is between {longest.a} and {longest.b}: {longest.length} pixels")

# Step 6. Another method: the same call with method=, and the same drawing for each.
for method in ("slico", "slic", "snic", "sicle"):
    other = stb.superpixels(img, count=150, method=method)
    print(f"{method}: {other.count} regions")
    canvas = stb.Canvas(img)
    canvas.add_regions(other).borders("red")
    canvas.finish().write(f"out/{method}.png")
    canvas = stb.Canvas(img)
    canvas.add_regions(other).fill_mean()
    canvas.finish().write(f"out/{method}_mean.png")

# compactness: how much position counts against color. Higher gives squarer regions.
for compactness in (1, 10, 30):
    squarer = stb.superpixels(img, count=150, method="slic", compactness=compactness)
    print(f"slic with compactness {compactness}: {squarer.count} regions")
    canvas = stb.Canvas(img)
    canvas.add_regions(squarer).borders("red")
    canvas.finish().write(f"out/slic_compactness_{compactness}.png")

# count: about how many regions you ask for.
for count in (50, 150, 400):
    fewer = stb.superpixels(img, count=count)
    print(f"count {count}: {fewer.count} regions")
    canvas = stb.Canvas(img)
    canvas.add_regions(fewer).borders("red")
    canvas.finish().write(f"out/count_{count}.png")
