"""Layout preview: the generated panel with Rack-like components drawn on top.
Usage: python3 tools/preview.py [root] [out.svg]   (NOBG=1: components only, transparent)"""
import os, sys
sys.path.insert(0, os.path.dirname(__file__))
import make_panel as P
root = sys.argv[1] if len(sys.argv) > 1 else '.'
out = sys.argv[2] if len(sys.argv) > 2 else 'preview.svg'
P.build(root)
panel = open(f'{root}/res/Rift.svg').read()
els = []
def knob(x, y, r): els.append(f'<circle cx="{x:.2f}" cy="{y:.2f}" r="{r}" fill="#2a2a2a" stroke="#555" stroke-width="0.3"/><line x1="{x:.2f}" y1="{y:.2f}" x2="{x:.2f}" y2="{y-r*0.8:.2f}" stroke="#ddd" stroke-width="0.5"/>')
def jack(x, y): els.append(f'<circle cx="{x:.2f}" cy="{y:.2f}" r="3.9" fill="#333" stroke="#999" stroke-width="0.4"/><circle cx="{x:.2f}" cy="{y:.2f}" r="1.6" fill="#000"/>')
def btn(x, y, c='#eee'): els.append(f'<circle cx="{x:.2f}" cy="{y:.2f}" r="3" fill="#444" stroke="#888" stroke-width="0.3"/><circle cx="{x:.2f}" cy="{y:.2f}" r="1.6" fill="{c}" fill-opacity="0.6"/>')
for x in (6.2, 15.0, 35.4, 45.9, 54.7): jack(x, P.IO_Y)
knob(26.2, P.IO_Y, 4.0)
for i in range(12):
    x, y = P.cell_knob(i); knob(x, y, 5.0); knob(x - 5.2, y + 9.4, 3.0); jack(x + 5.0, y + 9.4)
by = P.BY
btn(5.6, by); jack(14.0, by); btn(22.0, by, '#fd0'); btn(29.8, by); jack(37.8, by); btn(46.0, by, '#0f0'); btn(56.0, by, '#0f0')
for r in range(33):
    x, y = P.bend_pos(r); t = P.tier(r)
    knob(x, y, [6.3, 5.0, 4.0][t]); knob(x - 4.3, y + 11, 3.0); jack(x + 3.9, y + 11)
x, y = P.bend_pos(33); knob(x, y, 5.0); jack(x + 3.9, y + 11)
x, y = P.bend_pos(34); btn(x, y - 1, '#f33'); btn(x, y + 13, '#39f')
x, y = P.bend_pos(35); knob(x, y - 1, 5.0); els.append(f'<circle cx="{x}" cy="{y+13}" r="1.5" fill="#600"/>')
for x in (5.08, P.W - 10.16):
    for y in (2.54, P.H - 2.54): els.append(f'<circle cx="{x+2.54:.2f}" cy="{y:.2f}" r="2.2" fill="#444" stroke="#999" stroke-width="0.3"/>')
if os.environ.get('NOBG'):
    import re
    panel = re.sub(r'(<svg[^>]*>).*</svg>', r'\1</svg>', panel, flags=re.S)
open(out, 'w').write(panel.replace('</svg>', '\n'.join(els) + '\n</svg>'))
