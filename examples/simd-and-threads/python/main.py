import libstb as stb

big = stb.Image.open("astronaut.png").resize(1200, 800)
overlay = big.resize(1000, 700)


def work():
    """One resize (it can use several threads) and one blend (it has SIMD kernels): the bytes they give."""
    return big.resize(300, 200).tobytes(), big.blend(overlay, 10, 10).tobytes()


reference = work()  # automatic: the best backend and as many threads as pay for themselves
print("scalar is always available:", "yes" if "scalar" in stb.simd_backends() else "no")

# A block changes this thread only, and the old setting comes back when it ends. Blocks nest.
with stb.threads(1), stb.simd("scalar"):  # no worker threads, the portable code
    print("inside the block:", stb.simd_name(), "backend,", stb.thread_count(), "thread")
    same = work() == reference

print("same pixels with one thread and the scalar code:", "yes" if same else "no")
print("after the block the best backend is back:", "yes" if stb.simd_name() == stb.simd_backends()[0] else "no")
