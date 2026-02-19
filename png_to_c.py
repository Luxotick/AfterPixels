#!/usr/bin/env python3
"""
Convert orb.png to a C header.
Supports multiple frames (arranged horizontally) or a single frame.
Pads texture width to power-of-2 for PSP GU compatibility.
"""
import struct, sys, os
try:
    from PIL import Image
except ImportError:
    print("ERROR: pip install Pillow"); sys.exit(1)

BASE   = os.path.dirname(__file__)
INPUT  = os.path.join(BASE, "src", "orb.png")
OUTPUT = os.path.join(BASE, "src", "orb_data.h")

img = Image.open(INPUT).convert("RGBA")
w, h = img.size
print(f"Input: {w}x{h}")

# Determine frame size (assume square frames if multi-frame)
frame_h = h
frame_w = h if w > h else w
frame_count = w // frame_w

# Power-of-2 padding
tex_w = 1
while tex_w < w: tex_w <<= 1
tex_h = 1
while tex_h < h: tex_h <<= 1

print(f"Frames: {frame_count} ({frame_w}x{frame_h}), Texture: {tex_w}x{tex_h}")

pixels = bytearray()
for y in range(tex_h):
    for x in range(tex_w):
        if x < w and y < h:
            r, g, b, a = img.getpixel((x, y))
            pixels += struct.pack("BBBB", r, g, b, a)
        else:
            pixels += b'\x00\x00\x00\x00'

with open(OUTPUT, "w") as f:
    f.write(f"/* Auto-generated from {os.path.basename(INPUT)} -- do not edit */\n")
    f.write("#ifndef ORB_DATA_H\n#define ORB_DATA_H\n\n")
    f.write(f"#define ORB_TEX_W       {tex_w}\n")
    f.write(f"#define ORB_TEX_H       {tex_h}\n")
    f.write(f"#define ORB_FRAME_W     {frame_w}\n")
    f.write(f"#define ORB_FRAME_H     {frame_h}\n")
    f.write(f"#define ORB_FRAME_COUNT {frame_count}\n\n")
    f.write("static const unsigned char __attribute__((aligned(16))) orb_texture_data[] = {\n")
    for i in range(0, len(pixels), 16):
        chunk = pixels[i:i+16]
        f.write("    " + ", ".join(f"0x{b:02X}" for b in chunk) + ",\n")
    f.write("};\n\n")
    f.write("#endif /* ORB_DATA_H */\n")

print(f"Written {OUTPUT} ({len(pixels)} bytes)")
