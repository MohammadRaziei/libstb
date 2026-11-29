# components

Finds the separate white pieces of a cleaned mask, reports how many there are and how big the largest is, and draws a box around every sizeable one.

Page: https://mohammadraziei.github.io/libstb/docs/processing/components

Inputs: camera.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
