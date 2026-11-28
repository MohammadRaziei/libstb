import os

import libstb as stb

os.makedirs("out", exist_ok=True)
font = stb.Font.open("Vazirmatn-Regular.ttf")

# What the license says about putting the font inside a document, such as a PDF.
print("may be embedded without limits:", "yes" if font.embedding.permission == "installable" else "no")
print("may be subset:", "yes" if font.embedding.subsetting_allowed else "no")
print("libstb can subset it:", "yes" if font.can_subset else "no")

# Shape the text first: the glyphs it needs are the ones the shaper chose.
glyphs = sorted({g.glyph for g in font.shape("Hello")})
sub = font.subset(glyphs)
print("glyphs kept:", len(sub.glyphs), "of", font.glyph_count)
print("bytes:", len(sub.data))

# The glyphs are numbered again: new_index() says where a glyph of the original went.
h = font.glyph_index("H")
print("H was glyph", h, "and is now glyph", sub.new_index(h))

# The subset is a font file of its own, with the same outlines.
small = stb.Font.open(sub.data)
print("outline of H has the same commands:", "yes" if font.outline(h) == small.outline(sub.new_index(h)) else "no")

with open("out/subset.ttf", "wb") as f:
    f.write(sub.data)
