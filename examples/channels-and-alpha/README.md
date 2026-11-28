# channels-and-alpha

Converts between gray, RGB and RGBA, splits and merges channels, blends one picture over another and flattens alpha onto a color.

Page: https://mohammadraziei.github.io/libstb/docs/image/channels-and-alpha

Inputs: badge.png, chelsea.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
