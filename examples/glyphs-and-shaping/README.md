# glyphs-and-shaping

Reads a font at the glyph level (design metrics, glyph indices, outlines, kerning, shaping) and draws text with a renderer of its own, tilted.

Page: https://mohammadraziei.github.io/libstb/docs/font/glyphs-and-shaping

Inputs: Vazirmatn-Regular.ttf, astronaut.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
