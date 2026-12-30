"""Draws examples of muons, as made by flasher/muon_generator.cpp, to muon_images.svg"""
import math
import os
CELL, GAP, TOP, LEFT = 13, 46, 92, 34
N = 16
def fitted(r, c, proto): return not proto or r in (7, 8) or c in (7, 8) or (r in (0, 15) and c in (0, 15))
def circle(D):
    """Offsets of pixels in a circle of even thickness: nearest pixel to the circle in each
    column where it is mostly horizontal, and in each row where it is mostly vertical"""
    R = (D - 1)//2
    out = set()
    for x in range(R + 1):
        y = round(math.sqrt(R*R - x*x))
        if x <= y:
            for a, b in ((x, y), (y, x)):
                out |= {(sa*a, sb*b) for sa in (1, -1) for sb in (1, -1)}
    return out
def ring(D, r0, c0, proto=False, axis=None):
    out = {}
    for i, j in circle(D):
        r, c = r0 + i, c0 + j
        if 0 <= r < N and 0 <= c < N and fitted(r, c, proto):
            a = math.radians(axis or 0)
            out[(r, c)] = 1.0 if axis is None else 0.5*(1 + (j*math.cos(a) - i*math.sin(a))/math.hypot(i, j))
    return out
def full(D): return len(circle(D))
def color(v):
    lo, hi = (30, 48, 92), (120, 200, 255)
    return '#%02x%02x%02x' % tuple(round(a + (b - a)*v) for a, b in zip(lo, hi))
panels = []
DS = (3, 5, 7, 9, 11, 13)
for D in DS: panels.append((f'Diameter {D}', f'{full(D)} pixels', ring(D, 7, 7), (7, 7), None, False))
for D, ax in zip(DS, (90, 30, 200, 135, 0, 300)): panels.append((f'Diameter {D}, gradient', f'axis {ax}°', ring(D, 7, 7, axis=ax), (7, 7), ax, False))
def add(t, D, r, c, p=False, ax=None):
    x = ring(D, r, c, p, ax); panels.append((t, f'diameter {D}, {len(x)} of {full(D)} pixels', x, (r, c), ax, p))
add('Random center, at edge', 9, 11, 1); add('In corner, gradient', 13, 1, 14, ax=225)
panels.append(('Single pixel event', 'random pixel and intensity', {(4, 10): 0.55}, None, None, False))
add('Prototype', 7, 7, 7, True); add('Prototype', 13, 7, 7, True); add('Prototype, gradient', 9, 7, 7, True, 45)
W = N*CELL; cols = 6; w = LEFT + cols*(W + GAP); h = TOP + 3*(W + 76) - 6
s = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" font-family="Helvetica, Arial, sans-serif">',
     f'<rect width="{w}" height="{h}" fill="#ffffff"/>',
     f'<text x="{LEFT}" y="30" font-size="20" font-weight="bold" fill="#1a1a1a">Muons on the 16 × 16 board</text>',
     f'<text x="{LEFT}" y="50" font-size="13" fill="#444">Top: fixed intensity. Middle: gradient from zero to full intensity, arrow shows the axis. Bottom: other cases. + is the center pixel</text>']
for i, (t, sub, px, ctr, ax, proto) in enumerate(panels):
    x0 = LEFT + (i % cols)*(W + GAP); y0 = TOP + (i//cols)*(W + 76)
    s.append(f'<text x="{x0}" y="{y0-22}" font-size="13" font-weight="bold" fill="#1a1a1a">{t}</text><text x="{x0}" y="{y0-7}" font-size="11" fill="#555">{sub}</text>')
    s.append(f'<rect x="{x0}" y="{y0}" width="{W}" height="{W}" fill="#0f1420"/>')
    for r in range(N):
        s.append(f'<text x="{x0-5}" y="{y0+r*CELL+10}" font-size="8" text-anchor="end" fill="#666">{chr(65+r)}</text>')
        if r % 5 == 0 or r == 15: s.append(f'<text x="{x0+r*CELL+CELL/2}" y="{y0+W+11}" font-size="8" text-anchor="middle" fill="#666">{r+1}</text>')
        for c in range(N):
            cx, cy = x0 + (c+.5)*CELL, y0 + (r+.5)*CELL
            if (r, c) in px: s.append(f'<rect x="{cx-5.7}" y="{cy-5.7}" width="11.4" height="11.4" rx="2" fill="{color(px[(r,c)])}"/>')
            elif fitted(r, c, proto): s.append(f'<circle cx="{cx}" cy="{cy}" r="1.3" fill="#46506a"/>')
    if ctr:
        cx, cy = x0 + (ctr[1]+.5)*CELL, y0 + (ctr[0]+.5)*CELL
        s.append(f'<path d="M{cx-3.5} {cy}h7M{cx} {cy-3.5}v7" stroke="#ff8a3d" stroke-width="1.6"/>')
    if ax is not None and ctr == (7, 7) and not proto:
        a = math.radians(ax); L = 7.6*CELL
        cx, cy = x0 + 7.5*CELL, y0 + 7.5*CELL; ex, ey = cx + L*math.cos(a)*.98, cy - L*math.sin(a)*.98
        sx, sy = ex - 13*math.cos(a), ey + 13*math.sin(a)
        p = [(ex, ey)] + [(ex - 6*math.cos(a + k), ey + 6*math.sin(a + k)) for k in (.5, -.5)]
        s.append(f'<path d="M{sx:.1f} {sy:.1f}L{ex:.1f} {ey:.1f}" stroke="#ff8a3d" stroke-width="1.6"/><polygon points="{" ".join(f"{q[0]:.1f},{q[1]:.1f}" for q in p)}" fill="#ff8a3d"/>')
s.append('</svg>'); open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'muon_images.svg'), 'w').write('\n'.join(s))
