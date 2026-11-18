import re, sys
from PIL import Image
src, out = sys.argv[1], sys.argv[2]
txt = open(src).read().split("{", 1)[1].rsplit("}", 1)[0]
data = bytes(int(v) for v in re.findall(r"\d+", txt))
img = Image.frombytes("RGB", (320, 320), data).crop((0, 70, 320, 250)).resize((160, 90), Image.LANCZOS)
px = img.load()
vals = [((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3) for y in range(90) for x in range(160) for (r, g, b) in [px[x, y]]]
with open(out, "w") as f:
    f.write("#include <avr/pgmspace.h>\n#define FRAME_W 160\n#define FRAME_H 90\n")
    f.write("const uint16_t frame_img[] PROGMEM = {\n")
    for i in range(0, len(vals), 12):
        f.write(",".join("0x%04X" % v for v in vals[i:i+12]) + ",\n")
    f.write("};\n")