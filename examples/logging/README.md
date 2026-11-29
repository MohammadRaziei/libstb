# logging

Listens to the debug messages libstb logs, shows which loggers they come from, silences them with a level, and logs a message of your own.

Page: https://mohammadraziei.github.io/libstb/docs/runtime/logging

Inputs: astronaut.png

Run it in an empty folder that holds the input files (they are in `data/images/` and `data/fonts/`):

```bash
# Python
pip install libstb
python python/main.py

# C++: build cpp/main.cpp with the CMake recipe of the install page, then run the program in the same folder
```

The results are written to `out/`.
