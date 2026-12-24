#!/usr/bin/env python3
"""The logo, drawn by code: two bananas on one stem around a play button. Run it after changing a shape or a colour:
    python3 tools/make-logo.py
It writes the shapes for the app (src/logo_shapes.h), the pictures BananaOS shows (packaging/twinana-tile.png,
packaging/store/icon.png) and the vector files (packaging/logo/*.svg). Nothing but Python's own library is needed.
Coordinates run from -1 to 1 across the picture, y downwards."""
import math, os, struct, zlib
from math import cos, sin, pi, radians

os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
YELLOW, SHADE, SHINE = (250, 204, 60), (228, 168, 30), (255, 226, 122)
GREEN, STEM, BROWN = (150, 170, 58), (118, 142, 48), (92, 60, 30)
GROUND, WHITE, PURPLE = (62, 42, 112), (245, 244, 250), (76, 54, 128)


def banana(side, lo=-1.0, hi=1.0, t0=0.0, t1=1.0, steps=26):
    """A stroke along an arc, thick in the middle. t0..t1: the part of its length from the neck to the tip; lo..hi: the
    part of its thickness from the outer edge to the inner. side: -1 the left one, 1 the right one."""
    cx, cy, radius, start, end = .15, .085, .67, 253, 117
    outer, inner = [], []
    for i in range(steps + 1):
        t = t0 + (t1 - t0) * i / steps
        a = radians(start + (end - start) * t)
        half = .05 + .135 * sin(pi * min(1, t * 1.02 + .0)) ** .85 if 0 < t < .98 else .05
        for line, k in ((outer, lo), (inner, hi)):
            r = radius - k * half
            line.append((-side * (cx + r * cos(a)), cy + r * sin(a)))
    return outer + inner[::-1]


def rounded(points, r, steps=8):
    """A polygon with round corners."""
    out, m = [], len(points)
    for i, c in enumerate(points):
        p, q = points[i - 1], points[(i + 1) % m]
        u = [(p[k] - c[k]) / math.dist(p, c) for k in (0, 1)]
        v = [(q[k] - c[k]) / math.dist(q, c) for k in (0, 1)]
        half = math.acos(u[0] * v[0] + u[1] * v[1]) / 2
        middle = math.hypot(u[0] + v[0], u[1] + v[1])
        o = [c[k] + (u[k] + v[k]) / middle * r / sin(half) for k in (0, 1)]
        from_, to = [math.atan2(c[1] + w[1] * r / math.tan(half) - o[1], c[0] + w[0] * r / math.tan(half) - o[0]) for w in (u, v)]
        turn = (to - from_ + pi) % (2 * pi) - pi
        out += [(o[0] + r * cos(from_ + turn * k / steps), o[1] + r * sin(from_ + turn * k / steps)) for k in range(steps + 1)]
    return out


ground = rounded([(-1, -1), (1, -1), (1, 1), (-1, 1)], .44, 16)
mark = []  # the layers from the back to the front
for side in (-1, 1):
    mark += [(banana(side), YELLOW), (banana(side, hi=-.30), SHADE), (banana(side, .22, .50, .24, .84, 14), SHINE),
             (banana(side, t1=.10, steps=5), GREEN), (banana(side, t0=.955, steps=3), BROWN)]
mark += [(rounded([(-.062, -.79), (.062, -.79), (.112, -.555), (-.112, -.555)], .035), STEM),
         (rounded([(-.078, -.83), (.078, -.83), (.078, -.755), (-.078, -.755)], .025), BROWN)]
play = rounded([(-.185, -.18), (.275, .085), (-.185, .35)], .06)


def fill(picture, pts, colour):
    """One polygon, in pixels, over the picture (rows of [r, g, b, a], the colour multiplied by the cover): four lines in
    each row of pixels, each line's cover exact from its left end to its right."""
    n, edges = len(picture[0]), list(zip(pts, pts[1:] + pts[:1]))
    for row in range(max(0, int(min(y for _, y in pts))), min(len(picture), int(max(y for _, y in pts)) + 1)):
        cover, lines = {}, []
        for line in range(4):
            y = row + (line + .5) / 4
            lines.append(sorted(a[0] + (y - a[1]) * (b[0] - a[0]) / (b[1] - a[1]) for a, b in edges if (a[1] <= y) != (b[1] <= y)))
        whole = range(0)  # the pixels covered by all four, at once
        if all(len(cuts) == 2 for cuts in lines):
            whole = range(max(0, int(max(cuts[0] for cuts in lines)) + 1), min(n, int(min(cuts[1] for cuts in lines))))
            picture[row][whole.start:whole.stop] = [[*map(float, colour), 255.0] for _ in whole]
        for cuts in lines:
            for left, right in zip(cuts[::2], cuts[1::2]):
                left, right = max(0, left), min(n, right)
                for x in (*range(int(left), min(n, int(right) + 1, whole.start)), *range(max(int(left), whole.stop), min(n, int(right) + 1))) if whole else range(int(left), min(n, int(right) + 1)):
                    cover[x] = cover.get(x, 0) + max(0, min(right, x + 1) - max(left, x)) / 4
        for x, c in cover.items():
            p = picture[row][x]
            for k in range(3): p[k] = colour[k] * c + p[k] * (1 - c)
            p[3] = 255 * c + p[3] * (1 - c)


def png(path, n, layers, size=1.0):
    """size: how much of the picture's width it takes, the rest left clear around it."""
    picture = [[[0.0] * 4 for _ in range(n)] for _ in range(n)]
    for points, colour in layers: fill(picture, [((x * size + 1) * n / 2, (y * size + 1) * n / 2) for x, y in points], colour)
    write(path, picture)


def write(path, picture):
    raw = bytearray()
    for row in picture:
        raw.append(0)
        for r, g, b, a in row: raw += bytes([min(255, round(c * 255 / a)) if a else 0 for c in (r, g, b)] + [round(a)])
    chunk = lambda kind, data: struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', len(picture[0]), len(picture), 8, 6, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(bytes(raw), 9)) + chunk(b'IEND', b''))


def svg(path, layers):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 512 512">\n<title>Twinana</title>\n')
        for points, colour in layers:
            f.write('<path fill="#%02x%02x%02x" d="M%sZ"/>\n' % (*colour, 'L'.join('%.1f %.1f' % ((x + 1) * 256, (y + 1) * 256) for x, y in points)))
        f.write('</svg>\n')


def header(path):
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write('// Written by tools/make-logo.py: change the shapes there.\n#pragma once\n\nnamespace app\n{\n\tstruct LogoPoint { short x, y; };	// thousandths, -1000..1000\n'
                '\tstruct LogoShape { unsigned char r, g, b; int from, count; };	// points of LOGO_POINTS; the last shape is the play button\n')
        points, shapes = [], []
        for pts, c in mark + [(play, WHITE)]:
            shapes.append('{%d, %d, %d, %d, %d}' % (*c, len(points), len(pts)))
            points += ['{%d, %d}' % (round(x * 1000), round(y * 1000)) for x, y in pts]
        f.write('\tconst LogoPoint LOGO_POINTS[] = {\n')
        for i in range(0, len(points), 10): f.write('\t\t' + ', '.join(points[i:i + 10]) + ',\n')
        f.write('\t};\n\tconst LogoShape LOGO_SHAPES[] = {\n\t\t' + ',\n\t\t'.join(shapes) + ',\n\t};\n}\n')


if __name__ == '__main__':
    whole = [(ground, GROUND)] + mark + [(play, WHITE)]
    header('src/logo_shapes.h')
    # as large as the others beside it: the Store apps' covers take 67-84% of theirs, the catalog's square icons 30 of 32
    png('packaging/twinana-tile.png', 256, whole, .72)
    png('packaging/store/icon.png', 32, whole, 30 / 32)
    svg('packaging/logo/twinana.svg', whole)
    svg('packaging/logo/twinana-mark-dark.svg', mark + [(play, WHITE)])  # without the ground, for a dark page
    svg('packaging/logo/twinana-mark-light.svg', mark + [(play, PURPLE)])  # and for a light one
