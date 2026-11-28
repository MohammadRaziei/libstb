# text-size

Estimates the size of a text without any font file, and compares the estimate with the real measurement.

Page: https://mohammadraziei.github.io/libstb/docs/font/text-size

Inputs: Vazirmatn-Regular.ttf

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
