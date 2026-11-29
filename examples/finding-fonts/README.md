# finding-fonts

Lists the fonts in a folder with their family, weight and style, picks the bold face and opens it, and reads one file without opening it.

Page: https://mohammadraziei.github.io/libstb/docs/font/finding-fonts

Inputs: Vazirmatn-Regular.ttf, Vazirmatn-Bold.ttf, Vazirmatn-Variable.ttf

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
