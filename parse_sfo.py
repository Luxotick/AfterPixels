import struct, sys

def parse_pbp_sfo(path):
    data = open(path, 'rb').read()
    sfo_off = struct.unpack_from('<I', data, 8)[0]
    sfo = data[sfo_off:]
    ver, key_off, val_off, count = struct.unpack_from('<IIII', sfo, 4)
    for i in range(count):
        koff, align, vtype, vsize, vtotaloff = struct.unpack_from('<HHIII', sfo, 20 + i*16)
        key_end = sfo.index(0, key_off + koff)
        key = sfo[key_off + koff:key_end].decode()
        val_raw = sfo[val_off + vtotaloff:val_off + vtotaloff + vsize]
        if vtype == 2:
            val = val_raw.rstrip(b'\x00').decode(errors='replace')
        elif vtype == 4:
            val = str(struct.unpack_from('<I', val_raw)[0]) if vsize >= 4 else val_raw.hex()
        else:
            val = val_raw.hex()
        print(f"  {key} = {val}")

print("=== LuxotSurvivors ===")
parse_pbp_sfo('/mnt/c/Users/mert/Documents/luxotsurvivors/build/EBOOT.PBP')
print("\n=== Bad Apple ===")
parse_pbp_sfo('/mnt/c/Users/mert/Documents/psp_badapple/build/EBOOT.PBP')
