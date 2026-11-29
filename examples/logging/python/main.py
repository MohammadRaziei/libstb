import logging
import sys

import libstb as stb


class Collect(logging.Handler):
    """Keeps the name of the logger of every record it gets."""

    def __init__(self):
        super().__init__()
        self.names = []

    def emit(self, record):
        self.names.append(record.name)


# libstb logs through Python's logging, to a logger named "libstb" with children such as "libstb.decode".
# It is silent unless a level lets its messages through.
collect = Collect()
library = logging.getLogger("libstb")
library.setLevel(logging.DEBUG)
library.addHandler(collect)

img = stb.Image.open("astronaut.png").resize(3000, 2000)
print("loggers heard:", ", ".join(sorted(set(collect.names))))

# A level silences it again.
heard = len(collect.names)
library.setLevel(logging.CRITICAL)
img.resize(750, 500)
print("new records at level critical:", len(collect.names) - heard)

# Your own messages go through the same machinery.
mine = logging.getLogger("myapp")
handler = logging.StreamHandler(sys.stdout)
handler.setFormatter(logging.Formatter("%(levelname)s %(name)s: %(message)s"))
mine.addHandler(handler)
mine.setLevel(logging.INFO)
mine.info("done")
