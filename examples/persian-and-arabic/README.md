# persian-and-arabic

Draws Persian, Arabic and mixed Latin and Persian text, right-aligned, on a flat background.

Page: https://mohammadraziei.github.io/libstb/docs/font/persian-and-arabic

Inputs: Vazirmatn-Regular.ttf, astronaut.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
