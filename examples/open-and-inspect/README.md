# open-and-inspect

Reads the header of four pictures without decoding them, opens one, and asks for another channel count and a vertical flip while decoding.

Page: https://mohammadraziei.github.io/libstb/docs/image/open-and-inspect

Inputs: astronaut.png, camera.png, badge.png, rocket.jpg

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
