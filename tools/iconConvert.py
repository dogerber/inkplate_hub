# -----------
# Simple python script to
# create icon header files for Inkplate 6
# Arduino sketches
#
# Takes all files from icons/ and saves them to include/binary_Icons/
#
# -----------

from PIL import Image
import os, sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
ICONS = os.path.join(ROOT, "icons")
OUT = os.path.join(ROOT, "include", "binary_Icons")

os.makedirs(OUT, exist_ok=True)

for file in os.listdir(ICONS):
    if file == ".DS_Store":
        continue
    im = Image.open(os.path.join(ICONS, file))
    im = im.resize((152, 152))
    alp = im.split()[-1]
    s = [0 for x in range(152 * 152)]
    for y in range(152):
        for x in range(152):
            # print(im.getpixel((x, y)))
            if alp.getpixel((x, y)) > 128:
                s[(x + 152 * y) // 8] |= 1 << (7 - (x + 152 * y) % 8)

    with open(os.path.join(OUT, "icon_" + file[:-4] + ".h"), "w") as f:
        print("const uint8_t icon_" + file[:-4] + "[] PROGMEM = {", file=f)
        print(",".join(list(map(hex, s))), file=f)
        print("};", file=f)
