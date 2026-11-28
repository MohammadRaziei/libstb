# subsetting

Reads what a font license says about embedding, then makes a font file that holds only the glyphs of one text.

Page: https://mohammadraziei.github.io/libstb/docs/font/subsetting

Inputs: Vazirmatn-Regular.ttf

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
