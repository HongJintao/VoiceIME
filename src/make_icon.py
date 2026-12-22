#!/usr/bin/env python3
"""Generate voiceime.ico (PNG-compressed entries, 16/32/48/64) without external deps."""
import struct, zlib, os

HERE = os.path.dirname(os.path.abspath(__file__))

def clamp(v, lo=0, hi=255):
    return max(lo, min(hi, int(v)))

def make_rgba(size):
    """Rounded blue square + three white sound bars."""
    px = [[(0, 0, 0, 0) for _ in range(size)] for _ in range(size)]
    r = size * 0.20          # corner radius
    for y in range(size):
        for x in range(size):
            # rounded rect SDF
            cx = min(max(x + 0.5, r), size - r)
            cy = min(max(y + 0.5, r), size - r)
            dx, dy = x + 0.5 - cx, y + 0.5 - cy
            d = (dx * dx + dy * dy) ** 0.5
            if d <= r + 0.5:
                a = 255 if d <= r - 0.5 else clamp((r + 0.5 - d) * 255)
                px[y][x] = (45, 108, 223, a)
    # three bars (x fractions, height fractions)
    bars = [(0.30, 0.34), (0.47, 0.56), (0.64, 0.42)]
    bw = size * 0.125
    for fx, fh in bars:
        x0 = size * fx
        y0 = size * (0.5 - fh / 2)
        y1 = size * (0.5 + fh / 2)
        for y in range(max(0, int(y0)), min(size, int(y1) + 1)):
            for x in range(max(0, int(x0)), min(size, int(x0 + bw) + 1)):
                # 1px soft edge
                ex = min(x + 0.5 - x0, x0 + bw - (x + 0.5))
                ey = min(y + 0.5 - y0, y1 - (y + 0.5))
                e = min(ex, ey)
                if e > 0:
                    px[y][x] = (255, 255, 255, clamp(e * 255))
    return px

def png_bytes(px):
    h = len(px)
    w = len(px[0])
    raw = bytearray()
    for row in px:
        raw.append(0)
        for r, g, b, a in row:
            raw += bytes((r, g, b, a))
    def chunk(tag, data):
        return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag + data) & 0xffffffff)
    return (b'\x89PNG\r\n\x1a\n'
            + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0))
            + chunk(b'IDAT', zlib.compress(bytes(raw), 9))
            + chunk(b'IEND', b''))

def main():
    sizes = [16, 32, 48, 64]
    pngs = [(s, png_bytes(make_rgba(s))) for s in sizes]
    out = bytearray()
    out += struct.pack('<HHH', 0, 1, len(pngs))
    offset = 6 + 16 * len(pngs)
    for s, data in pngs:
        out += struct.pack('<BBBBHHII', s if s < 256 else 0, s if s < 256 else 0, 0, 0, 1, 32, len(data), offset)
        offset += len(data)
    for _, data in pngs:
        out += data
    path = os.path.join(HERE, 'voiceime.ico')
    with open(path, 'wb') as f:
        f.write(out)
    print('wrote', path, len(out), 'bytes')

if __name__ == '__main__':
    main()
