#!/usr/bin/env python3
"""DEMOLITION! dry run: three original giant monsters as polygon models
(ape, lizard, werewolf), a city building with its damage states, and a mock street screen.
Same pipeline as the mech and the boxers: flat-shaded boxes on a skeleton, pre-rendered
into 2bpp sprite frames. All original."""
import os, sys, math, random
import numpy as np
from PIL import Image, ImageDraw
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mkmech_dry import box, wedge, rz, ry, rx, deg, dirv, Part
import mkmech_dry as M

DESIGN = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'design')
FW, FH = 48, 56
HX, HY = 22, 16          # hip in the frame (y up from the bottom)

# ------------------------------------------------------------------ bodies
BODY = {
    # chest (w along x, h, depth), head, arm lengths, leg lengths, hunch
    'BRUTUS':  dict(chest=(13.0, 15.0, 13.0), head=(7.5, 7.0, 7.0), upper=10.0, fore=10.5, arm=3.6,
                    thigh=6.5, shin=6.5, leg=4.0, hunch=62, snout=2.5, ears=0, tail=0, spines=0),
    'SCALEY':  dict(chest=(10.0, 14.0, 10.0), head=(9.0, 5.0, 6.0), upper=6.0, fore=6.0, arm=2.6,
                    thigh=8.0, shin=8.0, leg=4.2, hunch=78, snout=6.0, ears=0, tail=4, spines=1),
    'HOWLER':  dict(chest=(10.0, 14.0, 10.0), head=(6.0, 6.0, 5.6), upper=8.5, fore=8.5, arm=2.6,
                    thigh=9.0, shin=9.0, leg=3.2, hunch=80, snout=5.0, ears=1, tail=1, spines=0),
}

def monster(kind, p):
    b = BODY[kind]; g = lambda k, d=0.0: p.get(k, d)
    P = []
    hip = np.array([0.0, g('hy'), 0.0])
    ba = b['hunch'] + g('lean')
    up = dirv(ba); fw = dirv(ba - 90); R = rz(deg(ba - 90))
    # legs
    for z, th, sh, nm in ((-3.0, g('bthigh', -95), g('bshin', -95), 'b'), (3.0, g('fthigh', -85), g('fshin', -95), 'f')):
        a = hip + [0, 0, z]
        P.append(box(a + dirv(th) * b['thigh'] / 2, (b['thigh'], b['leg'], b['leg']), rz(deg(th)), 'hull', 'thigh' + nm))
        k = a + dirv(th) * b['thigh']
        P.append(box(k + dirv(sh) * b['shin'] / 2, (b['shin'], b['leg'] * 0.85, b['leg'] * 0.85), rz(deg(sh)), 'hull', 'shin' + nm))
        an = k + dirv(sh) * b['shin']
        P.append(box(an + np.array([1.6, -0.6, 0.0]), (5.0, 1.6, b['leg']), np.eye(3), 'hull', 'foot' + nm))
    # tail: segments trailing behind and down
    for i in range(b['tail']):
        t0 = hip + np.array([-3.0 - i * 4.0, -1.0 - i * 1.6 + g('tailup') * i, 0.0])
        s = 4.2 - i * 0.7
        P.append(box(t0, (5.0, s, s), rz(deg(-15 + i * 8 + g('tailup') * 10)), 'hull', 'tail'))
    # torso
    P.append(box(hip + up * 2.0, (b['chest'][0] * 0.7, 5.0, b['chest'][2] * 0.8), R, 'hull', 'pelvis'))
    ch = hip + up * (2.0 + b['chest'][1] * 0.55)
    P.append(box(ch, (b['chest'][0], b['chest'][1], b['chest'][2]), R, 'hull', 'chest'))
    if kind == 'BRUTUS': P.append(box(ch + fw * (b['chest'][0] / 2), (0.8, b['chest'][1] * 0.6, b['chest'][2] * 0.6), R, 'accent', 'breast'))
    if kind == 'SCALEY': P.append(box(ch + fw * (b['chest'][0] / 2), (0.8, b['chest'][1] * 0.8, b['chest'][2] * 0.5), R, 'accent', 'belly'))
    for i in range(3 * b['spines']):
        P.append(wedge(ch - fw * (b['chest'][0] / 2 + 1.0) + up * (4.0 - i * 4.0), (3.0, 2.4, 1.2), rz(deg(ba + 180)), 'accent', 'spine', taper=0.1))
    # head and snout
    hd = ch + up * (b['chest'][1] * 0.5 + b['head'][1] * 0.4) + fw * (2.0 + (4.0 if kind == 'BRUTUS' else 0.0))
    P.append(box(hd, b['head'], R, 'hull', 'head'))
    face = 'accent' if kind == 'BRUTUS' else 'hull'          # the ape's bare face and muzzle
    P.append(wedge(hd + fw * (b['head'][0] / 2 + b['snout'] / 2) - up * 1.0, (b['snout'], b['head'][1] * 0.6, b['head'][2] * 0.7),
                   rz(deg(ba - 90 + g('jaw'))), face, 'snout', taper=0.6))
    if kind == 'BRUTUS':
        P.append(box(hd + fw * (b['head'][0] / 2 - 0.2), (0.8, b['head'][1] * 0.7, b['head'][2] * 0.75), R, 'accent', 'face'))
        P.append(box(hd + up * (b['head'][1] / 2 - 0.4) + fw * 1.4, (b['head'][0] * 0.7, 1.6, b['head'][2] * 1.05), R, 'hull', 'brow'))
    P.append(box(hd + fw * (b['head'][0] / 2 - 0.5) + up * 1.2, (0.8, 1.0, b['head'][2] * 0.8), R, 'accent', 'eyes'))
    if b['ears']:
        for z in (-1.8, 1.8):
            P.append(wedge(hd + up * (b['head'][1] / 2 + 1.5) - fw * 1.0 + [0, 0, z], (3.4, 2.2, 1.2), rz(deg(ba)), 'hull', 'ear', taper=0.1))
    # arms
    sh0 = ch + up * (b['chest'][1] * 0.35)
    for z, ua, fa, nm in ((-b['chest'][2] / 2 - 1.6, g('rupper', -100), g('rfore', -70), 'r'), (b['chest'][2] / 2 + 1.6, g('lupper', -80), g('lfore', -60), 'l')):
        s0 = sh0 + [0, 0, z]
        P.append(box(s0 + dirv(ua) * b['upper'] / 2, (b['upper'], b['arm'], b['arm']), rz(deg(ua)), 'hull', 'upper' + nm))
        el = s0 + dirv(ua) * b['upper']
        P.append(box(el + dirv(fa) * b['fore'] / 2, (b['fore'], b['arm'] * 0.9, b['arm'] * 0.9), rz(deg(fa)), 'hull', 'fore' + nm))
        hn = el + dirv(fa) * b['fore']
        P.append(box(hn + dirv(fa) * 1.2, (2.8, 2.8, 2.6), rz(deg(fa)), 'hull', 'hand' + nm))
    return P

POSES = [
    ('STAND', dict()),
    ('WALK A', dict(fthigh=-60, fshin=-100, bthigh=-115, bshin=-110, hy=0.6, rupper=-120, lupper=-60)),
    ('WALK B', dict(fthigh=-110, fshin=-95, bthigh=-70, bshin=-100, hy=0.6, rupper=-60, lupper=-120)),
    ('PUNCH', dict(lean=-8, rupper=-10, rfore=-5, lupper=-110, lfore=-80, fthigh=-60, bthigh=-115)),
    ('CLIMB', dict(lean=12, rupper=70, rfore=80, lupper=40, lfore=60, fthigh=-30, fshin=-120, bthigh=-90, bshin=-60)),
    ('ROAR', dict(lean=-14, jaw=-25, rupper=60, rfore=100, lupper=100, lfore=130, tailup=1)),
]
PALS = {   # fur/scale lit, shaded, accent
    'BRUTUS': {1: (150, 98, 60), 2: (84, 52, 32), 3: (222, 186, 140)},
    'SCALEY': {1: (112, 176, 84), 2: (52, 98, 44), 3: (240, 210, 90)},
    'HOWLER': {1: (150, 156, 176), 2: (80, 84, 104), 3: (255, 220, 60)},     # yellow eyes
}

def frame(kind, pose):
    return M.render(monster(kind, pose), FW, FH, HX, HY)

def tiles_used(idx):
    return sum(1 for r in range(idx.shape[0] // 8) for c in range(idx.shape[1] // 8)
               if idx[r * 8:(r + 1) * 8, c * 8:(c + 1) * 8].any())

def colour(idx, pal, bg=(14, 14, 20)):
    a = np.zeros(idx.shape + (3,), np.uint8); a[:] = bg
    for k, c in pal.items(): a[idx == k] = c
    return a

# ------------------------------------------------------------------ buildings (tile art)
WALL = {1: (176, 150, 128), 2: (120, 98, 84), 3: (40, 46, 70)}     # stone, shadow, window glass
def floor_tile(kind):
    """one 8x8 facade tile: 0 plain, 1 window, 2 cracked window, 3 smashed hole, 4 rubble"""
    t = np.full((8, 8), 1, np.uint8)
    t[7, :] = 2; t[:, 7] = 2
    if kind in (1, 2):
        t[2:6, 2:6] = 3; t[2, 2:6] = 2
        if kind == 2: t[3, 3] = 1; t[4, 4] = 1; t[5, 2] = 2; t[2, 5] = 1
    if kind == 3:
        t[1:7, 1:7] = 0; t[1, 2] = 2; t[6, 5] = 2; t[3, 1] = 2; t[2, 6] = 2
    if kind == 4:
        t[:] = 0
        for y in range(3, 8):
            for x in range(8):
                if (x * 7 + y * 3) % 5 < 3: t[y, x] = 1 + ((x + y) % 2)
    return t

def building(floors, width, dmg):
    """floors x width tiles; dmg maps (row, col) to a tile kind"""
    a = np.zeros((floors * 8 + 8, width * 8), np.uint8)
    for c in range(width):            # a roof ledge
        a[0:8, c * 8:(c + 1) * 8] = floor_tile(0); a[6:8, c * 8:(c + 1) * 8] = 2
    for r in range(floors):
        for c in range(width):
            k = dmg.get((r, c), 1 if c % 2 == 1 or width == 3 and c == 1 else 0)
            a[8 + r * 8:16 + r * 8, c * 8:(c + 1) * 8] = floor_tile(k)
    return a

def collapsed(floors, width, lost):
    """the building after `lost` floors have come down: shorter, rubble on top, no roof"""
    a = building(floors - lost, width, {(0, 1): 3, (0, 2): 3, (1, 0): 2})
    for c in range(width):
        a[0:8, c * 8:(c + 1) * 8] = floor_tile(4)
    return np.vstack([np.zeros((lost * 8, width * 8), np.uint8), a])

def sheet():
    S = 5
    out = []
    W = 12 + len(POSES) * (FW * S + 12); H = 12 + 3 * (FH * S + 34) + 260
    im = Image.new('RGB', (W, H), (14, 14, 20)); d = ImageDraw.Draw(im)
    y = 12
    for kind in BODY:
        d.text((12, y), kind, fill=(230, 230, 230))
        for i, (pn, pose) in enumerate(POSES):
            idx = frame(kind, pose); n = tiles_used(idx); out.append((kind, pn, n))
            a = colour(idx, PALS[kind])
            for k in range(0, FH, 8): a[k, :] = np.maximum(a[k, :], 30)
            for k in range(0, FW, 8): a[:, k] = np.maximum(a[:, k], 30)
            x = 12 + i * (FW * S + 12)
            im.paste(Image.fromarray(a).resize((FW * S, FH * S), Image.NEAREST), (x, y + 14))
            d.text((x + 2, y + 16 + FH * S), '%s  %d sprites' % (pn, n), fill=(160, 160, 170))
        y += FH * S + 34
    # building damage states
    d.text((12, y), 'BUILDING: INTACT / DAMAGED / COLLAPSING (tiles: plain, window, cracked, hole, rubble)', fill=(230, 230, 230))
    states = [building(5, 4, {}),
              building(5, 4, {(1, 1): 2, (2, 0): 3, (2, 2): 2, (3, 3): 3, (0, 3): 2}),
              collapsed(5, 4, 2)]
    for i, b in enumerate(states):
        im.paste(Image.fromarray(colour(b, WALL)).resize((b.shape[1] * 4, b.shape[0] * 4), Image.NEAREST), (12 + i * 160, y + 16))
    im.save(os.path.join(DESIGN, 'dryrun_monsters.png'))
    return out

# ------------------------------------------------------------------ mock street
def screen():
    Wd, Hd = 160, 152
    sky = np.zeros((Hd, Wd, 3), np.uint8)
    for yy in range(Hd): sky[yy, :] = (40 + yy // 6, 50 + yy // 5, 90 + yy // 4)
    img = sky
    r = random.Random(4)
    # skyline behind (flat, dark)
    for x0 in range(0, 160, 14):
        h = r.randint(30, 70); img[136 - h:136, x0:x0 + 12] = (52, 58, 92)
    # three buildings
    def put(b, x, ybot, pal=WALL):
        h, w = b.shape; a = colour(b, pal, (0, 0, 0)); m = b > 0
        sub = img[ybot - h:ybot, x:x + w]; sub[m] = a[m]
    put(building(8, 4, {(1, 1): 2, (3, 0): 3, (4, 2): 2}), 8, 136)
    put(building(10, 3, {(2, 1): 3, (2, 2): 3, (3, 1): 3, (4, 1): 2, (5, 0): 2}), 60, 136)
    put(collapsed(6, 5, 2), 110, 136)
    img[136:152, :] = (60, 60, 64); img[138, ::6] = (200, 190, 120)      # street and lane marks
    pim = Image.fromarray(img)
    def stamp(idx, pal, x, y, flip=False):
        a = colour(idx, pal, (0, 0, 0)); m = idx > 0
        if flip: a = a[:, ::-1]; m = m[:, ::-1]
        sub = np.array(pim); s2 = sub[y:y + idx.shape[0], x:x + idx.shape[1]]; s2[m] = a[m]
        return Image.fromarray(sub)
    pim = stamp(frame('BRUTUS', dict(POSES[4][1])), PALS['BRUTUS'], 30, 38)         # climbing the left building
    pim = stamp(frame('SCALEY', dict(POSES[3][1])), PALS['SCALEY'], 74, 80)         # punching the middle one
    pim = stamp(frame('HOWLER', dict(POSES[5][1])), PALS['HOWLER'], 112, 80, True)  # roaring on the street
    d = ImageDraw.Draw(pim)
    # a helicopter, a tank, a soldier in a window, people
    d.rectangle([120, 30, 132, 34], fill=(90, 110, 90)); d.line([(114, 28), (138, 28)], fill=(200, 200, 200)); d.line([(132, 32), (140, 31)], fill=(90, 110, 90))
    d.rectangle([4, 128, 20, 135], fill=(80, 100, 70)); d.rectangle([8, 124, 15, 128], fill=(80, 100, 70)); d.line([(15, 125), (24, 123)], fill=(80, 100, 70))
    d.rectangle([69, 74, 70, 77], fill=(230, 200, 160)); d.point((70, 74), fill=(90, 110, 90))
    for x in (100, 104, 150): d.rectangle([x, 131, x + 1, 135], fill=(230, 210, 170))
    for k in range(3): d.rectangle([118 - k * 6, 38 + k * 5, 119 - k * 6, 39 + k * 5], fill=(255, 255, 255))   # shots
    # HUD
    d.rectangle([0, 0, 159, 7], fill=(0, 0, 0))
    d.text((1, -2), 'HP', fill=(222, 186, 140))
    for i in range(30): d.line([(14 + i, 2), (14 + i, 5)], fill=(222, 186, 140) if i < 22 else (40, 40, 40))
    d.text((60, -2), 'DAY 3', fill=(230, 230, 230)); d.text((108, -2), '012300', fill=(230, 230, 230))
    pim.resize((480, 456), Image.NEAREST).save(os.path.join(DESIGN, 'dryrun_street.png'))

if __name__ == '__main__':
    os.makedirs(DESIGN, exist_ok=True)
    for kind, pn, n in sheet(): print('%-7s %-7s %2d sprites' % (kind, pn, n))
    screen()

# ======================================================================= round 2: the human scale
# monster poses for people and choppers
POSES2 = [
    ('GRAB', dict(lean=6, rupper=-20, rfore=10, lupper=-100, lfore=-70)),           # reaching into a window
    ('HOLD', dict(lean=-6, rupper=60, rfore=170, lupper=-100, lfore=-60, jaw=-20)), # hand to mouth: dinner
    ('PUNCH UP', dict(lean=-10, rupper=70, rfore=85, lupper=-110, lfore=-60, fthigh=-70, bthigh=-110)),
]

# people: hand-drawn, 8 x 16 (two sprites). 1 skin, 2 clothes (palette varies), 3 hair/shoes/dark
PEOPLE = {
 'WALK A': ["..333...", "..311...", "..111...", "...1....", "..222...", ".22222..", ".22222..", "1.222.1.",
            "..222...", "..333...", "..3.3...", ".33..3..", ".3...3..", ".3....3.", "33....33", "........"],
 'WALK B': ["..333...", "..311...", "..111...", "...1....", "..222...", ".22222..", "1.2222..", "..222.1.",
            "..222...", "..333...", "...33...", "...33...", "...3.3..", "...3.3..", "..33.33.", "........"],
 'PANIC':  ["1.333.1.", "1.311.1.", "1.111.1.", "12.1.21.", ".22222..", "..222...", "..222...", "..222...",
            "..222...", "..333...", "..3.3...", ".3...3..", ".3...3..", "3.....3.", "33....33", "........"],
 'HELD':   ["...1....", "..111...", "..222...", ".2.2.2..", "1.222.1.", "..222...", "..333...", ".3...3..",
            ".3...3..", ".3...3..", "33...33.", "........", "........", "........", "........", "........"],
 'SOLDIER':["..3333..", ".33333..", "..311...", "..111...", "...1....", "..222...", ".22222333", ".2222.1..",
            "..222...", "..222...", "..3.3...", "..3.3...", "..3.3...", "..3.3...", ".33.33..", "........"],
 'FIRING': ["..3333..", ".33333..", "..311...", "..111...", "...1....", "..222...", ".222223333", ".2222.1..",
            "..222...", "..222...", "..3.3...", ".3...3..", ".3...3..", ".3...3..", "33...33.", "........"],
}
PEOPLE_PALS = [{1: (236, 196, 160), 2: (210, 70, 70), 3: (60, 40, 30)},     # red shirt
               {1: (190, 140, 100), 2: (70, 120, 220), 3: (30, 30, 40)},    # blue shirt
               {1: (120, 84, 60), 2: (240, 200, 70), 3: (20, 20, 20)},      # yellow shirt
               {1: (236, 196, 160), 2: (90, 110, 70), 3: (60, 70, 50)}]     # soldier
def person(name):
    rows = PEOPLE[name]
    a = np.zeros((16, 8), np.uint8)
    for y, r in enumerate(rows):
        for x, c in enumerate(r[:8]):
            if c != '.': a[y, x] = int(c)
    return a

# vehicles: polygon models, side view
def jeep(t):
    P = [box(np.array([0.0, 3.4, 0.0]), (16.0, 3.4, 7.0), np.eye(3), 'hull', 'body'),
         box(np.array([-1.0, 6.4, -1.6]), (2.0, 2.4, 2.0), np.eye(3), 'accent', 'driver'),
         wedge(np.array([6.0, 4.6, 0.0]), (5.0, 2.0, 6.0), np.eye(3), 'hull', 'hood', taper=0.8),
         box(np.array([1.6, 6.2, 0.0]), (0.8, 3.0, 6.0), rz(deg(-15)), 'accent', 'windscreen'),
         box(np.array([-3.5, 6.6, 0.0]), (1.6, 3.6, 1.6), np.eye(3), 'hull', 'gunpost'),
         box(np.array([-1.5, 8.4, 0.0]), (5.0, 1.0, 1.0), np.eye(3), 'hull', 'gun')]
    for x in (-5.5, 5.5):
        for z in (-3.6, 3.6):
            P.append(box(np.array([x, 1.9, z]), (3.8, 3.8, 1.4), rz(deg(t + 45)), 'accent', 'wheel'))
    return P
def tank(t):
    P = [box(np.array([0.0, 3.0, 0.0]), (20.0, 4.0, 10.0), np.eye(3), 'hull', 'hull'),
         box(np.array([0.0, 1.2, 0.0]), (21.0, 2.4, 11.0), np.eye(3), 'accent', 'tracks'),
         box(np.array([-1.0, 6.4, 0.0]), (9.0, 3.2, 7.0), np.eye(3), 'hull', 'turret'),
         box(np.array([7.0, 7.0 + t * 0.15, 0.0]), (10.0, 1.4, 1.4), rz(deg(t)), 'hull', 'barrel')]
    return P
def chopper(rotor, tilt):
    R = rz(deg(tilt))
    P = [box(R @ np.array([1.0, 4.0, 0.0]), (8.0, 6.0, 6.0), R, 'hull', 'cabin'),
         wedge(R @ np.array([6.0, 4.0, 0.0]), (4.0, 6.0, 6.0), R, 'accent', 'nose', taper=0.45),
         box(R @ np.array([-14.4, 6.0, 1.2]), (4.4, 0.6, 0.6), R @ rz(deg(rotor * 2)), 'hull', 'tailrotor'),
         box(R @ np.array([-8.0, 5.0, 0.0]), (12.0, 1.8, 1.8), R, 'hull', 'boom'),
         box(R @ np.array([-14.0, 6.6, 0.0]), (2.0, 4.0, 1.0), R, 'hull', 'fin'),
         box(R @ np.array([2.0, 0.6, 0.0]), (10.0, 0.8, 6.0), R, 'hull', 'skids'),
         box(R @ np.array([2.0, 8.2, 0.0]), (1.4, 1.4, 1.4), R, 'hull', 'mast')]
    P.append(box(R @ np.array([2.0, 9.0, 0.0]), (24.0, 0.6, 2.0), R @ ry(deg(rotor)), 'hull', 'rotor'))
    return P
VEH_PAL = {1: (110, 130, 90), 2: (60, 74, 52), 3: (40, 40, 44)}         # army green, dark, black wheels/glass

def sheet2():
    S = 5
    im = Image.new('RGB', (1500, 1150), (14, 14, 20)); d = ImageDraw.Draw(im)
    y = 12; out = []
    for kind in BODY:
        d.text((12, y), kind + ': GRAB, HOLD, PUNCH UP', fill=(230, 230, 230))
        for i, (pn, pose) in enumerate(POSES2):
            idx = frame(kind, pose); n = tiles_used(idx); out.append((kind, pn, n))
            a = colour(idx, PALS[kind])
            x = 12 + i * (FW * S + 12) + (kind != 'BRUTUS') * 0
            im.paste(Image.fromarray(a).resize((FW * S, FH * S), Image.NEAREST), (12 + (i + 3 * list(BODY).index(kind)) % 6 * 0 + i * (FW * 4 + 10) + list(BODY).index(kind) * 3 * (FW * 4 + 10) % 1500, y + 14))
        y += 0
    # simpler grid: monsters on one row at 4x
    im = Image.new('RGB', (1500, 1080), (14, 14, 20)); d = ImageDraw.Draw(im)
    x = 12; y = 12
    PALS_ = PALS
    d.text((12, y), 'NEW MONSTER POSES: GRAB (into a window), HOLD (dinner), PUNCH UP (choppers)', fill=(230, 230, 230))
    for kind in BODY:
        for pn, pose in POSES2:
            idx = frame(kind, pose)
            im.paste(Image.fromarray(colour(idx, PALS[kind])).resize((FW * 4, FH * 4), Image.NEAREST), (x, y + 16))
            d.text((x + 2, y + 18 + FH * 4), '%s %s %d spr' % (kind, pn, tiles_used(idx)), fill=(160, 160, 170))
            x += FW * 4 + 8
            if x > 1300: x = 12; y += FH * 4 + 30
    y += FH * 4 + 44
    d.text((12, y), 'PEOPLE (8 x 16, two sprites; shirt colour is a palette): walk, walk, panic, held, soldier, firing', fill=(230, 230, 230))
    x = 12
    for pi, pal in enumerate(PEOPLE_PALS):
        for name in PEOPLE:
            if pi < 3 and name in ('SOLDIER', 'FIRING'): continue
            if pi == 3 and name not in ('SOLDIER', 'FIRING'): continue
            im.paste(Image.fromarray(colour(person(name), pal)).resize((8 * 8, 16 * 8), Image.NEAREST), (x, y + 18))
            x += 8 * 8 + 10
    y += 16 * 8 + 44
    d.text((12, y), 'VEHICLES (polygon): jeep x2, tank x2, helicopter rotor x3, hit and going down', fill=(230, 230, 230))
    x = 12
    vs = [(jeep(0), 24, 16), (jeep(45), 24, 16), (tank(0), 32, 16), (tank(12), 32, 16),
          (chopper(0, 0), 32, 16), (chopper(60, 0), 32, 16), (chopper(120, -8), 32, 16), (chopper(30, -35), 32, 24)]
    for parts, w, h in vs:
        idx = M.render(parts, w, h, w // 2, 2)
        im.paste(Image.fromarray(colour(idx, VEH_PAL)).resize((w * 5, h * 5), Image.NEAREST), (x, y + 18))
        d.text((x + 2, y + 22 + h * 5), '%d spr' % tiles_used(idx), fill=(160, 160, 170))
        x += w * 5 + 10
        if x > 1300: x = 12; y += 24 * 5 + 40
    im.save(os.path.join(DESIGN, 'dryrun_humans.png'))
    return out

if __name__ == '__main__' and len(sys.argv) > 1 and sys.argv[1] == '2':
    sheet2()
