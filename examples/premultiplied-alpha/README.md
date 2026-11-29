# premultiplied-alpha

Finds a pixel on the soft rim of a badge, shows its straight and premultiplied values, measures the round trip, and draws what happens when premultiplied pixels are read as straight.

Page: https://mohammadraziei.github.io/libstb/docs/image/premultiplied-alpha

Inputs: badge.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
