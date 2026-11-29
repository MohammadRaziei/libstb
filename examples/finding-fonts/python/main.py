import os

import libstb as stb

# Every face of every font file under the folders you give (subfolders too), sorted by path.
# Without `dirs` it looks in the system font folders: stb.Font.system_font_dirs().
faces = stb.Font.system_fonts(dirs=["."])
for face in faces:
    kind = "bold" if face.bold else "regular"
    print(f"{os.path.basename(face.path)}: {face.family_name}, {kind}, weight {face.weight} (can be {face.weight_min} to {face.weight_max})")

# Choose by what the faces say about themselves, and open the one you want: a path and the number of the face in its file.
bold = next(face for face in faces if face.family_name == "Vazirmatn" and face.weight == 700)
font = stb.Font.open(bold.path, index=bold.index)
print("opened:", font.family_name, "weight", font.weight, "bold:", "yes" if font.is_bold else "no")

# One file, read for its name and style only: no glyph, outline or metric is parsed.
info = stb.Font.scan("Vazirmatn-Variable.ttf")[0]
print("scanned:", info.family_name, "from weight", info.weight_min, "to", info.weight_max)
