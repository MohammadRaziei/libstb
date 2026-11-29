# compress-decompress

Compresses a text with zlib at three levels, decompresses it, and shows what a truncated stream and a zip bomb raise.

Page: https://mohammadraziei.github.io/libstb/docs/zlib/compress-decompress

Inputs: none

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
