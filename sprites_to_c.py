#!/usr/bin/env python3
"""
Convert drone.png (16x16) and pizza.png (16x16) to C headers.
PSP GU requires power-of-2 texture dimensions: 16x16 is already POT.
"""
import struct, os
try:
    from PIL import Image
except ImportError:
    print("ERROR: pip install Pillow"); raise

BASE = os.path.dirname(__file__)

def convert(name, in_path, out_path, prefix):
    img = Image.open(in_path).convert("RGBA")
    w, h = img.size
    print(f"{name}: {w}x{h}")
    # Pad width to next POT if needed
    tex_w = 1
    while tex_w < w: tex_w <<= 1
    tex_h = 1
    while tex_h < h: tex_h <<= 1

    pixels = bytearray()
    for y in range(tex_h):
        for x in range(tex_w):
            if x < w and y < h:
                r, g, b, a = img.getpixel((x, y))
                pixels += struct.pack("BBBB", r, g, b, a)
            else:
                pixels += b'\x00\x00\x00\x00'

    guard = f"{prefix}_DATA_H"
    with open(out_path, "w") as f:
        f.write(f"/* Auto-generated from {os.path.basename(in_path)} -- do not edit */\n")
        f.write(f"#ifndef {guard}\n#define {guard}\n\n")
        f.write(f"#define {prefix}_TEX_W  {tex_w}\n")
        f.write(f"#define {prefix}_TEX_H  {tex_h}\n")
        f.write(f"#define {prefix}_IMG_W  {w}\n")
        f.write(f"#define {prefix}_IMG_H  {h}\n\n")
        f.write(f"static const unsigned char __attribute__((aligned(16))) {prefix.lower()}_texture_data[] = {{\n")
        for i in range(0, len(pixels), 16):
            chunk = pixels[i:i+16]
            f.write("    " + ", ".join(f"0x{b:02X}" for b in chunk) + ",\n")
        f.write("};\n\n")
        f.write(f"#endif /* {guard} */\n")
    print(f"  -> {out_path} ({len(pixels)} bytes)")

convert("drone", os.path.join(BASE, "drone.png"),
                  os.path.join(BASE, "src", "drone_data.h"), "DRONE")
convert("pizza", os.path.join(BASE, "allahpizza.png"),
                  os.path.join(BASE, "src", "pizza_data.h"), "PIZZA")
print("Done.")
