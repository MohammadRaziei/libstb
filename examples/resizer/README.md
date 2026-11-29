# resizer

Resizes with a Resizer: linear light against plain sRGB, the four edge modes on an enlargement, a size limit, and one Resizer reused for several pictures.

Page: https://mohammadraziei.github.io/libstb/docs/image/resizer

Inputs: astronaut.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
