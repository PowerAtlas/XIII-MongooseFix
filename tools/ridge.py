"""Measure a conservative ridge edit on an in-memory copy of Steam Plage01."""
import hashlib
from pathlib import Path
import struct
import sys

def trial(path):
    data = bytearray(path.read_bytes())
    original = hashlib.sha256(data).hexdigest()
    if original != "c696c8e8340dab99a47af05f6c5ec8c09feae6915f057b5b876a3f5f808d8ff6":
        raise ValueError("Unsupported map, skipping ridge trial")
    # PLterrain02 is a 32x16 G16 height field. Only test the upper ridge.
    # Fixed offsets are valid only for the exact map digest above.
    terrain, heightmap = 40279, 443629
    vertices = terrain + 608
    unit = struct.unpack_from("<f", data, terrain + 34)[0] / 256
    heights = struct.unpack_from("<512H", data, heightmap)
    z = [struct.unpack_from("<f", data, vertices + 12*i + 8)[0] for i in range(512)]
    for h, world in zip(heights, z):
        if abs((world - z[0]) - (h - heights[0]) * unit) > 0.001:
            raise ValueError("Height field and terrain vertices disagree")
    first = 32 + 14
    offset = heightmap + 2 * first
    before = struct.unpack_from("<6H", data, offset)
    after = list(before)
    for i in range(1, 5):
        after[i] += max(-32, min(32, round((before[i-1]+before[i+1]-2*before[i])/4)))
    struct.pack_into("<6H", data, offset, *after)
    print("Ridge heights", before, "->", struct.unpack_from("<6H", data, offset))
    struct.pack_into("<6H", data, offset, *before)
    if hashlib.sha256(data).hexdigest() != original:
        raise RuntimeError("Rollback failed")
    print("Restored", original)
    return {first + i: (new - old) * unit
            for i, (old, new) in enumerate(zip(before, after)) if old != new}

if __name__ == "__main__":
    print("Predicted vertex Z changes in world units", trial(Path(sys.argv[1])))
