# blending-and-masks

Blends one picture over another with six blend modes, at half opacity, through a mask, with a Porter-Duff operator, and on a canvas.

Page: https://mohammadraziei.github.io/libstb/docs/canvas/blending-and-masks

Inputs: chelsea.png, badge.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
