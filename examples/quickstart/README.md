# quickstart

Opens a picture, makes a thumbnail that fits in 128 x 128 and writes it as a JPEG.

Page: https://mohammadraziei.github.io/libstb/docs/quickstart

Inputs: astronaut.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
