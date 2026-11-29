# look-up-tables

Changes the tones of a picture with tables of 256 entries made by hand (invert, posterize, solarize, a smooth S curve), and shows that gamma is a table.

Page: https://mohammadraziei.github.io/libstb/docs/processing/look-up-tables

Inputs: camera.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
