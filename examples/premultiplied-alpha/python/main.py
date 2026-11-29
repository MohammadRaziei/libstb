import os

import libstb as stb

os.makedirs("out", exist_ok=True)
badge = stb.Image.open("badge.png")  # straight alpha, as every Image
w = badge.width

# The first pixel of the soft rim: neither opaque nor invisible.
straight = badge.tobytes()
index = next(i for i in range(0, len(straight), 4) if 0 < straight[i + 3] < 255)
r, g, b, a = straight[index : index + 4]
print(f"pixel ({index // 4 % w}, {index // 4 // w}), straight: ({r}, {g}, {b}, {a})")

# Premultiplied: each color is multiplied by alpha / 255 (and truncated), so the pixel is already "what it adds".
premultiplied = badge.premultiplied()
pm = premultiplied.tobytes()[index : index + 4]
print(f"premultiplied: ({pm[0]}, {pm[1]}, {pm[2]}, {pm[3]})")
print("equals color * alpha / 255:", "yes" if tuple(pm[:3]) == (r * a // 255, g * a // 255, b * a // 255) else "no")

# Back again. It is exact where alpha is 255, and not where alpha is small: the colors lost their low bits.
back = premultiplied.unpremultiplied().tobytes()
worst, at = 0, 0
for i in range(0, len(straight), 4):
    error = max(abs(back[i + c] - straight[i + c]) for c in range(3))
    if error > worst:
        worst, at = error, straight[i + 3]
print(f"round trip: the worst color error is {worst}, at alpha {at}")

# Reading premultiplied bytes as if they were straight is a classic mistake: the rim turns dark.
badge.flatten((255, 255, 255)).write("out/correct.png")
premultiplied.flatten((255, 255, 255)).write("out/misread.png")

# PremultipliedImage is a separate type, one 32-bit word per pixel: no blend, no encoder, no resize, so it cannot be misread.
p = stb.PremultipliedImage.from_image(badge)
print(f"premultiplied image: {p.width} x {p.height}, rows {p.stride} bytes apart")
print("to_image() gives the same pixels as unpremultiplied():", "yes" if p.to_image().tobytes() == premultiplied.unpremultiplied().tobytes() else "no")
