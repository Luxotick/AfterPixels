#!/usr/bin/env python3
"""
Convert mermi.png (32x16, 2 horizontal frames of 16x16) to a C header.
PSP GU requires power-of-2 texture dimensions: 32x16 is already POT.
"""
import struct, os, sys
try:
    from PIL import Image
except ImportError:
    print("ERROR: pip install Pillow"); sys.exit(1)

BASE     = os.path.dirname(__file__)
INPUT    = os.path.join(BASE, "mermi.png")
OUTPUT   = os.path.join(BASE, "src", "mermi_data.h")

FRAME_W     = 16
FRAME_H     = 16
FRAME_COUNT = 2
TEX_W       = 32   # POT >= 32
TEX_H       = 16   # POT >= 16

img = Image.open(INPUT).convert("RGBA")
w, h = img.size
print(f"Input: {w}x{h}")
assert w == 32 and h == 16, f"Expected 32x16, got {w}x{h}"

# Build padded texture (tex_w x tex_h), extra pixels transparent
pixels = bytearray()
for y in range(TEX_H):
    for x in range(TEX_W):
        if x < w and y < h:
            r, g, b, a = img.getpixel((x, y))
            pixels += struct.pack("BBBB", r, g, b, a)
        else:
            pixels += b'\x00\x00\x00\x00'

with open(OUTPUT, "w") as f:
    f.write("/* Auto-generated from mermi.png -- do not edit */\n")
    f.write("#ifndef MERMI_DATA_H\n#define MERMI_DATA_H\n\n")
    f.write(f"#define MERMI_TEX_W       {TEX_W}\n")
    f.write(f"#define MERMI_TEX_H       {TEX_H}\n")
    f.write(f"#define MERMI_FRAME_W     {FRAME_W}\n")
    f.write(f"#define MERMI_FRAME_H     {FRAME_H}\n")
    f.write(f"#define MERMI_FRAME_COUNT {FRAME_COUNT}\n\n")
    f.write("static const unsigned char __attribute__((aligned(16))) mermi_texture_data[] = {\n")
    for i in range(0, len(pixels), 16):
        chunk = pixels[i:i+16]
        f.write("    " + ", ".join(f"0x{b:02X}" for b in chunk) + ",\n")
    f.write("};\n\n")
    f.write("#endif /* MERMI_DATA_H */\n")

print(f"Written {OUTPUT} ({len(pixels)} bytes)")
