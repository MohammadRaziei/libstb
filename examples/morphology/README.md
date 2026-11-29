# morphology

Cleans a black-and-white mask with erosion, dilation, opening, closing, the gradient and the top hat, using an elliptical structuring element.

Page: https://mohammadraziei.github.io/libstb/docs/processing/morphology

Inputs: camera.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
