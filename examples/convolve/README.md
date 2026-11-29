# convolve

Convolves a picture with a sharpening kernel, an edge kernel and a box kernel, and with a separable binomial kernel, which is close to a Gaussian blur and much cheaper.

Page: https://mohammadraziei.github.io/libstb/docs/processing/convolve

Inputs: astronaut.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
