import libstb as stb

with open("chelsea.png", "rb") as f:
    png = f.read()


def attempt(what, data, **options):
    """Decodes `data` and says what happened: every kind of failure is an exception you can name."""
    try:
        img = stb.Image.decode(data, **options)
        print(f"{what}: decoded {img.width}x{img.height}")
    except stb.LimitError:
        print(f"{what}: limit error")
    except stb.DecodeError:
        print(f"{what}: decode error")


# A whole file in memory: the format is found from the bytes, not from a name.
attempt("a real png", png)

# The header alone: the size and the channels, with no pixel memory.
info = stb.iminfo(png)
print(f"the header says {info.width}x{info.height}, {info.channels} channels")

# The limit counts the bytes the pixels would need, and it is checked from the header, before any pixel memory exists.
print("default limit:", stb.DEFAULT_MAX_BYTES >> 20, "MiB")
attempt("1 MiB limit", png, max_bytes=1 << 20)
attempt("1 KiB limit", png, max_bytes=1 << 10)

# What is not an image, or not all of one.
attempt("garbage", bytes(100))
attempt("half a png", png[: len(png) // 2])

try:
    stb.Image.open("no/such/file.png")
except OSError:
    print("missing file: io error")
