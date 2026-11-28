import libstb as stb

text = "Hello, libstb"

# Without any font file: fixed tables for three generic families, the same numbers on every machine.
for family in ("sans", "serif", "mono"):
    size = stb.estimate_text(text, 16, family)
    print(f"{family}: {round(size.width)} x {round(size.height)}")

# With a real font the number is exact.
font = stb.Font.open("Vazirmatn-Regular.ttf")
real = font.measure(text, 16)
print(f"Vazirmatn: {round(real.width)} x {round(real.height)}")

# Lines work the same way in both.
print("lines:", stb.estimate_text("one\ntwo\nthree", 16).lines)
print("estimated ascent at 16 px:", round(stb.estimate_metrics(16).ascent))
