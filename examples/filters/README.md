# filters

Blurs, smooths, sharpens and pixelates one picture with six filters, finds its edges with Canny, and reports how far each result is from the original.

Page: https://mohammadraziei.github.io/libstb/docs/processing/filters

Inputs: astronaut.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
