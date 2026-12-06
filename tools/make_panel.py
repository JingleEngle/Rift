"""Generate res/Rift.svg: panel art plus every label as outlined, stroked
text (Rack's SVG renderer can't draw <text>, so glyphs become paths).

JingleEngle branding (copper frame, JINGLEENGLE wordmark, HP badge) with
Rift's own ornament: a stepped rift cross-section beside the title and
terraced header corners; white text with a dark outline.

Geometry here must match src/Rift.cpp (positions of knobs/jacks).
Usage: python3 tools/make_panel.py [repo_root]
Needs: pip install fonttools
"""
import os
import re
import sys
from fontTools.ttLib import TTFont
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen

ROOT = sys.argv[1] if len(sys.argv) > 1 else '.'
FONT = f'{ROOT}/tools/fonts/Audiowide-Regular.ttf'

# ---------------------------------------------------------------- palette
NAVY = '#08121c'      # panel / text outline
CELL = '#111f2c'
COPPER = '#c18c57'
ORANGE = '#efb075'
TEAL = '#64dfe2'
DKTEAL = '#53908d'
LAV = '#c3b0e7'
WHITE = '#ffffff'
STEEL = '#b1c7d3'
TIER = [TEAL, ORANGE, LAV]          # deep, mid, shallow
# THEME=light: light steel panel like Fractolian's control area, so the dark
# outline on the white text reads clearly. THEME=dark: navy panel.
# THEME=photo (default): no panel fill; res/background.jpg is drawn behind the
# SVG by the module, and cells have no fill so the photo shows
# through untouched (the panel is the transparent layout).
THEME = os.environ.get('THEME', 'photo')
PANEL = {'light': '#d6e2e8', 'dark': NAVY}.get(THEME)          # None = transparent
CELLFILL = {'light': '#e6eef2', 'dark': CELL}.get(THEME, NAVY)
CELL_OPACITY = 0.0 if THEME == 'photo' else 1.0   # photo: cells are outlines only
STRIP_STROKE = DKTEAL

# ---------------------------------------------------------------- geometry
W, H = 208.28, 128.5                # 41 HP
S = 60.96                           # Plateau | bends split (12 HP)
HEADER_H = 11.6
LABEL_EM = 8 * 25.4 / 75            # 8 px label (em size in mm)

# Plateau section, arranged like Plateau's own panel, top to bottom:
#   DRY | WET  /  IN LO | IN HI  /  SIZE DIFFUSION DECAY  /  VERB LO | VERB HI  /  SPEED SHAPE DEPTH
# Pair rows use wide, short cells (knob, then attenuverter and jack beside it);
# triple rows use tall cells (knob over attenuverter and jack).
PAIR_H, TRIPLE_H, ROW_GAP, PL_Y0 = 14.2, 21.6, 0.4, 24.4
PL_ROWS = [('pair', [0, 1]), ('pair', [3, 4]), ('triple', [2, 5, 8]), ('pair', [6, 7]), ('triple', [9, 10, 11])]

def plateau_cell(i):
    """Geometry for Plateau control i (index into CELLS / C++ kCells)."""
    y = PL_Y0
    for kind, ids in PL_ROWS:
        h = PAIR_H if kind == 'pair' else TRIPLE_H
        if i in ids:
            c = ids.index(i)
            if kind == 'pair':
                x0 = 1.4 + c * (29.08 + 0.0)
                w = 28.6
                cx, cy = x0 + w / 2, y + 7.2
                return dict(kind=kind, rect=(x0, y, w, h), knob=(cx - 7.6, cy + 1.4),
                            atten=(cx + 2.6, cy + 1.4), jack=(cx + 10.2, cy + 1.4), label=(cx, cy - 4.6))
            cx = 10.16 + 20.32 * c
            ky = y + 8.0
            return dict(kind=kind, rect=(cx - 9.6, y, 19.2, h), knob=(cx, ky),
                        atten=(cx - 5.2, ky + 9.4), jack=(cx + 5.0, ky + 9.4), label=(cx, ky - 5.7))
        y += h + ROW_GAP
    raise IndexError(i)

def cell_knob(i): return plateau_cell(i)['knob']
IO_Y = 18.8
BY = 120.4                          # bottom button row
BEND_COLW, BEND_X0, BEND_Y0, BEND_ROWH = 16.0, S + 1.66, 12.2, 27.8
def bend_pos(r):
    return (BEND_X0 + BEND_COLW * (0.5 + r % 9), BEND_Y0 + BEND_ROWH * (r // 9) + 11.0)
def tier(r): return 0 if r < 5 else (1 if r < 17 else 2)

CELLS = ['DRY', 'WET', 'SIZE', 'IN LO CUT', 'IN HI CUT', 'DIFFUSION',
         'VERB LO CUT', 'VERB HI CUT', 'DECAY', 'SPEED', 'SHAPE', 'DEPTH']

# ---------------------------------------------------------------- text → paths
_font = TTFont(FONT)
_gs = _font.getGlyphSet()
_cmap = _font.getBestCmap()
_upm = _font['head'].unitsPerEm
_hmtx = _font['hmtx']

def text_width(s, em):
    return sum(_hmtx[_cmap[ord(c)]][0] for c in s) * em / _upm

def text_path(s, x, y, em, anchor='middle'):
    """Path data for string s, baseline at y, em size in mm."""
    w = text_width(s, em)
    x0 = x - w / 2 if anchor == 'middle' else (x - w if anchor == 'end' else x)
    k = em / _upm
    pen = SVGPathPen(_gs, ntos=lambda v: ("%.2f" % v).rstrip("0").rstrip("."))
    cx = x0
    for c in s:
        g = _cmap[ord(c)]
        _gs[g].draw(TransformPen(pen, (k, 0, 0, -k, cx, y)))
        cx += _hmtx[g][0] * k
    return pen.getCommands()

def stroked(s, x, y, em=LABEL_EM, fill=WHITE, stroke=NAVY, sw=None, anchor='middle'):
    d = text_path(s, x, y, em, anchor)
    sw = sw if sw is not None else em * 0.2
    # stroke first, fill on top (nanosvg has no paint-order)
    return (f'<path d="{d}" fill="{stroke}" stroke="{stroke}" stroke-width="{sw:.3f}" stroke-linejoin="round"/>'
            f'<path d="{d}" fill="{fill}"/>')

def label(s, x, y, **kw): return stroked(s, x, y, **kw)

# ---------------------------------------------------------------- ornaments
def diamond(x, y, r=0.9, fill=COPPER):
    return f'<path d="M{x-r:.2f},{y:.2f} L{x:.2f},{y-r:.2f} L{x+r:.2f},{y:.2f} L{x:.2f},{y+r:.2f} Z" fill="{fill}"/>'

def rift_mark(cx, cy, half=8.0):
    """Rift's own ornament: a stepped cross-section of a rift, three
    terraces down to a narrow floor, with a teal strata line following the
    walls and a copper drop marking the deepest point. Centred on (cx, cy)."""
    v = 0.78   # vertical scale: keeps the mark clear of the header frame
    steps = [(-half, -2.1*v), (-4.8, -2.1*v), (-4.8, -0.7*v), (-3.0, -0.7*v), (-3.0, 0.7*v),
             (-1.3, 0.7*v), (-1.3, 2.1*v)]
    pts = steps + [(-x, y) for x, y in reversed(steps)]
    d = 'M' + ' L'.join(f'{cx + x:.2f},{cy + y:.2f}' for x, y in pts)
    o = [f'<path d="{d}" fill="none" stroke="{NAVY}" stroke-width="1.05" stroke-linejoin="miter" stroke-linecap="square"/>',
         f'<path d="{d}" fill="none" stroke="{COPPER}" stroke-width="0.55" stroke-linejoin="miter" stroke-linecap="square"/>']
    # strata: two teal ground layers under the surface on each side
    for sgn in (-1, 1):
        for k, dy in enumerate((-1.2*v, -0.3*v)):
            xa, xb = cx + sgn * (half - 0.4), cx + sgn * (5.6 + 0.6 * k)
            o.append(f'<line x1="{xa:.2f}" y1="{cy+dy:.2f}" x2="{xb:.2f}" y2="{cy+dy:.2f}" stroke="{DKTEAL}" stroke-width="0.3" stroke-linecap="round"/>')
    # drop at the floor
    o.append(f'<path d="M{cx:.2f},{cy+2.1*v+0.45:.2f} L{cx+0.5:.2f},{cy+2.1*v+1.0:.2f} L{cx:.2f},{cy+2.1*v+1.55:.2f} L{cx-0.5:.2f},{cy+2.1*v+1.0:.2f} Z" fill="{COPPER}" stroke="{NAVY}" stroke-width="0.2"/>')
    return ''.join(o)

import math

def rays(x, y, r0, r1, angles, color=COPPER, sw=0.35):
    """Tick rays around a knob; angle 0 = straight up, clockwise."""
    o = []
    for a in angles:
        t = math.radians(a)
        sx, sy = math.sin(t), -math.cos(t)
        o.append(f'<line x1="{x + sx*r0:.2f}" y1="{y + sy*r0:.2f}" x2="{x + sx*r1:.2f}" y2="{y + sy*r1:.2f}" '
                 f'stroke="{color}" stroke-width="{sw}" stroke-linecap="round"/>')
    return ''.join(o)

def wings(x, y, r, color=COPPER):
    """Fractolian-style swept wing lines either side of a big knob."""
    o = []
    for s in (-1, 1):
        for k, dy in enumerate((-1.6, 0.0, 1.6)):
            x0 = x + s * (r + 0.9)
            x1 = x0 + s * (1.4 - 0.35 * k)
            o.append(f'<line x1="{x0:.2f}" y1="{y+dy:.2f}" x2="{x1:.2f}" y2="{y+dy:.2f}" stroke="{color}" stroke-width="0.3" stroke-linecap="round"/>')
    return ''.join(o)

def connector(x0, x1, y, color=COPPER):
    """'- ◆ -' link between an attenuverter and its jack."""
    m = (x0 + x1) / 2
    return (f'<line x1="{x0:.2f}" y1="{y:.2f}" x2="{x1:.2f}" y2="{y:.2f}" stroke="{color}" stroke-width="0.25" stroke-dasharray="0.5 0.5"/>'
            + diamond(m, y, 0.55))

def cell(x0, y0, w, h, stroke, fill, cut=1.6, sw=0.35, top_bracket=True):
    """Cell with chamfered top-left and bottom-right corners, corner brackets,
    and a diamond on the bottom edge."""
    x1, y1 = x0 + w, y0 + h
    d = (f'M{x0+cut:.2f},{y0:.2f} L{x1:.2f},{y0:.2f} L{x1:.2f},{y1-cut:.2f} L{x1-cut:.2f},{y1:.2f} '
         f'L{x0:.2f},{y1:.2f} L{x0:.2f},{y0+cut:.2f} Z')
    o = [f'<path d="{d}" fill="{fill}" fill-opacity="{CELL_OPACITY}" stroke="{stroke}" stroke-width="{sw}" stroke-linejoin="round"/>']
    b = 1.6   # brackets on the square corners
    if top_bracket:
        o.append(f'<path d="M{x1-b-0.6:.2f},{y0+0.6:.2f} L{x1-0.6:.2f},{y0+0.6:.2f} L{x1-0.6:.2f},{y0+b+0.6:.2f}" fill="none" stroke="{COPPER}" stroke-width="0.3"/>')
    o.append(f'<path d="M{x0+0.6:.2f},{y1-b-0.6:.2f} L{x0+0.6:.2f},{y1-0.6:.2f} L{x0+b+0.6:.2f},{y1-0.6:.2f}" fill="none" stroke="{COPPER}" stroke-width="0.3"/>')
    o.append(diamond(x0 + w / 2, y1, 0.6, stroke))
    return ''.join(o)

def frame():
    o = []
    # outer copper frame
    o.append(f'<rect x="0.45" y="0.45" width="{W-0.9:.2f}" height="{H-0.9:.2f}" fill="none" stroke="{COPPER}" stroke-width="0.9"/>')
    # header inner frame with terraced (stepped) corners, echoing the rift mark
    def terraced(inset, color, sw, bottom, st=1.1):
        x0, x1, y0 = inset, W - inset, inset
        d = (f'M{x0:.2f},{bottom:.2f} L{x0:.2f},{y0+2*st:.2f} L{x0+st:.2f},{y0+2*st:.2f} L{x0+st:.2f},{y0+st:.2f} '
             f'L{x0+2*st:.2f},{y0+st:.2f} L{x0+2*st:.2f},{y0:.2f} L{x1-2*st:.2f},{y0:.2f} L{x1-2*st:.2f},{y0+st:.2f} '
             f'L{x1-st:.2f},{y0+st:.2f} L{x1-st:.2f},{y0+2*st:.2f} L{x1:.2f},{y0+2*st:.2f} L{x1:.2f},{bottom:.2f}')
        return f'<path d="{d}" fill="none" stroke="{color}" stroke-width="{sw}" stroke-linejoin="miter"/>'
    o.append(terraced(1.5, COPPER, 0.4, HEADER_H - 1.0))
    o.append(terraced(2.4, DKTEAL, 0.3, HEADER_H - 1.6, st=0.9))
    # header base line
    o.append(f'<rect x="0.9" y="{HEADER_H:.2f}" width="{W-1.8:.2f}" height="0.45" fill="{COPPER}"/>')
    o.append(f'<rect x="3" y="{HEADER_H+0.8:.2f}" width="{W-6:.2f}" height="0.2" fill="{DKTEAL}"/>')
    # little corner diamonds on the top edge
    for x in (12.5, W - 12.5):
        o.append(diamond(x, 0.45, 0.8))
    for x in (12.5, W - 12.5):
        o.append(diamond(x, H - 0.45, 0.8))
    # copper rings around the four screws (Rack places them at these spots)
    for sx in (7.62, W - 7.62):
        for sy in (2.54, H - 2.54):
            o.append(f'<circle cx="{sx:.2f}" cy="{sy:.2f}" r="2.9" fill="none" stroke="{COPPER}" stroke-width="0.4"/>')
    # bottom chamfer echo
    o.append(f'<path d="M1.5,{H-6:.2f} L1.5,{H-4.1:.2f} L4.1,{H-1.5:.2f} L{W-4.1:.2f},{H-1.5:.2f} L{W-1.5:.2f},{H-4.1:.2f} L{W-1.5:.2f},{H-6:.2f}" fill="none" stroke="{DKTEAL}" stroke-width="0.3" stroke-linejoin="round"/>')
    # vertical divider Plateau | bends, with diamonds
    o.append(f'<rect x="{S-0.25:.2f}" y="{HEADER_H:.2f}" width="0.5" height="{H-HEADER_H-0.9:.2f}" fill="{COPPER}"/>')
    for y in (HEADER_H + 0.2, (HEADER_H + H) / 2, H - 0.9):
        o.append(diamond(S, y, 1.0))
    return ''.join(o)

def header():
    o = []
    title_em, side_em = 7.0, 4.6
    # centre the capitals between the teal frame line (2.55 mm) and the header base line
    base = (2.55 + HEADER_H) / 2 + 0.70 * title_em / 2
    cap_mid = base - 0.70 * title_em / 2         # vertical centre of the capitals
    side_base = cap_mid + 0.70 * side_em / 2     # side text shares that centre
    o.append(stroked('RIFT', W / 2, base, em=title_em, fill=WHITE, sw=1.0))
    tw = text_width('RIFT', title_em)
    gap, half = 3.2, 8.0
    o.append(rift_mark(W / 2 - tw / 2 - gap - half, cap_mid - 0.1, half))
    o.append(rift_mark(W / 2 + tw / 2 + gap + half, cap_mid - 0.1, half))
    o.append(stroked('JINGLEENGLE', 14.0, side_base, em=side_em, fill=ORANGE, sw=0.75, anchor='start'))
    o.append(stroked('41 HP', W - 14.0, side_base, em=side_em, fill=STEEL, sw=0.75, anchor='end'))
    return ''.join(o)

# ---------------------------------------------------------------- sections
def plateau_section():
    o = []
    # I/O strip
    o.append(cell(1.4, 12.5, S - 2.8, 10.6, DKTEAL, CELLFILL))
    o.append(rays(26.2, IO_Y, 4.6, 5.6, (-135, -90, 90, 135)))
    o.append(connector(29.8, 31.3, IO_Y))
    o.append(label('IN', 10.6, IO_Y - 4.1))
    o.append(label('PRE-DLY', 30.8, IO_Y - 4.1))
    o.append(label('OUT', 50.3, IO_Y - 4.1))
    # control cells
    for i, name in enumerate(CELLS):
        g = plateau_cell(i)
        o.append(cell(*g['rect'], DKTEAL, CELLFILL))
        kx, ky = g['knob']
        if g['kind'] == 'triple':
            o.append(rays(kx, ky, 5.7, 6.9, (-135, -90, 90, 135)))
            o.append(connector(kx - 2.0, kx + 0.8, ky + 9.4))
        else:
            o.append(rays(kx, ky, 5.7, 6.9, (-135, 135)))
        o.append(label(name, *g['label']))
    # bottom row
    o.append(cell(1.4, BY - 8.2, S - 2.8, 12.2, DKTEAL, CELLFILL))
    for x, t in [(13.8, 'HOLD'), (32.6, 'CLEAR'), (45.3, 'TUNED'), (55.6, 'DIFF')]:
        o.append(label(t, x, BY - 5.6))
    return ''.join(o)

def bend_section(order, labels):
    o = []
    for r in range(36):
        x, y = bend_pos(r)
        top = y - 11.0
        col = TIER[tier(r)] if r < 33 else COPPER
        o.append(cell(x - 7.5, top + 0.3, 15.0, BEND_ROWH - 0.8, col, CELLFILL, cut=1.3, top_bracket=False))
        o.append(f'<rect x="{x-5.0:.2f}" y="{top+0.3:.2f}" width="10.0" height="0.7" fill="{col}"/>')
        if r < 33:
            t = tier(r)
            kr = [6.35, 5.0, 4.0][t]
            if t == 0:
                o.append(rays(x, y, kr + 0.6, kr + 1.4, (-135, 135)))
                o.append(rays(x, y, kr + 0.6, kr + 1.1, (-112.5, 112.5)))
            else:
                o.append(rays(x, y, kr + 0.7, kr + 1.6, (-135, -90, 90, 135)))
            o.append(diamond(x - 0.2, y + 11.0, 0.45))
    for row in range(1, 4):
        yy = BEND_Y0 + BEND_ROWH * row - 0.1
        for c in range(10):
            o.append(diamond(BEND_X0 + BEND_COLW * c, yy, 0.55))
    for r, bid in enumerate(order):
        x, y = bend_pos(r)
        o.append(label(labels[bid], x, y - 7.4))
    # utility cells
    x, y = bend_pos(33); o.append(label('AMOUNT', x, y - 7.4)); o.append(label('CV', x - 4.3, y + 12.2))
    x, y = bend_pos(34); o.append(label('STOCK', x, y - 7.4)); o.append(label('RANDOM', x, y + 13.0 - 5.4))
    x, y = bend_pos(35); o.append(label('SLEW', x, y - 7.4)); o.append(label('GUARD', x, y + 13.0 - 3.6))
    return ''.join(o)

def build(root=ROOT):
    order = [int(v) for v in re.search(r'kImpactOrder\[\d+\] = \{([^}]*)\}',
             open(f'{root}/src/RiftRank.hpp').read()).group(1).split(',')]
    labels = re.findall(r'\{"[^"]+",\s*"([^"]+)",\s*(?:OCT|LIN|DEG|LOGHZ)',
                        open(f'{root}/src/dsp/RiftBends.hpp').read())
    bg = f'<rect width="{W}" height="{H}" fill="{PANEL}"/>' if PANEL else ''
    body = (bg
            + frame() + header() + plateau_section() + bend_section(order, labels))
    svg = (f'<?xml version="1.0" encoding="UTF-8"?>\n'
           f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}mm" height="{H}mm" viewBox="0 0 {W} {H}">\n'
           f'{body}\n</svg>\n')
    open(f'{root}/res/Rift.svg', 'w').write(svg)
    return order, labels

if __name__ == '__main__':
    build()
    print('wrote res/Rift.svg')
