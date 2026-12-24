#!/usr/bin/env python3
"""The banner, drawn by code like the logo and out of its shapes. Run it after changing a shape, a colour or the words:
    python3 tools/make-banner.py
It writes packaging/banner/twinana-banner.svg and .png (1280x320, round corners: the README's head) and
packaging/banner/twinana-social.png (1280x640: the picture GitHub shows where the project is linked).
Nothing but Python's own library is needed: the letters are strokes too, defined below. Coordinates are pixels."""
import importlib, os, sys
from math import cos, sin, atan2, hypot, pi, radians

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
logo = importlib.import_module('make-logo')  # (it also goes to the project's folder)
YELLOW, GROUND, WHITE = logo.YELLOW, logo.GROUND, logo.WHITE
TONE = (71, 49, 126)  # on the ground, just seen
SOFT = (201, 190, 232)
BODY, EDGE, DARK, KEY = (240, 237, 248), (196, 186, 224), (30, 24, 48), (92, 74, 140)
CHAT, LINE, FIELD = (24, 22, 34), (112, 108, 134), (44, 40, 62)
RED = (232, 58, 72)
CHATTERS = ((255, 127, 80), (95, 200, 255), (154, 205, 50), (255, 105, 180))


# ---- shapes ---------------------------------------------------------------------------------------------------------
def arc(cx, cy, rx, ry, a, b, steps=20):
    """From the angle a to b, in degrees; y upwards, as the letters have it."""
    return [(cx + rx * cos(radians(a + (b - a) * i / steps)), cy + ry * sin(radians(a + (b - a) * i / steps))) for i in range(steps + 1)]


def pen(line, w, steps=10):
    """The outline of a stroke w wide along the line, with round ends; along a ring, its two edges."""
    h, sides, closed = w / 2, ([], []), len(line) > 2 and hypot(line[0][0] - line[-1][0], line[0][1] - line[-1][1]) < 1e-6
    for i, (x, y) in enumerate(line):
        (ax, ay), (bx, by) = line[max(0, i - 1)], line[min(len(line) - 1, i + 1)]
        if closed and i in (0, len(line) - 1): (ax, ay), (bx, by) = line[-2], line[1]
        d = hypot(bx - ax, by - ay)
        nx, ny = -(by - ay) / d * h, (bx - ax) / d * h
        sides[0].append((x + nx, y + ny))
        sides[1].append((x - nx, y - ny))
    if closed: return sides[0] + sides[1][::-1]

    def cap(c, start):
        a = atan2(start[1] - c[1], start[0] - c[0])
        return [(c[0] + h * cos(a - pi * k / steps), c[1] + h * sin(a - pi * k / steps)) for k in range(1, steps)]
    return sides[0] + cap(line[-1], sides[0][-1]) + sides[1][::-1] + cap(line[0], sides[1][0])


def box(x, y, w, h, r):
    return logo.rounded([(x, y), (x + w, y), (x + w, y + h), (x, y + h)], min(r, w / 2 - .01, h / 2 - .01), 10)


def disc(x, y, r):
    return arc(x, y, r, r, 0, 360, 36)[:-1]


def cut(points, window):
    """What of a polygon lies in the window, a convex one."""
    area = sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(window, window[1:] + window[:1]))
    if area < 0: window = window[::-1]
    for a, b in zip(window, window[1:] + window[:1]):
        side = lambda p: (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0])
        out = []
        for p, q in zip(points, points[1:] + points[:1]):
            sp, sq = side(p), side(q)
            if sp >= 0: out.append(p)
            if (sp >= 0) != (sq >= 0): out.append(tuple(p[k] + (q[k] - p[k]) * sp / (sp - sq) for k in (0, 1)))
        points = out
        if len(points) < 3: return []
    return points


def place(layers, x, y, size=1.0, turn=0.0):
    """Layers moved to (x, y), made larger and turned (degrees)."""
    c, s = cos(radians(turn)) * size, sin(radians(turn)) * size
    return [([(x + px * c - py * s, y + px * s + py * c) for px, py in pts], colour) for pts, colour in layers]


def within(layers, window):
    return [(pts, colour) for pts, colour in ((cut(pts, window), colour) for pts, colour in layers) if pts]


# ---- letters: strokes, a small letter 1 high, y upwards -------------------------------------------------------------
def stem(x, a, b): return [(x, a), (x, b)]
def ring(cx, cy, rx, ry): return arc(cx, cy, rx, ry, 0, 360, 48)
def arch(x, w): return [(x, .5)] + arc(x + w / 2, 1 - w / 2, w / 2, w / 2, 180, 0) + [(x + w, 0)]
def cup(x, w, top=1.0): return [(x, top)] + arc(x + w / 2, w / 2, w / 2, w / 2, 180, 360) + [(x + w, top)]


S, R, O = .17, .09, .02  # the room beside a straight side, a round one and an open one
LETTERS = {  # its strokes, its width, the room on its left and on its right
    'a': ([ring(.48, .5, .48, .5), stem(.96, 0, 1)], .96, R, S),
    'b': ([ring(.48, .5, .48, .5), stem(0, 0, 1.5)], .96, S, R),
    'c': ([arc(.48, .5, .48, .5, 48, 312, 36)], .82, R, O),
    'f': ([[(.26, 0), (.26, 1.2)] + arc(.56, 1.2, .3, .3, 180, 80), [(0, 1), (.56, 1)]], .6, O, O),
    'h': ([stem(0, 0, 1.5), arch(0, .86)], .86, S, S),
    'i': ([stem(0, 0, 1), 'dot'], 0, S, S),
    'l': ([stem(0, 0, 1.5)], 0, S, S),
    'n': ([stem(0, 0, 1), arch(0, .86)], .86, S, S),
    'o': ([ring(.5, .5, .5, .5)], 1, R, R),
    'p': ([ring(.48, .5, .48, .5), stem(0, -.5, 1)], .96, S, R),
    'r': ([stem(0, 0, 1), [(0, .5)] + arc(.42, .58, .42, .42, 180, 70)], .52, S, O),
    's': ([arc(.36, .75, .34, .25, 40, 270, 24) + arc(.36, .25, .36, .25, 90, -140, 24)], .72, R, R),
    't': ([[(.26, 1.4), (.26, .3)] + arc(.56, .3, .3, .3, 180, 280), [(0, 1), (.58, 1)]], .6, O, O),
    'w': ([cup(0, .66), cup(.66, .66)], 1.32, S, S),
    'B': ([stem(0, 0, 1.5), [(0, 1.5), (.5, 1.5)] + arc(.5, 1.14, .36, .36, 90, -90) + [(0, .78)],
           [(0, .78), (.54, .78)] + arc(.54, .39, .39, .39, 90, -90) + [(0, 0)]], .93, S, R),
    'O': ([ring(.7, .75, .7, .75)], 1.4, R, R),
    'S': ([arc(.48, 1.12, .44, .38, 35, 270, 24) + arc(.48, .37, .48, .37, 90, -145, 24)], .96, R, R),
    'T': ([[(0, 1.5), (1.14, 1.5)], stem(.57, 0, 1.5)], 1.14, O, O),
    'U': ([cup(0, 1.06, 1.5)], 1.06, S, S),
    'L': ([[(0, 1.5), (0, 0)], [(0, 0), (.74, 0)]], .74, S, O),
    'I': ([stem(0, 0, 1.5)], 0, S, S),
    'V': ([[(0, 1.5), (.56, 0)], [(.56, 0), (1.12, 1.5)]], 1.12, O, O),
    'E': ([stem(0, 0, 1.5), [(0, 1.5), (.74, 1.5)], [(0, .76), (.66, .76)], [(0, 0), (.74, 0)]], .74, S, O),
}
CLOSER = {'Tw': -.2, 'ff': -.04}


def write(text, x, y, size, weight, colour):
    """Its layers and where it ends. x: the left edge; y: the line it stands on; weight: the stroke's, a small letter's
    height being 1 (from the middle of its strokes to the middle)."""
    layers, at, last = [], weight / 2, ''
    for ch in text:
        if ch == ' ':
            at, last = at + .62 + weight, ''
            continue
        strokes, width, left, right = LETTERS[ch]
        if last: at += LETTERS[last][3] + left + weight + CLOSER.get(last + ch, 0)
        for line in strokes:
            pts = disc(0, 1.5, weight * .62) if line == 'dot' else pen(line, weight)
            layers.append(([(x + (at + px) * size, y - (py + weight / 2) * size) for px, py in pts], colour))
        at, last = at + width, ch
    return layers, x + (at + weight / 2) * size


# ---- the handheld: both screens, 340 wide, its hinge at (0, 0) ------------------------------------------------------
def stream(x, y, w, h):
    """A game somebody is playing, at night, under a banana for a moon."""
    window = box(x, y, w, h, 5)
    hill = lambda cx, top, wide: [(cx + wide * cos(radians(a)), y + h + 30 - (h + 30 - top) * sin(radians(a))) for a in range(0, 181, 6)]
    s = [(window, (52, 44, 118)), (disc(x + w * .70, y + h * .33, h * .50), (61, 53, 134)), (disc(x + w * .70, y + h * .33, h * .35), (74, 65, 152))]
    s += place([(pts, c) for pts, c in logo.mark[5:10]], x + w * .60, y + h * .30, 40, 24)
    s += [(disc(x + w * a, y + h * b, r), (206, 200, 240)) for a, b, r in ((.12, .42, 1.6), (.24, .22, 1.2), (.36, .37, 1.7), (.45, .13, 1.2), (.90, .14, 1.5), (.94, .46, 1.2))]
    s += [(hill(x + w * .16, h * .60, w * .42), (70, 58, 150)), (hill(x + w * .80, h * .66, w * .46), (70, 58, 150)),
          (hill(x + w * .46, h * .76, w * .50), (52, 104, 140))]
    ground = y + h * .86
    s += [(box(x - 9, ground, w + 18, h, 4), (38, 78, 92)), (box(x - 9, ground, w + 18, 7, 3), (96, 190, 128))]
    s += [(box(x + w * .60, y + h * .64, w * .26, 13, 4), (38, 78, 92)), (box(x + w * .60, y + h * .64, w * .26, 6, 3), (96, 190, 128))]
    px, py = x + w * .30, ground  # who plays
    s += [(box(px - 11, py - 25, 22, 25, 8), (255, 127, 80)), (box(px - 2, py - 19, 5, 8, 2.4), WHITE), (box(px + 5, py - 19, 5, 8, 2.4), WHITE),
          (disc(px + 1.4, py - 14, 1.6), DARK), (disc(px + 8.4, py - 14, 1.6), DARK)]
    for k in range(3): s.append((disc(x + w * .655 + k * w * .075, y + h * .57, 4.4), YELLOW))
    live, end = write('LIVE', x + 16, y + 22.8, 5.6, .30, WHITE)
    s += [(box(x + 9, y + 9, end - x - 2, 18.4, 5), RED)] + live
    return within(s, window)


def chat(x, y, w, h):
    window = box(x, y, w, h, 5)
    s = [(window, CHAT)]
    emote = logo.mark + [(logo.play, WHITE)]
    rows = ((40, 62, 34, 'e'), (30, 44, 'e', 'e'), (52, 30, 58), (34, 86))  # each a name, then words and emotes
    for i, row in enumerate(rows):
        at, middle = x + 12, y + 19 + i * 26
        for k, part in enumerate(row):
            if part == 'e':
                s += place(emote, at + 9, middle, 11)
                at += 23
            else:
                s.append((box(at, middle - 4.5, part, 9, 4.5), LINE if k else CHATTERS[i]))
                at += part + 7
    s += [(box(x + 9, y + h - 35, w - 62, 26, 7), FIELD), (box(x + 19, y + h - 24.5, 58, 5, 2.5), LINE),
          (box(x + w - 46, y + h - 35, 37, 26, 7), YELLOW), (logo.rounded([(x + w - 33, y + h - 29), (x + w - 21, y + h - 22), (x + w - 33, y + h - 15)], 1.6), DARK)]
    return within(s, window)


def handheld():
    W, H, w, h = 348, 196, 224, 168
    s = [(box(-W / 2, -H - 4, W, H, 24), EDGE), (box(-W / 2, -H - 4, W, H - 7, 24), BODY),
         (box(-W / 2, 6, W, H + 6, 24), EDGE), (box(-W / 2, 6, W, H - 1, 24), BODY),
         (box(-W / 2 + 34, -13, W - 68, 24, 8), EDGE), (box(-34, -13, 68, 24, 6), KEY)]
    top, bottom = -H + 6, 18
    for y in (top, bottom): s.append((box(-w / 2 - 6, y - 6, w + 12, h + 12, 10), DARK))
    s += stream(-w / 2, top, w, h) + chat(-w / 2, bottom, w, h)
    for side in (-1, 1): s += [(disc(side * 146, top + 74 + k * 9, 2.2), EDGE) for k in range(4)]
    x, y = -146, bottom + 44  # the cross, the four buttons, the sticks
    s += [(box(x - 7, y - 20, 14, 40, 4), KEY), (box(x - 20, y - 7, 40, 14, 4), KEY)]
    s += [(disc(-x + a * 13.5, y + b * 13.5, 7.2), KEY) for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))]
    for side in (-1, 1): s += [(disc(side * 146, bottom + 118, 17), EDGE), (disc(side * 146, bottom + 118, 12.5), KEY)]
    return s


# ---- the banners ----------------------------------------------------------------------------------------------------
def behind(x, y, size, turn):
    """A large banana, just seen on the ground."""
    return place([(logo.banana(-1, steps=60), TONE)], x, y, size, turn)


def words(x, y, size, small):
    """The app's name and what it is. y: the line the name stands on."""
    return write('Twinana', x, y, size, .33, YELLOW)[0] + write('Unofficial Twitch app for BananaOS', x + 2, y + size * 1.08, small, .19, SOFT)[0]


def wide():
    w, h = 1280, 320
    whole = box(0, 0, w, h, 28)
    mark = place(logo.mark + [(logo.play, WHITE)], 160, 166, 124)
    return w, h, within([(whole, GROUND)] + behind(1090, 150, 460, 12) + place(handheld(), 1066, 164, .9, -9) + mark + words(288, 182, 56, 15.2), whole)


def social():
    w, h = 1280, 640
    whole = [(0, 0), (w, 0), (w, h), (0, h)]
    mark = place(logo.mark + [(logo.play, WHITE)], 173, 202, 132)
    return w, h, within([(whole, GROUND)] + behind(990, 300, 640, 12) + place(handheld(), 960, 320, 1.3, -9) + mark + words(80, 456, 59, 16), whole)


def svg(path, w, h, layers):
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %d %d">\n<title>Twinana, an unofficial Twitch app for BananaOS</title>\n' % (w, h))
        for points, colour in layers:
            f.write('<path fill="#%02x%02x%02x" d="M%sZ"/>\n' % (*colour, 'L'.join('%.1f %.1f' % p for p in points)))
        f.write('</svg>\n')


def png(path, w, h, layers):
    picture = [[[0.0] * 4 for _ in range(w)] for _ in range(h)]
    for points, colour in layers: logo.fill(picture, points, colour)
    logo.write(path, picture)


if __name__ == '__main__':
    os.makedirs('packaging/banner', exist_ok=True)
    svg('packaging/banner/twinana-banner.svg', *wide())
    png('packaging/banner/twinana-banner.png', *wide())
    png('packaging/banner/twinana-social.png', *social())
