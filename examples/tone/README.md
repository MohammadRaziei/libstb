# tone

Changes the tones of a gray photograph with equalize, auto contrast, CLAHE, gamma and levels, and gives one picture the tones of another.

Page: https://mohammadraziei.github.io/libstb/docs/processing/tone

Inputs: camera.png, astronaut.png, chelsea.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
