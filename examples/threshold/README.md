# threshold

Turns a gray photograph into black and white with a fixed level, with the level Otsu finds and with a local level, and counts the white pixels.

Page: https://mohammadraziei.github.io/libstb/docs/processing/threshold

Inputs: camera.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
