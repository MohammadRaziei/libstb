# variable-fonts

Reads the axes of a variable font, draws the same text at five weights and an in-between one, and shows what happens to a font that is not variable.

Page: https://mohammadraziei.github.io/libstb/docs/font/variable-fonts

Inputs: Vazirmatn-Variable.ttf, Vazirmatn-Regular.ttf, astronaut.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
