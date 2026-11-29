# guided-filter

Smooths a picture while keeping its edges with the guided filter, gently and strongly, with the picture itself and with a gray version of it as the guide, and compares it with a Gaussian blur.

Page: https://mohammadraziei.github.io/libstb/docs/processing/guided-filter

Inputs: astronaut.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
