# superpixels

Cuts a photograph into about 150 compact regions of similar color, and draws their borders and their mean colors.

Page: https://mohammadraziei.github.io/libstb/docs/processing/superpixels

Inputs: astronaut.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
