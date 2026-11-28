# encode-formats

Encodes one picture to PNG, JPEG, BMP and TGA with different settings, in memory and to files, and checks what a round trip gives back.

Page: https://mohammadraziei.github.io/libstb/docs/image/encode-formats

Inputs: chelsea.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
