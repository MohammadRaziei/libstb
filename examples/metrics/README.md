# metrics

Measures how far three degraded copies of a photograph are from the original with MAE, MSE, PSNR and SSIM.

Page: https://mohammadraziei.github.io/libstb/docs/processing/metrics

Inputs: chelsea.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
