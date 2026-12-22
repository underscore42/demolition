#!/usr/bin/env python3
"""DEMOLITION! game data -> src/dm_data.c / src/dm_data.h

  monsters: BRUTUS, SCALEY, HOWLER, 15 frames each (48 x 56), polygon pre-renders. Only the
            monster you pick is used, so its frames are copied into a double buffer as they
            change; all three live in ROM.
  people:   hand-drawn 8 x 16, palettes for shirts and skin; window folk show their top half
  vehicles: jeep, tank, helicopter (polygon, side view)
  city:     building tiles, distant skyline, street, the bay and the bridge for level 9
  levels:   ten, small town to dense downtown
All art original."""
import os, sys, math, random
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mkmonster_dry as D
import mkmech_dry as M
from mkmech_dry import Part
from font5 import FONT5

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
SRC = os.path.join(ROOT, 'src')
STREET_ROW = 17           # map row of the street top; monsters' feet stand on y = 136

def ngpc(rgb):
    r, g, b = rgb
    return (b >> 4) << 8 | (g >> 4) << 4 | (r >> 4)
def words(t):
    out = []
    for y in range(8):
        v = 0
        for x in range(8): v = (v << 2) | int(t[y * 8 + x])
        out.append(v)
    return out
class TileSet:
    def __init__(self, blank=False):
        self.tiles = []; self.ids = {}
        if blank: self.add(tuple([0] * 64))
    def add(self, t):
        if t not in self.ids: self.ids[t] = len(self.tiles); self.tiles.append(t)
        return self.ids[t]
    def cut(self, idx, keep_empty=False):
        h, w = idx.shape; out = []
        for r in range(h // 8):
            for c in range(w // 8):
                t = idx[r * 8:(r + 1) * 8, c * 8:(c + 1) * 8]
                if not t.any() and not keep_empty: out.append(0xFFFF)
                else: out.append(self.add(tuple(int(v) for v in t.flatten())))
        return out
def arr(name, tiles):
    L = ['const u16 %s[%d][8] = {' % (name, max(1, len(tiles)))]
    for t in tiles: L.append('  {%s},' % ','.join('0x%04X' % w for w in words(t)))
    L.append('};'); return L
def tile(rows): return tuple(int(c) for r in rows for c in r)

# ------------------------------------------------------------------ monsters
P = D.POSES; P2 = D.POSES2
def pose(name):
    for n, p in P + P2:
        if n == name: return dict(p)
FRAMES = [('STAND', pose('STAND')), ('WALK_A', pose('WALK A')), ('WALK_B', pose('WALK B')), ('PUNCH', pose('PUNCH')),
          ('CLIMB_A', pose('CLIMB')), ('CLIMB_B', dict(pose('CLIMB'), rupper=40, rfore=60, lupper=70, lfore=80, fthigh=-90, bthigh=-30, bshin=-120, fshin=-60)),
          ('ROAR', pose('ROAR')), ('GRAB', pose('GRAB')), ('HOLD', pose('HOLD')), ('PUNCH_UP', pose('PUNCH UP')),
          ('JUMP', dict(fthigh=-30, fshin=-140, bthigh=-60, bshin=-150, hy=2.0, rupper=-150, lupper=-40)),
          ('HURT', dict(lean=-20, rupper=150, rfore=160, lupper=120, lfore=150))]
SHRINK = (0.75, 0.5, 0.3)

def render_scaled(kind, p, s):
    parts = [Part(q.name, [(v * s, c) for v, c in q.faces]) for q in D.monster(kind, p)]
    return M.render(parts, D.FW, D.FH, D.HX, int(round(D.HY * s)))

# the person each monster turns back into: a sheepish survivor in shorts (8 x 16)
SURVIVOR = [
    ["..333...", "..311...", "..111...", "...1....", "..111...", ".11111..", "1.111.1.", "1.111.1.",
     "..111...", "..222...", "..2.2...", "..1.1...", "..1.1...", "..1..1..", ".11..11.", "........"],
    ["..333...", "..311...", "..111...", "...1....", "..111...", ".1111...", ".1111...", "..111.1.",
     "..111...", "..222...", "...22...", "...11...", "...1.1..", "...1.1..", "..11.11.", "........"],
]
SURV_PALS = [{1: (236, 196, 160), 2: (200, 60, 60), 3: (90, 56, 30)},      # Brutus: brown hair, red shorts
             {1: (200, 150, 110), 2: (70, 160, 80), 3: (230, 210, 90)},     # Scaley: blond, green shorts
             {1: (150, 104, 76), 2: (90, 100, 200), 3: (30, 30, 34)}]       # Howler: black hair, blue shorts

def grid(rows):
    a = np.zeros((len(rows), 8), np.uint8)
    for y, r in enumerate(rows):
        for x, c in enumerate(r[:8]):
            if c != '.': a[y, x] = int(c)
    return a

def bbox(idx):
    ys, xs = np.nonzero(idx)
    return int(xs.min()), int(ys.min()), int(xs.max()), int(ys.max())

# ------------------------------------------------------------------ city tiles
def bld_tiles():
    T = {}
    for k, nm in ((0, 'PLAIN'), (1, 'WINDOW'), (2, 'CRACKED'), (3, 'HOLE'), (4, 'RUBBLE')):
        T[nm] = tuple(int(v) for v in D.floor_tile(k).flatten())
    roof = np.full((8, 8), 1, np.uint8); roof[:3, :] = 0; roof[3, :] = 2; roof[7, :] = 2
    T['ROOF'] = tuple(int(v) for v in roof.flatten())
    # the bridge: a red girder tower piece, the deck, cable pieces are drawn per level
    gird = np.full((8, 8), 1, np.uint8); gird[:, 0] = 2; gird[:, 7] = 2
    for i in range(8): gird[i, i] = 3; gird[i, 7 - i] = 3
    T['GIRDER'] = tuple(int(v) for v in gird.flatten())
    deck = np.full((8, 8), 1, np.uint8); deck[0, :] = 2; deck[5:, :] = 2; deck[6, ::3] = 3
    T['DECK'] = tuple(int(v) for v in deck.flatten())
    return T

def street_tiles():
    road = np.full((8, 8), 1, np.uint8); road[0, :] = 2
    lane = road.copy(); lane[4, 1:5] = 3
    walk = np.full((8, 8), 2, np.uint8); walk[0, :] = 3; walk[:, 0] = 3
    water = np.full((8, 8), 1, np.uint8); water[2, 1:4] = 2; water[5, 4:7] = 2; water[0, :] = 3
    return [tuple(int(v) for v in t.flatten()) for t in (road, lane, walk, water)]

def skyline_image(seed, dense):
    """distant buildings: one shade of silhouette with a few lit windows (colour 2), plus hills"""
    r = random.Random(seed)
    a = np.zeros((152, 160), np.uint8)
    x = 0
    while x < 160:
        w = r.randint(8, 18) if dense else r.randint(10, 26)
        h = r.randint(36, 80) if dense else r.randint(14, 40)
        a[136 - h:136, x:x + w] = 1
        for _ in range(w * h // 60):
            wx, wy = x + r.randrange(max(1, w - 2)) + 1, 136 - h + 3 + r.randrange(max(1, h - 4))
            a[wy, min(159, wx)] = 2
        x += w + r.randint(0, 3)
    if not dense:
        for xx in range(160):
            hh = int(18 + 8 * math.sin(xx / 17.0) + 5 * math.sin(xx / 7.0))
            a[136 - hh:136, xx] = np.where(a[136 - hh:136, xx] == 0, 3, a[136 - hh:136, xx])
    for _ in range(18):                                     # a few stars (only show at night, colour 2)
        a[r.randrange(8, 60), r.randrange(160)] = 2 if a[0, 0] == 0 else 0
    return a

def bridge_cables():
    """cables on plane 2 for level 9: towers at columns 5-6 and 13-14, deck at row 11"""
    a = np.zeros((152, 160), np.uint8)
    img = Image.fromarray(a); d = ImageDraw.Draw(img)
    for tx in (44, 108):
        for side in (-1, 1):
            for k in range(5):
                x1 = tx + side * (10 + k * 10)
                d.line([(tx, 26 + k * 2), (x1, 88)], fill=2)
    # the main catenary between and beyond the towers
    pts = [(x, 26 + 0.0045 * (x - 76) ** 2 * (1 if 44 <= x <= 108 else 0) + (0 if 44 <= x <= 108 else abs(x - (44 if x < 44 else 108)) * 1.4)) for x in range(0, 160)]
    d.line(pts, fill=3)
    return np.array(img)

# ------------------------------------------------------------------ the ten levels
# buildings: (column, width, floors). tod: 0 day, 1 dusk, 2 night. foes: soldiers/min, jeep, tank, chopper
LEVELS = [
    ('MAPLE FALLS', 'SMALL TOWN', [(3, 3, 5), (11, 4, 6)], 0, (4, 0, 0, 0), 0),
    ('CEDAR GROVE', 'TOWN', [(1, 3, 6), (7, 4, 5), (14, 3, 7)], 0, (6, 1, 0, 0), 0),
    ('RIVERTON', 'SUBURBS', [(1, 4, 6), (8, 3, 8), (14, 4, 6)], 1, (8, 1, 0, 1), 0),
    ('PORT LYALL', 'HARBOUR', [(0, 3, 7), (5, 4, 8), (12, 3, 9), (16, 3, 6)], 0, (8, 2, 0, 1), 0),
    ('KINGS CROSS', 'DOWNTOWN', [(0, 3, 8), (5, 3, 9), (10, 4, 8), (16, 3, 10)], 2, (10, 1, 1, 1), 0),
    ('IRONSIDE', 'INDUSTRIAL', [(1, 4, 7), (7, 3, 10), (12, 4, 9)], 1, (10, 2, 1, 1), 0),
    ('MIDTOWN', 'CITY', [(0, 3, 10), (4, 3, 11), (9, 3, 9), (14, 4, 11)], 0, (12, 1, 1, 2), 0),
    ('NORTH SHORE', 'CITY', [(0, 3, 11), (4, 3, 9), (8, 3, 12), (12, 3, 10), (16, 3, 11)], 2, (12, 2, 1, 2), 0),
    ('THE BAY', 'THE BIG RED BRIDGE', [(5, 2, 14), (13, 2, 14)], 1, (10, 0, 0, 2), 1),
    ('METROPOLIS', 'DENSE DOWNTOWN', [(0, 3, 12), (4, 3, 13), (8, 3, 12), (12, 3, 13), (16, 3, 12)], 2, (14, 2, 2, 2), 0),
]
TOD = [  # sky, skyline shade, skyline lights, hills ; window glass
    dict(sky=(110, 170, 230), sil=(130, 160, 200), lit=(150, 180, 220), hill=(110, 150, 110), glass=(60, 80, 120)),
    dict(sky=(230, 140, 90), sil=(120, 80, 100), lit=(250, 200, 120), hill=(110, 80, 80), glass=(80, 60, 70)),
    dict(sky=(14, 18, 40), sil=(34, 38, 70), lit=(250, 220, 120), hill=(20, 30, 30), glass=(250, 220, 120)),
]

FONT_CHARS = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ/ :.+-'!<>"
def glyph(ch):
    g = FONT5[ch]; t = [[2] * 8 for _ in range(8)]
    w = len(g[0]) if g else 0; x0 = (8 - w) // 2
    for y, row in enumerate(g):
        for x, c in enumerate(row):
            if c == '#': t[y][x0 + x] = 1
    return tuple(v for r in t for v in r)

def fx_tiles():
    return [
        tile(['00000000', '00000000', '00000000', '00011000', '00011000', '00000000', '00000000', '00000000']),   # 0 bullet
        tile(['00000000', '00000000', '00111100', '01333310', '01333310', '00111100', '00000000', '00000000']),   # 1 shell
        tile(['00000000', '00011000', '00122100', '01233210', '01233210', '00122100', '00011000', '00000000']),   # 2 boom 0
        tile(['10000001', '01000010', '00200200', '00033000', '00033000', '00200200', '01000010', '10000001']),   # 3 boom 1
        tile(['00011000', '00122100', '01233210', '12333321', '12333321', '01233210', '00122100', '00011000']),   # 4 big
        tile(['00000000', '00111000', '01111110', '11111111', '11111111', '01111110', '00011100', '00000000']),   # 5 dust
        tile(['00000000', '00000000', '00010000', '00111000', '01111100', '00111000', '00000000', '00000000']),   # 6 dust small
        tile(['00000000', '00000000', '00222000', '02111200', '02111200', '00222000', '00000000', '00000000']),   # 7 debris
        tile(['00000000', '01101100', '11111110', '11111110', '01111100', '00111000', '00010000', '00000000']),   # 8 heart (ate)
    ]

def main():
    C = ['/* generated by tools/mkdemolition.py: do not edit */', '#include "ngpc.h"', '#include "dm_data.h"', '']
    Hh = ['/* generated by tools/mkdemolition.py: do not edit */', '#ifndef DM_DATA_H', '#define DM_DATA_H', '#include "ngpc.h"', '',
          '#define STREET_ROW %d' % STREET_ROW, '#define STREET_Y %d' % (STREET_ROW * 8), '#define M_W %d' % D.FW, '#define M_H %d' % D.FH, '#define M_COLS %d' % (D.FW // 8),
          '#define M_SLOTS %d' % ((D.FW // 8) * (D.FH // 8))]
    # ---- monsters
    names = list(D.BODY)
    for i, (n, _) in enumerate(FRAMES): Hh.append('#define MF_%s %d' % (n, i))
    Hh += ['#define MF_SHRINK %d   /* three: 75%%, 50%%, 30%% */' % len(FRAMES), '#define N_MF %d' % (len(FRAMES) + 3)]
    Hh.append('typedef struct { u16 slot[%d]; } MFRAME;' % ((D.FW // 8) * (D.FH // 8)))
    Hh.append('typedef struct { s8 foot, bx0, bx1, top, reach, punch_y, up_top, grab_y; } MGEOM;   /* round the hip x; y from the feet */')
    pool = 0; geo = []
    for mi, kind in enumerate(names):
        ts = TileSet(); frs = []
        imgs = [D.frame(kind, p) for _, p in FRAMES] + [render_scaled(kind, pose('STAND'), s) for s in SHRINK]
        for idx in imgs:
            s = ts.cut(idx); frs.append(s); pool = max(pool, sum(1 for v in s if v != 0xFFFF))
        C += arr('mt%d' % mi, ts.tiles)
        C.append('static const MFRAME mf%d[%d] = {%s};' % (mi, len(frs), ','.join('{{%s}}' % ','.join(str(v) for v in f) for f in frs)))
        st = imgs[0]; x0, y0, x1, y1 = bbox(st); foot = y1
        px0, py0, px1, py1 = bbox(imgs[3]); ux0, uy0, ux1, uy1 = bbox(imgs[9])
        gx0, gy0, gx1, gy1 = bbox(imgs[7])
        # punch height: the row of the punch frame's rightmost pixel
        ys, xs = np.nonzero(imgs[3]); py = int(ys[xs == xs.max()].mean())
        ys, xs = np.nonzero(imgs[7]); gy = int(ys[xs == xs.max()].mean())
        geo.append((foot - D.FH + 1, x0 - D.HX + 2, x1 - D.HX - 2, y0 - foot, px1 - D.HX, py - foot, uy0 - foot, gy - foot))
        print('%-7s %d tiles; foot row %d; geom %s' % (kind, len(ts.tiles), foot, geo[-1]))
    C.append('const MFRAME * const mon_frames[3] = {mf0,mf1,mf2};')
    C.append('const u16 (* const mon_tiles[3])[8] = {mt0,mt1,mt2};')
    C.append('const MGEOM mon_geom[3] = {%s};' % ','.join('{%d,%d,%d,%d,%d,%d,%d,%d}' % g for g in geo))
    C.append('const char * const mon_name[3] = {%s};' % ','.join('"%s"' % n for n in names))
    pal = lambda d: '{0x%04X,0x%04X,0x%04X}' % (ngpc(d[1]), ngpc(d[2]), ngpc(d[3]))
    C.append('const u16 mon_pal[3][3] = {%s};' % ','.join(pal(D.PALS[n]) for n in names))
    C.append('const u16 surv_pal[3][3] = {%s};' % ','.join(pal(p) for p in SURV_PALS))
    Hh += ['#define MON_POOL %d' % pool, 'extern const MFRAME * const mon_frames[3];', 'extern const u16 (* const mon_tiles[3])[8];',
           'extern const MGEOM mon_geom[3];', 'extern const char * const mon_name[3];', 'extern const u16 mon_pal[3][3];',
           'extern const u16 surv_pal[3][3];', '']
    # ---- small sprites (static): people, survivors, vehicles
    st = TileSet(); frames = []; slots = []
    def addf(idx, name):
        s = st.cut(idx, keep_empty=False)
        Hh.append('#define SF_%s %d' % (name, len(frames)))
        frames.append((idx.shape[1] // 8, idx.shape[0] // 8, len(slots))); slots.extend(s)
    for n in ('WALK A', 'WALK B', 'PANIC', 'HELD', 'SOLDIER', 'FIRING'):
        addf(D.person(n), 'P_' + n.replace(' ', '_'))
    for k, rows in enumerate(SURVIVOR): addf(grid(rows), 'SURV%d' % k)
    VR = lambda parts, w, h: M.render(parts, w, h, w // 2, 2)
    addf(VR(D.jeep(0), 24, 16), 'JEEP0'); addf(VR(D.jeep(45), 24, 16), 'JEEP1')
    addf(VR(D.tank(0), 32, 16), 'TANK0'); addf(VR(D.tank(12), 32, 16), 'TANK1')
    addf(VR(D.chopper(0, 0), 32, 16), 'HELI0'); addf(VR(D.chopper(60, 0), 32, 16), 'HELI1'); addf(VR(D.chopper(120, 0), 32, 16), 'HELI2')
    addf(VR(D.chopper(30, -35), 32, 24), 'HELI_DOWN')
    Hh += ['typedef struct { u8 w, h; u16 first; } SFRAME;', '#define N_SF %d' % len(frames), '#define N_ST %d' % len(st.tiles),
           'extern const u16 st_tiles[][8];', 'extern const SFRAME sframes[];', 'extern const u16 sf_slots[];']
    C += arr('st_tiles', st.tiles)
    C.append('const SFRAME sframes[%d] = {%s};' % (len(frames), ','.join('{%d,%d,%d}' % f for f in frames)))
    C.append('const u16 sf_slots[%d] = {%s};' % (len(slots), ','.join(str(v) for v in slots)))
    pal = lambda d: '{0x%04X,0x%04X,0x%04X}' % (ngpc(d[1]), ngpc(d[2]), ngpc(d[3]))
    C.append('const u16 people_pal[4][3] = {%s};' % ','.join(pal(p) for p in D.PEOPLE_PALS))
    C.append('const u16 veh_pal[3] = {0x%04X,0x%04X,0x%04X};' % (ngpc(D.VEH_PAL[1]), ngpc(D.VEH_PAL[2]), ngpc(D.VEH_PAL[3])))
    Hh += ['extern const u16 people_pal[4][3];', 'extern const u16 veh_pal[3];', '']
    # ---- city tiles
    T = bld_tiles()
    order = ['PLAIN', 'WINDOW', 'CRACKED', 'HOLE', 'RUBBLE', 'ROOF', 'GIRDER', 'DECK']
    C += arr('bld_tiles', [T[n] for n in order])
    for i, n in enumerate(order): Hh.append('#define BT_%s %d' % (n, i))
    C += arr('street_tiles', street_tiles())
    Hh += ['#define N_BT %d' % len(order), '#define ST_ROAD 0', '#define ST_LANE 1', '#define ST_WALK 2', '#define ST_WATER 3',
           'extern const u16 bld_tiles[][8];', 'extern const u16 street_tiles[][8];']
    # skylines: town and city, and the bridge level's cables
    for k, (nm, dense, seed) in enumerate((('town', 0, 3), ('city', 1, 9))):
        ts = TileSet(blank=True); m = ts.cut(skyline_image(seed, dense), keep_empty=True)
        C += arr('sky%d_tiles' % k, ts.tiles)
        C.append('const u8 sky%d_map[19 * 20] = {%s};' % (k, ','.join(str(v) for v in m)))
        Hh += ['#define N_SKY%d %d' % (k, len(ts.tiles)), 'extern const u16 sky%d_tiles[][8];' % k, 'extern const u8 sky%d_map[];' % k]
        print('skyline %s: %d tiles' % (nm, len(ts.tiles)))
    ts = TileSet(blank=True); m = ts.cut(bridge_cables(), keep_empty=True)
    C += arr('cable_tiles', ts.tiles)
    C.append('const u8 cable_map[19 * 20] = {%s};' % ','.join(str(v) for v in m))
    Hh += ['#define N_CABLE %d' % len(ts.tiles), 'extern const u16 cable_tiles[][8];', 'extern const u8 cable_map[];']
    print('cables: %d tiles' % len(ts.tiles))
    # ---- levels
    Hh += ['typedef struct { u8 col, w, floors; } BLD;',
           'typedef struct { const char *name, *kind; u8 nb; const BLD *b; u8 tod, soldiers, jeeps, tanks, choppers, bridge; } LEVEL;',
           '#define N_LEVELS %d' % len(LEVELS), 'extern const LEVEL levels[];', 'extern const u16 tod_pal[3][6];']
    for i, L in enumerate(LEVELS):
        C.append('static const BLD lb%d[%d] = {%s};' % (i, len(L[2]), ','.join('{%d,%d,%d}' % b for b in L[2])))
    C.append('const LEVEL levels[%d] = {' % len(LEVELS))
    for i, (n, kind, bs, tod, foes, br) in enumerate(LEVELS):
        C.append('  {"%s","%s",%d,lb%d,%d,%d,%d,%d,%d,%d},' % (n, kind, len(bs), i, tod, foes[0], foes[1], foes[2], foes[3], br))
    C.append('};')
    C.append('const u16 tod_pal[3][6] = {%s};' % ','.join('{0x%04X,0x%04X,0x%04X,0x%04X,0x%04X,0x%04X}' % (
        ngpc(t['sky']), ngpc(t['sil']), ngpc(t['lit']), ngpc(t['hill']), ngpc(t['glass']), ngpc(tuple(v // 2 for v in t['sky']))) for t in TOD))
    # ---- ui, fx
    U = [glyph(c) for c in FONT_CHARS]; bar0 = len(U)
    for n in range(9):
        t = [[2] * 8 for _ in range(8)]
        for x in range(8):
            for y in range(2, 6): t[y][x] = 1 if x < n else 3
        U.append(tuple(v for r in t for v in r))
    blank = len(U); U.append(tuple([0] * 64)); panel = len(U); U.append(tuple([2] * 64))
    fx = fx_tiles()
    C += arr('ui_tiles', U) + arr('fx_tiles', fx)
    Hh += ['#define N_UI %d' % len(U), '#define T_BAR0 %d' % bar0, '#define T_BLANK %d' % blank, '#define T_PANEL %d' % panel,
           '#define FONT_CHARS "%s"' % FONT_CHARS, '#define N_FX %d' % len(fx),
           '#define FX_BULLET 0', '#define FX_SHELL 1', '#define FX_BOOM0 2', '#define FX_BOOM1 3', '#define FX_BIG 4',
           '#define FX_DUST 5', '#define FX_DUST2 6', '#define FX_DEBRIS 7', '#define FX_HEART 8',
           'extern const u16 ui_tiles[][8];', 'extern const u16 fx_tiles[][8];', '#endif', '']
    os.makedirs(SRC, exist_ok=True)
    open(os.path.join(SRC, 'dm_data.c'), 'w').write('\n'.join(C) + '\n')
    open(os.path.join(SRC, 'dm_data.h'), 'w').write('\n'.join(Hh))
    print('monster pool %d sprites; static sprite tiles %d; ui %d; fx %d' % (pool, len(st.tiles), len(U), len(fx)))

if __name__ == '__main__':
    main()
