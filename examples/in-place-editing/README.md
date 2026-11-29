# in-place-editing

Changes a picture where it is with the `*_inplace` functions of tone and morphology, and checks that they give the same bytes as the functions that make a new picture.

Page: https://mohammadraziei.github.io/libstb/docs/processing/in-place-editing

Inputs: camera.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
