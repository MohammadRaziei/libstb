import os

import numpy as np

import libstb as stb

os.makedirs("out", exist_ok=True)
img = stb.Image.open("chelsea.png").thumbnail(96, 64)

# Image -> framework. The layout is fixed: uint8, (height, width, channels), on the CPU.
view = np.from_dlpack(img)
print("numpy view:", view.shape, view.dtype)
print("shares memory:", "yes" if np.shares_memory(view, img.numpy()) else "no")

# A model usually wants (channels, height, width) floats between 0 and 1: do that on the framework side.
chw = view.transpose(2, 0, 1).astype(np.float32) / 255
print("chw float32:", chw.shape, chw.dtype, float(chw.max()))

# torch.from_dlpack(img) and jax.numpy.from_dlpack(img) take the same call.

# Framework -> Image: any DLPack object holding uint8 (H, W) or (H, W, 1 to 4) pixels on the CPU.
restored = np.ascontiguousarray((chw * 255).round().astype(np.uint8).transpose(1, 2, 0))
back = stb.Image.from_dlpack(restored)
print("round trip exact:", "yes" if back.tobytes() == img.tobytes() else "no")
back.write("out/roundtrip.png")

# Something that is not a DLPack object is a clear error.
try:
    stb.Image.from_dlpack(b"not a tensor")
except TypeError:
    print("not a DLPack object: TypeError")
