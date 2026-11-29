# dlpack

Hands the pixels of a picture to NumPy through DLPack, reshapes them for a model, and brings them back as an Image.

Page: https://mohammadraziei.github.io/libstb/docs/interop/dlpack

Inputs: chelsea.png

Python only: DLPack is how Python array libraries exchange memory.

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py
```

The results are written to `out/`.
