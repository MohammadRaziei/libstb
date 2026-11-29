# simd-and-threads

Runs the same resize and blend automatically and then with one thread and the scalar code, and shows that the pixels are the same and that the settings come back.

Page: https://mohammadraziei.github.io/libstb/docs/runtime/simd-and-threads

Inputs: astronaut.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
