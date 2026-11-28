# render-text

Measures text, draws it on a picture with a left, center and right edge, uses a second face, and renders a coverage bitmap, one glyph and a glyph atlas.

Page: https://mohammadraziei.github.io/libstb/docs/font/render-text

Inputs: Vazirmatn-Regular.ttf, Vazirmatn-Bold.ttf, astronaut.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
