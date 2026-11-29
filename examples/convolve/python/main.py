import os

import libstb as stb

os.makedirs("out", exist_ok=True)
img = stb.Image.open("astronaut.png").thumbnail(256, 256)

# A kernel is a list of rows with an odd number of values each, laid over every pixel as it is.
sharpen = stb.convolve(img, [[0, -1, 0], [-1, 5, -1], [0, -1, 0]])
edges = stb.convolve(img.convert(stb.PixelFormat.GRAY), [[-1, -1, -1], [-1, 8, -1], [-1, -1, -1]])
box = stb.convolve(img, [[1 / 25] * 5] * 5)
sharpen.write("out/sharpen.png")
edges.write("out/edges.png")
box.write("out/box.png")
print(f"sharpen: mean absolute change {stb.mae(img, sharpen):.2f}")
print(f"box 5 x 5: mean absolute change {stb.mae(img, box):.2f}")

# A kernel that is a product of a row and a column can be given as the two, which costs 5 + 5 multiplications per value, not 25.
taps = [[1 / 16, 4 / 16, 6 / 16, 4 / 16, 1 / 16]]  # the binomial row, close to a Gaussian with sigma 1
separable = stb.convolve(img, taps, taps)
separable.write("out/binomial.png")
print(f"binomial against gaussian_blur(sigma 1): mean absolute difference {stb.mae(separable, stb.gaussian_blur(img, 1.0)):.2f}")

# An even-sized kernel has no center: an error, not a guess.
try:
    stb.convolve(img, [[1, 1], [1, 1]])
except ValueError:
    print("a 2 x 2 kernel: rejected")
