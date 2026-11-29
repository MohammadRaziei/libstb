# warp

Rotates and scales a picture with an affine warp, then straightens a tilted rectangle with a perspective warp.

Page: https://mohammadraziei.github.io/libstb/docs/processing/warp

Inputs: chelsea.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
