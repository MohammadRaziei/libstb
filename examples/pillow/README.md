# pillow

Moves pictures between libstb and Pillow, shows when the pixels are shared and when they are copied, and uses Pillow for a blur and a rectangle.

Page: https://mohammadraziei.github.io/libstb/docs/interop/pillow

Inputs: chelsea.png, badge.png

Python only: Pillow is a Python package.

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py
```

The results are written to `out/`.
