#!/usr/bin/env python3
"""
Convert orb.png (48x16, 3 frames) to a C header with raw RGBA pixel data.
PSP GU needs power-of-2 texture widths, so we pad to 64x16.
"""
import struct
import sys
import os

try:
    from PIL import Image
except ImportError:
    print("ERROR: Pillow not installed. Run: pip install Pillow")
    sys.exit(1)

INPUT  = os.path.join(os.path.dirname(__file__), "src", "orb.png")
OUTPUT = os.path.join(os.path.dirname(__file__), "src", "orb_data.h")

FRAME_W = 16
FRAME_H = 16
FRAME_COUNT = 3
TEX_W = 64   # Power of 2 >= 48
TEX_H = 16   # Already power of 2

img = Image.open(INPUT).convert("RGBA")
w, h = img.size
print(f"Input: {w}x{h}")
assert w == 48 and h == 16, f"Expected 48x16, got {w}x{h}"

# Build padded texture (64x16), extra pixels are transparent
pixels = bytearray()
for y in range(TEX_H):
    for x in range(TEX_W):
        if x < w:
            r, g, b, a = img.getpixel((x, y))
            pixels += struct.pack("BBBB", r, g, b, a)
        else:
            pixels += b'\x00\x00\x00\x00'

# Write C header
with open(OUTPUT, "w") as f:
    f.write("/* Auto-generated from orb.png — do not edit */\n")
    f.write("#ifndef ORB_DATA_H\n")
    f.write("#define ORB_DATA_H\n\n")
    f.write(f"#define ORB_TEX_W       {TEX_W}\n")
    f.write(f"#define ORB_TEX_H       {TEX_H}\n")
    f.write(f"#define ORB_FRAME_W     {FRAME_W}\n")
    f.write(f"#define ORB_FRAME_H     {FRAME_H}\n")
    f.write(f"#define ORB_FRAME_COUNT {FRAME_COUNT}\n\n")
    f.write("static const unsigned char __attribute__((aligned(16))) orb_texture_data[] = {\n")

    for i in range(0, len(pixels), 16):
        chunk = pixels[i:i+16]
        hex_bytes = ", ".join(f"0x{b:02X}" for b in chunk)
        f.write(f"    {hex_bytes},\n")

    f.write("};\n\n")
    f.write("#endif /* ORB_DATA_H */\n")

print(f"Written {OUTPUT} ({len(pixels)} bytes of pixel data)")
