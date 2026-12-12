# superpixels

A tutorial program: it cuts a photograph into about 150 compact regions of similar color and then walks through everything you can do with them, in the order of the page. It draws the borders (the default, another color, another width), fills the regions (mean color, a color for each, your own palette, see-through), looks at one region (its size and box, a highlight, the region under a pixel), and changes the method, the compactness and the count, with a picture for each.

Page: https://mohammadraziei.github.io/libstb/docs/processing/superpixels

Inputs: sharif.jpg

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The pictures (about thirty) are written to `out/` and the program prints one line for each number the page quotes. The page shows the code of the steps from these two files, and a test checks that every line of code and every printed line of the page is really in them.
