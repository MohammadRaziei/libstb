import libstb as stb

# Numbers are compressible, but not as much as a repeated sentence.
text = ",".join(str(i * i % 9973) for i in range(20000)).encode()

# The level is zlib's: 1 is the fastest, 9 the smallest, 0 stores without compressing, -1 is the default (6).
for level in (1, 6, 9):
    packed = stb.zlib_compress(text, level=level)
    print(f"level {level}: {len(text)} -> {len(packed)} bytes")

# Decompression gives the bytes back, exactly.
packed = stb.zlib_compress(text)
print("round trip exact:", "yes" if stb.zlib_decompress(packed) == text else "no")

# A stream that is cut short, or damaged, is a DecodeError.
try:
    stb.zlib_decompress(packed[:-4])
except stb.DecodeError:
    print("truncated stream: decode error")

# The output is bounded: 64 MiB of zeros packs to a few dozen KiB, and a limit says no before the memory is used.
bomb = stb.zlib_compress(bytes(64 << 20), level=9)
print(f"64 MiB of zeros packs to {len(bomb) >> 10} KiB")
try:
    stb.zlib_decompress(bomb, max_bytes=1 << 20)
except stb.LimitError:
    print("with a 1 MiB limit: limit error")
