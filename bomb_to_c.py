#!/usr/bin/env python3
"""
Convert bomb.png (32x16) to src/bomb_data.h.

Sprite sheet layout:
  Left 16x16 block contains idle frames:
    x= 0.. 7, y=0..7  : bomb idle frame 0  (8x8)
    x= 8..15, y=0..7  : bomb idle frame 1  (8x8)
  Right 16x16 block contains explosion:
    x=16..31, y=0..15 : explosion frame    (16x16)

Texture is 32x16 — already power-of-two.
"""
import struct, os, sys
try:
    from PIL import Image
except ImportError:
    print("ERROR: pip install Pillow"); sys.exit(1)

BASE   = os.path.dirname(__file__)
INPUT  = os.path.join(BASE, "bomb.png")
OUTPUT = os.path.join(BASE, "src", "bomb_data.h")

TEX_W = 32
TEX_H = 16

img = Image.open(INPUT).convert("RGBA")
w, h = img.size
print(f"Input: {w}x{h}")
assert w == 32 and h == 16, f"Expected 32x16, got {w}x{h}"

pixels = bytearray()
for y in range(TEX_H):
    for x in range(TEX_W):
        r, g, b, a = img.getpixel((x, y))
        pixels += struct.pack("BBBB", r, g, b, a)

with open(OUTPUT, "w") as f:
    f.write("/* Auto-generated from bomb.png -- do not edit */\n")
    f.write("#ifndef BOMB_DATA_H\n#define BOMB_DATA_H\n\n")
    f.write(f"#define BOMB_TEX_W         {TEX_W}\n")
    f.write(f"#define BOMB_TEX_H         {TEX_H}\n")
    f.write( "#define BOMB_IDLE_FRAME_W  8\n")
    f.write( "#define BOMB_IDLE_FRAME_H  8\n")
    f.write( "#define BOMB_IDLE_FRAMES   2\n")
    f.write( "#define BOMB_EXPL_X        16\n")
    f.write( "#define BOMB_EXPL_W        16\n")
    f.write( "#define BOMB_EXPL_H        16\n\n")
    f.write("static const unsigned char __attribute__((aligned(16))) bomb_texture_data[] = {\n")
    for i in range(0, len(pixels), 16):
        chunk = pixels[i:i+16]
        f.write("    " + ", ".join(f"0x{b:02X}" for b in chunk) + ",\n")
    f.write("};\n\n")
    f.write("#endif /* BOMB_DATA_H */\n")

print(f"Written {OUTPUT} ({len(pixels)} bytes)")
