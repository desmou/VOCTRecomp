# SPDX-License-Identifier: GPL-3.0-only
"""The launcher's icon, drawn from the shapes below: a cut-corner tile with a lock-on reticle on it.

Nothing of the game is in it. The drawing method (flat shapes sampled on a 4 by 4 grid, written as a
Windows .ico) is that of Command Mission Recomp's launcher (github.com/desmou/MMXCMRecomp,
GPL-3.0-only), by the same maintainer, as Mega Man 8 Recomp's launcher has it.
"""
import math
import struct
import zlib

# The reticle's centre, and its rings' radii (outer and inner edge of the ring)
CX, CY = 32, 34
RING_OUT, RING_IN = 21, 17


def circle(cx, cy, r, n=48):
    """A circle, as a polygon."""
    return [(cx + r * math.cos(2 * math.pi * i / n), cy + r * math.sin(2 * math.pi * i / n)) for i in range(n)]


def bar(x0, y0, x1, y1):
    return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]


# Coordinates on a 64-unit square, drawn in this order. Each shape has one flat, fully opaque colour.
SHAPES = [
    ((13, 25, 48), [(3, 0), (63, 0), (63, 53), (53, 63), (0, 63), (0, 4)]),
    ((22, 44, 82), [(3, 0), (51, 0), (0, 52), (0, 4)]),
    ((255, 196, 84), [(47, 4), (59, 4), (56, 7), (44, 7)]),
    ((96, 214, 244), circle(CX, CY, RING_OUT)),                # the ring (a disc, then the tile's colour inside it)
    ((13, 25, 48), circle(CX, CY, RING_IN)),
    ((190, 238, 252), bar(CX - 1.5, CY - 27, CX + 1.5, CY - 13)),  # the cross hairs, across the ring
    ((190, 238, 252), bar(CX - 1.5, CY + 13, CX + 1.5, CY + 27)),
    ((190, 238, 252), bar(CX - 27, CY - 1.5, CX - 13, CY + 1.5)),
    ((190, 238, 252), bar(CX + 13, CY - 1.5, CX + 27, CY + 1.5)),
    ((255, 196, 84), [(CX, CY - 9), (CX + 6, CY), (CX, CY + 9), (CX - 6, CY)]),  # and the gold diamond at its heart
]


def rgba(size):
    """Sample each pixel on a 4×4 grid and retain transparency at the tile edges."""
    side = size * 4
    canvas = bytearray(side * side * 4)
    for color, points in SHAPES:
        scaled = [(x * side / 64, y * side / 64) for x, y in points]
        edges = list(zip(scaled, scaled[1:] + scaled[:1]))
        pixel = bytes((*color, 255))
        for row in range(side):
            y = row + 0.5
            xs = sorted(x1 + (y-y1) * (x2-x1) / (y2-y1)
                        for (x1, y1), (x2, y2) in edges if min(y1, y2) <= y < max(y1, y2))
            for first, last in zip(xs[::2], xs[1::2]):
                start, end = max(0, math.ceil(first - 0.5)), min(side, math.ceil(last - 0.5))
                if end > start:
                    offset = 4 * (row * side + start)
                    canvas[offset:offset + (end-start)*4] = pixel * (end-start)
    result = bytearray(size * size * 4)
    for y in range(size):
        for x in range(size):
            offset = (4*y*side + 4*x) * 4
            samples = b''.join(canvas[i:i+16] for i in range(offset, offset+4*side*4, side*4))
            count = sum(samples[3::4]) // 255
            if count:
                color = [sum(samples[channel::4]) // count for channel in range(3)]
                i = 4 * (y * size + x)
                result[i:i+4] = bytes((*color, (255 * count + 8) // 16))
    return bytes(result)


def icon_image(size, pixels):
    row_size = size * 4
    xor = bytearray()
    mask = bytearray()
    for y in reversed(range(size)):
        row = pixels[y*row_size:(y+1)*row_size]
        bgra = bytearray(row)
        bgra[0::4], bgra[2::4] = row[2::4], row[0::4]
        xor.extend(bgra)
        bits = bytearray(4 * ((size + 31) // 32))
        for x, alpha in enumerate(row[3::4]):
            if alpha == 0:
                bits[x // 8] |= 128 >> (x % 8)
        mask.extend(bits)
    return struct.pack('<IiiHHIIiiII', 40, size, 2*size, 1, 32, 0, len(xor), 0, 0, 0, 0) + xor + mask


def windows_icon(render=rgba):
    """Return the .ico file and the expected PE resources in directory order."""
    images = {size: icon_image(size, render(size)) for size in (16, 24, 32, 48, 64, 128, 256)}
    header = bytearray(struct.pack('<HHH', 0, 1, len(images)))
    position = len(header) + 16 * len(images)
    for size, image in images.items():
        dim = size % 256
        header.extend(struct.pack('<BBBBHHII', dim, dim, 0, 0, 1, 32, len(image), position))
        position += len(image)
    return bytes(header) + b''.join(images.values()), images


def png(size, render=rgba):
    """The icon as a PNG file (for the Linux launcher: its window, and its entry in the applications menu)."""
    pixels = render(size)
    rows = b"".join(b"\0" + pixels[y * size * 4:(y + 1) * size * 4] for y in range(size))

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))
