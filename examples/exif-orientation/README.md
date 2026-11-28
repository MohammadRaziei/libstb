# exif-orientation

Reads the EXIF Orientation tag of a phone photo, and turns the picture upright while decoding or afterwards.

Page: https://mohammadraziei.github.io/libstb/docs/image/exif-orientation

Inputs: sideways.jpg

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
