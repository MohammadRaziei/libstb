import os

import numpy as np

import libstb as stb

os.makedirs("out", exist_ok=True)

# A writable, C-contiguous uint8 array is used in place by Image(array): no copy.
arr = np.zeros((4, 4, 3), dtype=np.uint8)
img = stb.Image(arr)
arr[0, 0] = (255, 0, 0)
print("a write to the array shows in the image:", img.numpy()[0, 0].tolist())
img.numpy()[1, 1] = (0, 255, 0)
print("a write to the image shows in the array:", arr[1, 1].tolist())

# An array that cannot be shared, read-only or strided, is copied instead.
flipped = stb.Image(arr[::-1])
arr[3, 3] = (9, 9, 9)
print("a strided array is a copy:", "yes" if tuple(flipped.numpy()[0, 0]) != (9, 9, 9) else "no")

# When you want an image of its own, say so.
clone = img.copy()
arr[2, 2] = (7, 7, 7)
print("copy() is independent:", "yes" if tuple(clone.numpy()[2, 2]) == (0, 0, 0) else "no")

# imread, imwrite and imresize are the same operations with arrays in and arrays out.
pixels = stb.imread("chelsea.png")
print("imread:", pixels.shape, pixels.dtype)
stb.imwrite("out/q30.jpg", pixels, quality=30)  # the format comes from the extension
small = stb.imresize(pixels, 160, 120)
print("imresize:", small.shape)
stb.imwrite("out/small.png", small)

# An option the format does not have is an error, never ignored.
try:
    stb.imwrite("out/bad.png", pixels, quality=30)
except ValueError:
    print("quality for a png: ValueError")
