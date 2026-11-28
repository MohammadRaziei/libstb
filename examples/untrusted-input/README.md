# untrusted-input

Decodes a picture from memory under size limits that are checked from the header, and shows the error each kind of bad input raises.

Page: https://mohammadraziei.github.io/libstb/docs/image/untrusted-input

Inputs: chelsea.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
