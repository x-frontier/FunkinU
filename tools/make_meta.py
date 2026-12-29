#!/usr/bin/env python3
"""Generate Wii U Menu icon/splash PNGs (stdlib only, generated in CI)."""
import os, struct, zlib

def png(path, w, h, pixel):
    rows = b""
    for y in range(h):
        rows += b"\x00" + b"".join(bytes(pixel(x, y)) for x in range(w))
    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    data = (b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows, 9))
            + chunk(b"IEND", b""))
    with open(path, "wb") as f:
        f.write(data)

LANES = [(194,75,153),(18,255,5),(0,255,255),(249,57,63)]
def art(w, h):
    def pixel(x, y):
        r, g, b = 24, 16, 48
        if y > h * 3 // 4: r, g, b = 52, 32, 92
        # four lane arrows across the middle
        for i, c in enumerate(LANES):
            cx = w * (2 * i + 1) // 8
            cy = h // 2
            s = min(w, h) // 7
            dx, dy = x - cx, y - cy
            ax, ay = dx, dy
            if i == 0: ax, ay = -dy, dx
            if i == 1: ax, ay = -dx, -dy
            if i == 3: ax, ay = dy, -dx
            head = ay < 0 and abs(ax) <= ay + s
            shaft = ay >= 0 and abs(ax) <= s // 3 and ay <= s
            if head or shaft:
                return c
        return (r, g, b)
    return pixel

os.makedirs("meta", exist_ok=True)
png("meta/icon.png", 128, 128, art(128, 128))
png("meta/splash-tv.png", 1280, 720, art(1280, 720))
png("meta/splash-drc.png", 854, 480, art(854, 480))
print("meta art generated")
