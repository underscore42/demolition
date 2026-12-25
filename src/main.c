/* main.c - DEMOLITION! for the Neo Geo Pocket Color
 * Studio So Not Kansai. Original IP: the monsters, the cities, the people and the army.
 *
 * Pick a monster and level ten cities, from a small town to downtown (and a big red
 * bridge). Climb, punch holes, grab people from windows and eat them, swat helicopters,
 * stomp jeeps and tanks. Lose and you shrink back into a person.
 *
 * Controls (Down + A with nobody to grab punches the ground floor)
 *   Left/Right   walk (on a building: shuffle across it)
 *   Up/Down      climb a building you're in front of; Down on a roof climbs back down
 *   A            punch (holes in walls, grab someone in a window, hit a vehicle)
 *   Up + A       punch up (helicopters)
 *   Down + A     grab someone off the street
 *   B            jump (on a building: let go)
 *   Option       pause
 *
 * Layout: plane 2 is the sky, the distant skyline (and the bridge cables) and the street;
 * plane 1 is the buildings and the HUD; sprites are the monster, people and the army.
 */

#define CARTHDR_IMPL
#include "carthdr.h"
#include "ngpc.h"
#include "library.h"
#include "dm_data.h"
#include "sound.h"

#ifndef COST
#define COST(n)
#endif

#define TRAM      ((u16 *)0xA000)
#define MAP1      ((u16 *)0x9000)
#define MAP2      ((u16 *)0x9800)
#define SPAL      ((u16 *)0x8200)
#define PAL1      ((u16 *)0x8280)
#define PAL2      ((u16 *)0x8300)
#define R_BGPAL   (*(u16 *)0x83E0)
#define R_BGCTL   (*(volatile u8 *)0x8118)
#define R_RASV    (*(volatile u8 *)0x8009)
#define SPR_RAM   ((u8 *)0x8800)
#define SPR_PALR  ((u8 *)0x8C00)

/* tile RAM */
#define UI_BASE   1            /* 1..57 */
#define FX_BASE   58           /* 58..66 */
#define BLD_BASE  68           /* 68..75 */
#define STR_BASE  76           /* 76..79 */
#define ST_BASE   80           /* people and vehicles: 80..135 */
#define MON_BUF   140          /* 2 x MON_POOL: 140..185 */
#define SKY_BASE  190          /* skyline, then cables: up to 190 + 122 + 88 */

/* sprite palettes */
#define SP_MON    0
#define SP_VEH    1
#define SP_P0     2            /* people: 2..5 (red, blue, yellow shirts, soldiers) */
#define SP_SURV   6
#define SP_FX     7
#define SP_SHOT   8
#define SP_FLASH  9
/* plane 1 palettes */
#define P1_TEXT   0
#define P1_HI     1
#define P1_RED    2
#define P1_DIM    3
#define P1_B0     4            /* buildings: 4..6 */
#define P1_GIRDER 7
/* plane 2 */
#define P2_SKY    0
#define P2_STREET 1
#define P2_CABLE  2

#define G_TITLE   0
#define G_PICK    1
#define G_INTRO   2
#define G_PLAY    3
#define G_CLEAR   4
#define G_DEFEAT  5
#define G_OVER    6
#define G_END     7

/* where the monster is */
#define S_STREET  0
#define S_ROOF    1
#define S_CLIMB   2
#define S_AIR     3
/* what it's doing */
#define A_NONE    0
#define A_PUNCH   1
#define A_UP      2
#define A_GRAB    3
#define A_EAT     4
#define A_HURT    5
#define A_ROAR    6

#define NB_MAX    6            /* buildings (the bridge deck is the last on level 9) */
#define CELLS     (14 * 4)
#define W_MAX     6            /* people in windows */
#define P_MAX     4            /* people on the street */
#define S_MAX     8
#define FX_MAX    8
#define HP_MAX    100
#define DECK_ROW  11

typedef struct { u8 col, w, f, alive, sink, sink_t, holes, cracks, pal; u8 cell[CELLS]; } BUILDING;
typedef struct { u8 on, b, c, type, t, pal; } OCCUPANT;
typedef struct { s16 x, fx; s8 dir; u8 on, type, t, pal; } WALKER;
typedef struct { s16 x, y, fx, fy, vx, vy; u8 on, type, t; } SHOT;
typedef struct { s16 x, y; u8 t, kind; } FX;
typedef struct { s16 x, y, fx, fy; s8 dir; u8 on, type, hp, t, down; } VEHICLE;

static u8 mode, level, loop, paused, pick, mon;
static u16 mode_tk, rnd, score;
static u8 pad, prev, press;
static u8 char_tile[64];

static BUILDING bld[NB_MAX];
static u8 nb, has_deck;
static OCCUPANT occ[W_MAX];
static WALKER wk[P_MAX];
static SHOT sh[S_MAX];
static FX fx[FX_MAX];
static VEHICLE car, heli;

/* the monster */
static s16 mx, my, mfx, mfy, mvy;
static s8 face;
static u8 st, act, act_t, on_b, hp, mframe, walk_t, invul, hold_pal, defeat_t;
static s16 surv_x;
static u8 mbuf, mshown;

static u8 spn, spn_last, rot;
static u8 hud_hp;
static u16 hud_score;
static u16 spawn_t, car_t, heli_t;
static u8 fps, fps_n, fps_vb, load_n;
static u16 load_sum, load_pk, cpu_avg, cpu_peak, frames_drawn;

static const MGEOM *G;

/* ---------------------------------------------------------------- helpers */
static u16 rand16(void) {
    u16 lsb;
    lsb = (u16)(rnd & 1U); rnd = (u16)(rnd >> 1);
    if (lsb) rnd = (u16)(rnd ^ 0xB400U);
    return rnd;
}
static s16 absv(s16 v) { if (v < 0) return (s16)(0 - v); return v; }
static s16 sgn(s16 v) { if (v < 0) return -1; if (v > 0) return 1; return 0; }
static s16 clampv(s16 v, s16 lo, s16 hi) { if (v < lo) return lo; if (v > hi) return hi; return v; }
static s16 sdiv(s16 v, u16 d) {
    if (v < 0) return (s16)(0 - (s16)((u16)(0 - v) / d));
    return (s16)((u16)v / d);
}
static u8 slen(const char *t) { u8 n; n = 0; while (t[n]) n++; return n; }
static void set_pal(u16 *base, u8 p, u16 c0, u16 c1, u16 c2, u16 c3) {
    u16 *q;
    q = base + (u16)p * 4;
    q[0] = c0; q[1] = c1; q[2] = c2; q[3] = c3;
}
static s16 sub_step(s16 *acc, s16 v) {
    s16 n;
    *acc = (s16)(*acc + v);
    n = 0;
    while (*acc >= 16) { *acc = (s16)(*acc - 16); n++; }
    while (*acc <= -16) { *acc = (s16)(*acc + 16); n--; }
    return n;
}

/* ---------------------------------------------------------------- text */
static void put_text(u8 x, u8 y, const char *t, u8 pal) {
    u16 *m;
    u8 ch;
    m = MAP1 + (u16)y * 32 + x;
    while (*t && x < 20) {
        ch = (u8)*t;
        if (ch >= 'a' && ch <= 'z') ch = (u8)(ch - 32);
        *m++ = (u16)((UI_BASE + char_tile[(ch - 32) & 63]) | ((u16)pal << 9));
        t++; x++;
    }
}
static void put_centre(u8 y, const char *t, u8 pal) { put_text((u8)(10 - (slen(t) >> 1)), y, t, pal); }
static void redraw_row(u8 y);
static void clear_row(u8 y) { redraw_row(y); }
static void num_str(char *b, u16 v, u8 digits) {
    u8 i;
    b[digits] = 0;
    for (i = digits; i > 0; i--) { b[i - 1] = (char)('0' + v % 10U); v = (u16)(v / 10U); }
}
static void put_bar(u8 x, u8 y, u16 v, u16 vmax, u8 tiles, u8 pal) {
    u16 pxl, i, *m;
    s16 n;
    m = MAP1 + (u16)y * 32 + x;
    if (v > vmax) v = vmax;
    pxl = (u16)(((u32)v * (u32)((u16)tiles * 8U)) / (u32)vmax);
    for (i = 0; i < tiles; i++) {
        n = (s16)pxl - (s16)(i * 8U);
        if (n < 0) n = 0;
        if (n > 8) n = 8;
        m[i] = (u16)((UI_BASE + T_BAR0 + (u16)n) | ((u16)pal << 9));
    }
}

/* ---------------------------------------------------------------- buildings on plane 1 */
static s16 b_x0(u8 i) { return (s16)((u16)bld[i].col * 8U); }
static s16 b_x1(u8 i) { return (s16)((u16)(bld[i].col + bld[i].w) * 8U - 1U); }
/* map row of the roof ledge, after sinking */
static s16 b_roof_row(u8 i) {
    if (has_deck && i == nb - 1) return (s16)(DECK_ROW + bld[i].sink);
    return (s16)(STREET_ROW - bld[i].f - 1 + bld[i].sink);
}
static s16 b_roof_y(u8 i) {
    if (has_deck && i == nb - 1) return (s16)((b_roof_row(i)) * 8);
    return (s16)((b_roof_row(i)) * 8 + 3);          /* the ledge's top edge */
}
static u8 is_deck(u8 i) { return (u8)(has_deck && i == nb - 1); }

static u16 cell_tile(u8 i, u8 c) {
    u8 s;
    s = bld[i].cell[c];
    if (is_deck(i)) {
        if (s >= 3) return 0;
        if (s == 2) return (u16)((BLD_BASE + BT_CRACKED) | ((u16)P1_GIRDER << 9));
        return (u16)((BLD_BASE + BT_DECK) | ((u16)P1_GIRDER << 9));
    }
    if (bld[i].pal == 3) {
        /* the bridge towers: red girders */
        if (s >= 3) return (u16)((BLD_BASE + BT_HOLE) | ((u16)P1_GIRDER << 9));
        if (s == 2) return (u16)((BLD_BASE + BT_CRACKED) | ((u16)P1_GIRDER << 9));
        return (u16)((BLD_BASE + BT_GIRDER) | ((u16)P1_GIRDER << 9));
    }
    if (s == 0) return (u16)((BLD_BASE + BT_PLAIN) | ((u16)(P1_B0 + bld[i].pal) << 9));
    if (s == 1) return (u16)((BLD_BASE + BT_WINDOW) | ((u16)(P1_B0 + bld[i].pal) << 9));
    if (s == 2) return (u16)((BLD_BASE + BT_CRACKED) | ((u16)(P1_B0 + bld[i].pal) << 9));
    return (u16)((BLD_BASE + BT_HOLE) | ((u16)(P1_B0 + bld[i].pal) << 9));
}
/* what plane 1 shows at (row, col): a building's tile, or nothing */
static u16 entry_at(u8 y, u8 x) {
    u8 i, rr;
    s16 r0;
    BUILDING *b;
    for (i = 0; i < nb; i++) {
        b = &bld[i];
        if (x < b->col || x >= b->col + b->w) continue;
        if (!b->alive) {
            if (y == STREET_ROW - 1 && !is_deck(i)) return (u16)((BLD_BASE + BT_RUBBLE) | ((u16)(P1_B0 + (b->pal % 3U)) << 9));
            continue;
        }
        r0 = b_roof_row(i);
        if (is_deck(i)) {
            if ((s16)y == r0 && r0 < STREET_ROW) return cell_tile(i, (u8)(x - b->col));
            continue;
        }
        if ((s16)y == r0 && y < STREET_ROW) {
            if (b->pal == 3) return (u16)((BLD_BASE + BT_GIRDER) | ((u16)P1_GIRDER << 9));
            return (u16)((BLD_BASE + BT_ROOF) | ((u16)(P1_B0 + b->pal) << 9));
        }
        if ((s16)y > r0 && y < STREET_ROW) {
            rr = (u8)((s16)y - r0 - 1);
            if (rr < b->f) return cell_tile(i, (u8)(rr * b->w + (x - b->col)));
        }
    }
    return (u16)(UI_BASE + T_BLANK);
}
static void redraw_row(u8 y) {
    u8 x;
    u16 *m;
    m = MAP1 + (u16)y * 32;
    COST(20 * 200);
    for (x = 0; x < 20; x++) m[x] = entry_at(y, x);
}
static void redraw_building(u8 i) {
    s16 r, r0;
    u8 x;
    r0 = (s16)(b_roof_row(i) - 1);
    if (r0 < 1) r0 = 1;
    for (r = r0; r < STREET_ROW; r++)
        for (x = bld[i].col; x < bld[i].col + bld[i].w; x++) MAP1[(u16)r * 32 + x] = entry_at((u8)r, x);
}

/* ---------------------------------------------------------------- sprites */
static void spr(u16 tile, s16 x, s16 y, u8 pal, u8 flip) {
    u8 *p;
    COST(150);
    if (spn >= 64) return;
    if (x < -8 || x > 167 || y < 0 || y > 151) return;
    p = SPR_RAM + (u16)spn * 4;
    p[0] = (u8)(tile & 255U);
    p[1] = (u8)(0x18U | ((tile >> 8) & 1U) | flip);
    p[2] = (u8)x; p[3] = (u8)y;
    SPR_PALR[spn] = pal;
    spn++;
}
static void spr_end(void) {
    u8 k;
    for (k = spn; k < spn_last; k++) SPR_RAM[(u16)k * 4 + 1] = 0;
    spn_last = spn;
}
static void hide_all(void) {
    u8 k;
    for (k = 0; k < 64; k++) SPR_RAM[(u16)k * 4 + 1] = 0;
    spn_last = 0;
}
/* a small static frame with its bottom-centre at (cx, by) */
static void draw_sf(u8 fr, s16 cx, s16 by, u8 pal, s8 dir) {
    const SFRAME *f;
    u16 s, n, t;
    s16 x0, y0, sx;
    u8 c, r;
    f = &sframes[fr];
    n = (u16)((u16)f->w * (u16)f->h);
    x0 = (s16)(cx - (s16)((u16)f->w * 4U));
    y0 = (s16)(by - (s16)((u16)f->h * 8U));
    c = 0; r = 0;
    for (s = 0; s < n; s++) {
        t = sf_slots[f->first + s];
        if (t != 0xFFFFU) {
            if (dir < 0) sx = (s16)(x0 + (s16)(f->w - 1 - c) * 8); else sx = (s16)(x0 + (s16)c * 8);
            if (dir < 0) spr((u16)(ST_BASE + t), sx, (s16)(y0 + (s16)r * 8), pal, 0x80); else spr((u16)(ST_BASE + t), sx, (s16)(y0 + (s16)r * 8), pal, 0);
        }
        c++;
        if (c == f->w) { c = 0; r++; }
    }
}
/* the top tile only (a person in a window) */
static void draw_sf_top(u8 fr, s16 x, s16 y, u8 pal) {
    u16 t;
    t = sf_slots[sframes[fr].first];
    if (t != 0xFFFFU) spr((u16)(ST_BASE + t), x, y, pal, 0);
}

static void draw_monster(void) {
    const MFRAME *f;
    u16 base, t, s, *dst;
    const u16 *src;
    s16 top, sx;
    u8 c, r, k, used, pal;
    f = &mon_frames[mon][mframe];
    if (mframe != mshown) {
        mbuf = (u8)(mbuf ^ 1U);
        base = (u16)(MON_BUF + (u16)mbuf * MON_POOL);
        used = 0;
        for (s = 0; s < M_SLOTS; s++) {
            t = f->slot[s];
            if (t == 0xFFFFU) continue;
            COST(160);
            dst = TRAM + ((base + used) << 3);
            src = mon_tiles[mon][t];
            for (k = 0; k < 8; k++) dst[k] = src[k];
            used++;
        }
        mshown = mframe;
    }
    if (invul && (invul & 2U)) return;
    base = (u16)(MON_BUF + (u16)mbuf * MON_POOL);
    top = (s16)(my - (M_H - 1 + G->foot));
    pal = SP_MON;
    if (act == A_HURT && (act_t & 2U)) pal = SP_FLASH;
    used = 0; c = 0; r = 0;
    for (s = 0; s < M_SLOTS; s++) {
        if (f->slot[s] != 0xFFFFU) {
            if (face > 0) { sx = (s16)(mx - 22 + (s16)c * 8); spr((u16)(base + used), sx, (s16)(top + (s16)r * 8), pal, 0); }
            else { sx = (s16)(mx + 22 - (s16)c * 8 - 7); spr((u16)(base + used), sx, (s16)(top + (s16)r * 8), pal, 0x80); }
            used++;
        }
        c++;
        if (c == M_COLS) { c = 0; r++; }
    }
}

/* ---------------------------------------------------------------- effects and shots */
static void boom(s16 x, s16 y, u8 kind) {
    u8 i;
    for (i = 0; i < FX_MAX; i++)
        if (!fx[i].t) { fx[i].x = x; fx[i].y = y; fx[i].t = 1; fx[i].kind = kind; return; }
}
static void fire_at(s16 x, s16 y, u8 type, u8 speed) {
    u8 i;
    s16 dx, dy, m;
    dx = (s16)(mx - x); dy = (s16)((my + G->top / 2) - y);
    m = absv(dx);
    if (absv(dy) > m) m = absv(dy);
    if (m == 0) m = 1;
    for (i = 0; i < S_MAX; i++)
        if (!sh[i].on) {
            sh[i].on = 1; sh[i].type = type; sh[i].t = 0; sh[i].x = x; sh[i].y = y; sh[i].fx = 0; sh[i].fy = 0;
            speed = (u8)(speed + (u16)loop * 3U);
            sh[i].vx = sdiv((s16)(dx * (s16)speed), (u16)m);
            sh[i].vy = sdiv((s16)(dy * (s16)speed), (u16)m);
            if (type == 1) sfx(SFX_SHELL); else sfx(SFX_GUN);
            return;
        }
}
static void hurt(u8 n) {
    if (invul || mode != G_PLAY) return;
    if (hp > n) hp = (u8)(hp - n); else hp = 0;
    invul = 20;
    if (act != A_EAT) { act = A_HURT; act_t = 10; }
    sfx(SFX_HURT);
}

/* ---------------------------------------------------------------- damage */
static void collapse(u8 i) {
    BUILDING *b;
    u8 k;
    b = &bld[i];
    if (!b->alive || b->sink_t) return;
    b->sink_t = 1;
    sfx(SFX_COLLAPSE);
    score = (u16)(score + 50U + (u16)b->f * 10U);
    for (k = 0; k < W_MAX; k++) if (occ[k].on && occ[k].b == i) occ[k].on = 0;
    /* the bridge: a tower falling takes the deck with it */
    if (has_deck && !is_deck(i)) collapse((u8)(nb - 1));
}
static void check_collapse(u8 i) {
    BUILDING *b;
    u16 total;
    b = &bld[i];
    if (is_deck(i)) return;
    total = (u16)((u16)b->w * (u16)b->f);
    if ((u16)b->holes * 3U >= total || ((u16)b->holes + (u16)b->cracks) * 5U >= total * 3U) collapse(i);
}
static void hit_cell(u8 i, u8 c) {
    BUILDING *b;
    u8 s, rr, cc;
    b = &bld[i];
    s = b->cell[c];
    if (s >= 3) return;
    if (s < 2) { b->cell[c] = 2; b->cracks++; sfx(SFX_PUNCH); }
    else { b->cell[c] = 3; b->cracks--; b->holes++; sfx(SFX_SMASH); }
    score = (u16)(score + 1U);
    if (is_deck(i)) {
        MAP1[(u16)b_roof_row(i) * 32 + b->col + c] = cell_tile(i, c);
        if (b->holes >= 6) collapse(i);
        return;
    }
    rr = (u8)(c / b->w); cc = (u8)(c - rr * b->w);
    MAP1[(u16)(b_roof_row(i) + 1 + rr) * 32 + b->col + cc] = cell_tile(i, c);
    boom((s16)(((u16)(b->col + cc) << 3) + 4U), (s16)(((u16)(b_roof_row(i) + 1 + rr) << 3) + 4U), 2);
    check_collapse(i);
}

static void eat(u8 pal) {
    act = A_EAT; act_t = 40; hold_pal = pal;
    hp = (u8)(hp + 8U);
    if (hp > HP_MAX) hp = HP_MAX;
    score = (u16)(score + 5U);
    sfx(SFX_GULP);
}

/* which building cell is at (x, y)? 0xFF if none */
static u8 cell_at(s16 x, s16 y, u8 *bi) {
    u8 i;
    s16 r0, row, col;
    BUILDING *b;
    if (x < 0 || y < 0) return 0xFF;
    row = (s16)((u16)y >> 3); col = (s16)((u16)x >> 3);
    for (i = 0; i < nb; i++) {
        b = &bld[i];
        if (!b->alive || col < b->col || col >= b->col + b->w) continue;
        r0 = b_roof_row(i);
        if (is_deck(i)) { if (row == r0) { *bi = i; return (u8)(col - b->col); } continue; }
        if (row > r0 && row < STREET_ROW && row - r0 - 1 < b->f) { *bi = i; return (u8)((row - r0 - 1) * b->w + (col - b->col)); }
    }
    return 0xFF;
}

/* the moment a punch, punch up or grab lands */
static void strike(void) {
    s16 px, py;
    u8 k, c, bi;
    if (act == A_UP) { px = (s16)(mx + face * 6); py = (s16)(my + G->up_top + 4); }
    else if (act == A_GRAB) { px = (s16)(mx + face * G->reach); py = (s16)(STREET_Y - 8); }
    else if (st == S_CLIMB) { px = (s16)(mx + face * 6); py = (s16)(my - 12); }    /* the wall in front of your chest */
    else if (st == S_ROOF) { px = (s16)(mx + face * 10); py = (s16)(my + 6); }             /* punch down through the roof */
    else { px = (s16)(mx + face * G->reach); py = (s16)(my + G->punch_y); }
    /* a helicopter */
    if (heli.on && !heli.down && absv((s16)(heli.x - px)) < 18 && py > heli.y - 18 && py < heli.y + 8) {
        heli.down = 1; heli.t = 0; boom(heli.x, (s16)(heli.y - 6), 4); sfx(SFX_CRUNCH);
        score = (u16)(score + 30U);
        return;
    }
    if (act == A_UP) return;
    /* a vehicle */
    if (car.on && absv((s16)(car.x - px)) < 18 && (st == S_STREET || py > STREET_Y - 20)) {
        boom(car.x, (s16)(STREET_Y - 8), 2); sfx(SFX_PUNCH);
        if (car.hp > 1) car.hp--;
        else { car.on = 0; boom(car.x, (s16)(STREET_Y - 8), 4); boom((s16)(car.x + 6), (s16)(STREET_Y - 4), 4); sfx(SFX_CRUNCH); score = (u16)(score + 20U + (u16)car.type * 20U); }
        return;
    }
    /* someone on the street */
    if (act == A_GRAB) {
        for (k = 0; k < P_MAX; k++)
            if (wk[k].on && absv((s16)(wk[k].x - px)) < 10) { wk[k].on = 0; eat(wk[k].pal); return; }
        /* nobody there: punch the ground floor in front of you */
        px = (s16)(mx + face * 8); py = (s16)(STREET_Y - 4);
    }
    /* a wall, a window, or someone in it */
    c = cell_at(px, py, &bi);
#ifdef SIM_TRACE
    printf("STRIKE act%u st%u mon %d,%d face%d -> %d,%d cell %u b%u\n", act, st, mx, my, face, px, py, c, bi);
#endif
    if (c == 0xFF) return;
    for (k = 0; k < W_MAX; k++)
        if (occ[k].on && occ[k].b == bi && occ[k].c == c) { occ[k].on = 0; eat(occ[k].pal); return; }
    hit_cell(bi, c);
}

/* ---------------------------------------------------------------- the monster */
static u8 over_building(void) {
    u8 i;
    for (i = 0; i < nb; i++) {
        if (!bld[i].alive || bld[i].sink_t || is_deck(i)) continue;
        if (mx >= b_x0(i) + 2 && mx <= b_x1(i) - 2) return i;
    }
    return 0xFF;
}
static void land_check(void) {
    u8 i;
    s16 ry;
    for (i = 0; i < nb; i++) {
        if (!bld[i].alive || bld[i].sink_t) continue;
        if (mx < b_x0(i) - 2 || mx > b_x1(i) + 2) continue;
        ry = b_roof_y(i);
        if (my >= ry && my - (s16)(mvy >> 4) - 2 <= ry) {
            if (is_deck(i) && bld[i].cell[(u16)mx >> 3] >= 3) continue;
            my = ry; st = S_ROOF; on_b = i; mvy = 0; return;
        }
    }
    if (my >= STREET_Y) { my = STREET_Y; st = S_STREET; mvy = 0; }
}
static void monster_tick(void) {
    s16 dx, dy;
    u8 b;
    if (invul) invul--;
    if (act) {
        act_t--;
        if ((act == A_PUNCH || act == A_UP || act == A_GRAB) && act_t == 6) strike();
        if (act_t == 0) act = A_NONE;
    }
    dx = 0; dy = 0;
    if (pad & J_LEFT) dx = -1;
    if (pad & J_RIGHT) dx = 1;
    if (pad & J_UP) dy = -1;
    if (pad & J_DOWN) dy = 1;
    if ((act == A_NONE || act == A_HURT) && (press & J_A)) {
        if (dy < 0) act = A_UP;
        else if (dy > 0 && st == S_STREET) act = A_GRAB;
        else act = A_PUNCH;
        act_t = 12;
    }
    if (act == A_EAT || act == A_ROAR) { dx = 0; dy = 0; }
    switch (st) {
    case S_STREET:
    case S_ROOF:
        if (dx && (act == A_NONE || act == A_HURT)) {
            /* the first press the other way just turns you round */
            if (dx != face) face = (s8)dx;
            else { mx = (s16)(mx + sub_step(&mfx, (s16)(dx * 16))); walk_t++; }
        }
        mx = clampv(mx, 12, 148);
        if (st == S_ROOF) {
            if (!bld[on_b].alive || bld[on_b].sink_t || mx < b_x0(on_b) - 4 || mx > b_x1(on_b) + 4) { st = S_AIR; mvy = 0; break; }
            if (is_deck(on_b) && bld[on_b].cell[(u16)mx >> 3] >= 3) { st = S_AIR; mvy = 0; break; }
            my = b_roof_y(on_b);
            if (dy > 0 && act == A_NONE && !is_deck(on_b) && mx > b_x0(on_b) + 2 && mx < b_x1(on_b) - 2) { st = S_CLIMB; my = (s16)(my + 2); }
        } else if (dy < 0 && act == A_NONE) {
            b = over_building();
            if (b != 0xFF) { st = S_CLIMB; on_b = b; my = (s16)(my - 2); }
        }
        if ((press & J_B) && act == A_NONE) { st = S_AIR; mvy = -72; sfx(SFX_JUMP); }
        break;
    case S_CLIMB:
        if (!bld[on_b].alive || bld[on_b].sink_t) { st = S_AIR; mvy = 0; break; }
        if (dx && (act == A_NONE || act == A_HURT)) {
            if (dx != face) face = (s8)dx;
            else { mx = (s16)(mx + sub_step(&mfx, (s16)(dx * 8))); walk_t++; }
        }
        if (dy && (act == A_NONE || act == A_HURT)) { my = (s16)(my + sub_step(&mfy, (s16)(dy * 12))); walk_t++; }
        if (mx < b_x0(on_b) - 6 || mx > b_x1(on_b) + 6) { st = S_AIR; mvy = 0; break; }
        if (my <= b_roof_y(on_b)) { my = b_roof_y(on_b); st = S_ROOF; }
        if (my >= STREET_Y) { my = STREET_Y; st = S_STREET; }
        if ((press & J_B) && act == A_NONE) { st = S_AIR; mvy = 0; }
        break;
    default:
        if (dx) { face = (s8)dx; mx = clampv((s16)(mx + sub_step(&mfx, (s16)(dx * 16))), 12, 148); }
        mvy = (s16)(mvy + 4);
        if (mvy > 96) mvy = 96;
        my = (s16)(my + sub_step(&mfy, mvy));
        if (mvy > 0) land_check();
        break;
    }
    /* the frame */
    if (act == A_PUNCH) mframe = MF_PUNCH;
    else if (act == A_UP) mframe = MF_PUNCH_UP;
    else if (act == A_GRAB) mframe = MF_GRAB;
    else if (act == A_EAT) mframe = MF_HOLD;
    else if (act == A_HURT) mframe = MF_HURT;
    else if (act == A_ROAR) mframe = MF_ROAR;
    else if (st == S_AIR) mframe = MF_JUMP;
    else if (st == S_CLIMB) mframe = (u8)(MF_CLIMB_A + ((walk_t >> 3) & 1U));
    else if (dx) mframe = (u8)(MF_WALK_A + ((walk_t >> 3) & 1U));
    else mframe = MF_STAND;
    if (hp == 0) { mode = G_DEFEAT; mode_tk = 0; act = A_NONE; sfx(SFX_SHRINK); }
}

/* ---------------------------------------------------------------- the city fights back */
static u8 mon_hit(s16 x, s16 y) {
    s16 x0, x1;
    if (face > 0) { x0 = (s16)(mx + G->bx0); x1 = (s16)(mx + G->bx1); }
    else { x0 = (s16)(mx - G->bx1); x1 = (s16)(mx - G->bx0); }
    return (u8)(x > x0 && x < x1 && y > my + G->top && y < my);
}
static void occupants_tick(void) {
    u8 k, i, c, tries;
    OCCUPANT *o;
    BUILDING *b;
    s16 x, y;
    const LEVEL *L;
    L = &levels[level];
    spawn_t++;
    if (spawn_t >= (u16)(3600U / (u16)(L->soldiers + (u16)loop * 2U + 4U))) {
        spawn_t = 0;
        for (k = 0; k < W_MAX && occ[k].on; k++) ;
        if (k < W_MAX) {
            for (tries = 0; tries < 6; tries++) {
                i = (u8)(rand16() % nb);
                b = &bld[i];
                if (!b->alive || b->sink_t || is_deck(i) || b->pal == 3) continue;
                c = (u8)(rand16() % ((u16)b->w * b->f));
                if (b->cell[c] != 1) continue;
                o = &occ[k];
                o->on = 1; o->b = i; o->c = c; o->t = 0;
                o->type = (u8)(level > 0 && (rand16() & 1U));
                if (o->type) o->pal = 3; else o->pal = (u8)(rand16() % 3U);
                break;
            }
        }
    }
    for (k = 0; k < W_MAX; k++) {
        o = &occ[k];
        if (!o->on) continue;
        o->t++;
        b = &bld[o->b];
        x = (s16)(((u16)(b->col + o->c % b->w) << 3) + 4U);
        y = (s16)(((u16)(b_roof_row(o->b) + 1 + o->c / b->w) << 3) + 4U);
        if (o->type == 0 && o->t > 250U) o->on = 0;   /* t is u8: 300 could never happen */
        if (o->type == 1 && (o->t & 127U) == 64U && absv((s16)(x - mx)) < 110) fire_at(x, y, 0, 20);
    }
}
static void walkers_tick(void) {
    u8 k;
    WALKER *w;
    if ((rand16() & 255U) == 0) {
        for (k = 0; k < P_MAX && wk[k].on; k++) ;
        if (k < P_MAX) {
            w = &wk[k];
            w->on = 1; w->t = 0; w->fx = 0;
            if (rand16() & 1U) { w->x = -6; w->dir = 1; } else { w->x = 166; w->dir = -1; }
            w->type = (u8)(level > 1 && (rand16() & 3U) == 0);
            if (w->type) w->pal = 3; else w->pal = (u8)(rand16() % 3U);
        }
    }
    for (k = 0; k < P_MAX; k++) {
        w = &wk[k];
        if (!w->on) continue;
        w->t++;
        if (w->type == 1) {
            /* a soldier walks in a bit, then stands and shoots */
            if (absv((s16)(w->x - mx)) > 50) w->x = (s16)(w->x + sub_step(&w->fx, (s16)(w->dir * 10)));
            else if ((w->t & 63U) == 32U) fire_at(w->x, (s16)(STREET_Y - 10), 0, 18);
        } else {
            /* everyone else runs from the monster */
            if (absv((s16)(w->x - mx)) < 50) { if (w->x < mx) w->dir = -1; else w->dir = 1; }
            w->x = (s16)(w->x + sub_step(&w->fx, (s16)(w->dir * 18)));
        }
        if (w->x < -12 || w->x > 172) w->on = 0;
    }
}
static void vehicles_tick(void) {
    const LEVEL *L;
    s16 dx;
    L = &levels[level];
    /* ground: a jeep or a tank */
    if (!car.on && (L->jeeps || L->tanks)) {
        car_t++;
        if (car_t > (u16)(700U - (u16)loop * 100U)) {
            car_t = 0;
            car.on = 1; car.t = 0; car.fx = 0;
            car.type = 0;
            if (L->tanks && (!L->jeeps || (rand16() & 1U))) car.type = 1;
            car.hp = (u8)(2 + (u16)car.type * 2 + loop);
            if (mx > 80) { car.x = -16; car.dir = 1; } else { car.x = 176; car.dir = -1; }
        }
    }
    if (car.on) {
        car.t++;
        dx = (s16)(mx - car.x);
        if (absv(dx) > 56) car.x = (s16)(car.x + sub_step(&car.fx, (s16)(car.dir * (16 - (u16)car.type * 8))));
        else {
            if (dx < 0) car.dir = -1; else car.dir = 1;
            if (car.type == 0 && (car.t % 40U) == 0) fire_at((s16)(car.x + car.dir * 4), (s16)(STREET_Y - 14), 0, 22);
            if (car.type == 1 && (car.t % 90U) == 0) fire_at((s16)(car.x + car.dir * 14), (s16)(STREET_Y - 10), 1, 28);
        }
        if (car.x < -24 || car.x > 184) car.on = 0;
    }
    /* air: the helicopter */
    if (!heli.on && L->choppers) {
        heli_t++;
        if (heli_t > (u16)(900U / L->choppers)) {
            heli_t = 0;
            heli.on = 1; heli.down = 0; heli.t = 0; heli.fx = 0; heli.fy = 0; heli.hp = 1;
            heli.y = (s16)(30 + (rand16() & 31U));
            if (rand16() & 1U) { heli.x = -20; heli.dir = 1; } else { heli.x = 180; heli.dir = -1; }
        }
    }
    if (heli.on) {
        heli.t++;
        if (heli.down) {
            /* spinning down */
            heli.y = (s16)(heli.y + sub_step(&heli.fy, (s16)((u16)heli.t * 2U)));
            heli.x = (s16)(heli.x + heli.dir);
            if (heli.y >= STREET_Y - 4) { heli.on = 0; boom(heli.x, (s16)(STREET_Y - 8), 4); boom((s16)(heli.x - 8), (s16)(STREET_Y - 4), 4); sfx(SFX_CRUNCH); }
        } else {
            dx = (s16)((mx + heli.dir * -50) - heli.x);
            heli.x = (s16)(heli.x + sub_step(&heli.fx, clampv(dx, -12, 12)));
            heli.y = (s16)(heli.y + sub_step(&heli.fy, clampv((s16)((my - 50) - heli.y), -8, 8)));
            heli.y = clampv(heli.y, 24, 100);
            if (mx < heli.x) heli.dir = -1; else heli.dir = 1;
            if ((heli.t % 70U) == 35U) fire_at((s16)(heli.x + heli.dir * 8), heli.y, 0, 22);
        }
    }
}
static void shots_tick(void) {
    u8 i;
    SHOT *s;
    for (i = 0; i < S_MAX; i++) {
        s = &sh[i];
        if (!s->on) continue;
        s->t++;
        s->x = (s16)(s->x + sub_step(&s->fx, s->vx));
        s->y = (s16)(s->y + sub_step(&s->fy, s->vy));
        if (s->t > 200 || s->x < -4 || s->x > 164 || s->y < 8 || s->y > 150) { s->on = 0; continue; }
        if (mon_hit(s->x, s->y)) { s->on = 0; if (s->type) hurt(8); else hurt(3); }
    }
}
static void fx_tick(void) {
    u8 i;
    for (i = 0; i < FX_MAX; i++) if (fx[i].t) { fx[i].t++; if (fx[i].t > 15) fx[i].t = 0; }
}
static void buildings_tick(void) {
    u8 i, k, all_down;
    BUILDING *b;
    all_down = 1;
    for (i = 0; i < nb; i++) {
        b = &bld[i];
        if (b->alive && !is_deck(i)) all_down = 0;
        if (!b->sink_t) continue;
        all_down = 0;
        b->sink_t++;
        if ((b->sink_t & 7U) == 0) {
            b->sink++;
            for (k = 0; k < 2; k++)
                boom((s16)(b_x0(i) + (s16)(rand16() % ((u16)b->w * 8U))), (s16)(STREET_Y - 4 - (s16)(rand16() & 7U)), 5);
            if (b_roof_row(i) >= STREET_ROW) {
                b->alive = 0; b->sink_t = 0;
                if (has_deck && !is_deck(i)) {
                    /* the cables on that side go too */
                    u8 x, y, x0;
                    x0 = 0;
                    if (b->col > 9) x0 = 10;
                    for (y = 0; y < STREET_ROW; y++)
                        for (x = x0; x < x0 + 10; x++)
                            if (cable_map[(u16)y * 20 + x]) {
                                if (sky0_map[(u16)y * 20 + x]) MAP2[(u16)y * 32 + x] = (u16)(SKY_BASE + sky0_map[(u16)y * 20 + x]);
                                else MAP2[(u16)y * 32 + x] = 0;
                            }
                }
            }
            redraw_building(i);
            if ((st == S_ROOF || st == S_CLIMB) && on_b == i) { st = S_AIR; mvy = 0; }
        }
    }
    if (all_down && mode == G_PLAY) { mode = G_CLEAR; mode_tk = 0; }
}

/* ---------------------------------------------------------------- HUD and drawing */
static void hud(u8 force) {
    char b[8];
    u8 x;
    if (force) {
        for (x = 0; x < 20; x++) MAP1[x] = (u16)(UI_BASE + T_PANEL);
        put_text(0, 0, "HP", P1_HI);
        put_text(8, 0, mon_name[mon], P1_DIM);
    }
    if (force || hp != hud_hp) {
        hud_hp = hp;
        if (hp < 30) put_bar(2, 0, hp, HP_MAX, 6, P1_RED); else put_bar(2, 0, hp, HP_MAX, 6, P1_HI);
    }
    if (force || score != hud_score) {
        hud_score = score;
        num_str(b, score, 5); b[5] = '0'; b[6] = 0;
        put_text(14, 0, b, P1_TEXT);
    }
}
static void draw_world(void) {
    u8 i, k, f;
    s16 x, y;
    OCCUPANT *o;
    BUILDING *b;
    spn = 0;
    if (mode != G_DEFEAT && mode != G_OVER) {
        draw_monster();
        if (act == A_EAT) {
            /* dinner, in hand */
            draw_sf(SF_P_HELD, (s16)(mx + face * 8), (s16)(my + G->grab_y + 6), (u8)(SP_P0 + hold_pal), 1);
            if (act_t < 12) spr(FX_BASE + FX_HEART, (s16)(mx + face * 4 - 4), (s16)(my + G->top - 12), SP_SHOT, 0);
        }
    } else if (mode == G_DEFEAT) {
        if (mode_tk < 120) draw_monster();
        else draw_sf((u8)(SF_SURV0 + ((mode_tk >> 3) & 1U)), surv_x, my, SP_SURV, face);
    }
    if (heli.on) {
        if (heli.down) draw_sf(SF_HELI_DOWN, heli.x, (s16)(heli.y + 8), SP_VEH, heli.dir);
        else draw_sf((u8)(SF_HELI0 + ((heli.t >> 1) % 3U)), heli.x, (s16)(heli.y + 4), SP_VEH, heli.dir);
    }
    if (car.on) {
        if (car.type) draw_sf((u8)(SF_TANK0 + ((car.t >> 5) & 1U)), car.x, (s16)(STREET_Y + 2), SP_VEH, car.dir);
        else draw_sf((u8)(SF_JEEP0 + ((car.t >> 2) & 1U)), car.x, (s16)(STREET_Y + 2), SP_VEH, car.dir);
    }
    for (i = 0; i < S_MAX; i++)
        if (sh[i].on) spr((u16)(FX_BASE + sh[i].type), (s16)(sh[i].x - 4), (s16)(sh[i].y - 4), SP_SHOT, 0);
    rot++;
    if (rot >= W_MAX) rot = 0;
    for (k = 0; k < W_MAX; k++) {
        i = (u8)(k + rot); if (i >= W_MAX) i = (u8)(i - W_MAX);
        o = &occ[i];
        if (!o->on) continue;
        b = &bld[o->b];
        x = (s16)((u16)(b->col + o->c % b->w) << 3);
        y = (s16)((u16)(b_roof_row(o->b) + 1 + o->c / b->w) << 3);
        if (o->type) f = (u8)(SF_P_SOLDIER + (u8)((o->t & 127U) > 56U && (o->t & 127U) < 72U));
        else f = SF_P_PANIC;
        draw_sf_top(f, x, (s16)(y - 1), (u8)(SP_P0 + o->pal));
    }
    for (i = 0; i < P_MAX; i++)
        if (wk[i].on) {
            if (wk[i].type) f = (u8)(SF_P_SOLDIER + (u8)((wk[i].t & 63U) > 28U && (wk[i].t & 63U) < 40U));
            else f = (u8)(SF_P_PANIC + 0 * ((wk[i].t >> 3) & 1U));
            if (!wk[i].type && (wk[i].t & 8U)) f = SF_P_WALK_A;
            draw_sf(f, wk[i].x, (s16)(STREET_Y + 1), (u8)(SP_P0 + wk[i].pal), wk[i].dir);
        }
    for (i = 0; i < FX_MAX; i++)
        if (fx[i].t) {
            if (fx[i].kind == 4) {
                f = FX_BIG; if (fx[i].t > 10) f = FX_BOOM1;
                spr((u16)(FX_BASE + f), (s16)(fx[i].x - 8), (s16)(fx[i].y - 8), SP_FX, 0);
                spr((u16)(FX_BASE + f), fx[i].x, (s16)(fx[i].y - 8), SP_FX, 0x80);
            } else if (fx[i].kind == 5) {
                f = FX_DUST; if (fx[i].t > 8) f = FX_DUST2;
                spr((u16)(FX_BASE + f), (s16)(fx[i].x - 4), (s16)(fx[i].y - 4 - (s16)(fx[i].t >> 1)), SP_FX, 0);
            } else {
                f = FX_BOOM0; if (fx[i].t > 6) f = FX_DEBRIS;
                spr((u16)(FX_BASE + f), (s16)(fx[i].x - 4), (s16)(fx[i].y - 4 + (s16)(fx[i].t >> 2)), SP_FX, 0);
            }
        }
    spr_end();
}

/* ---------------------------------------------------------------- levels */
static void set_level_pals(void) {
    const u16 *t;
    t = tod_pal[levels[level].tod];
    R_BGPAL = t[0];
    set_pal(PAL2, P2_SKY, 0, t[1], t[2], t[3]);
    if (levels[level].bridge) set_pal(PAL2, P2_STREET, 0, 0x0B63, 0x0D96, 0x0FDB);      /* the bay */
    else set_pal(PAL2, P2_STREET, 0, 0x0555, 0x0777, 0x0ADD);                           /* road, kerb, lane marks */
    set_pal(PAL2, P2_CABLE, 0, 0x013B, 0x024D, 0x035F);
    set_pal(PAL1, P1_B0, 0, 0x089B, 0x0567, t[4]);          /* stone */
    set_pal(PAL1, P1_B0 + 1, 0, 0x046A, 0x0236, t[4]);      /* brick */
    set_pal(PAL1, P1_B0 + 2, 0, 0x0A99, 0x0666, t[4]);      /* concrete */
    set_pal(PAL1, P1_GIRDER, 0, 0x013C, 0x0118, 0x024F);    /* red girders */
}
static void start_level(void) {
    const LEVEL *L;
    u8 i, k, x, y, c, dense;
    BUILDING *b;
    L = &levels[level];
    hide_all();
    for (k = 0; k < W_MAX; k++) occ[k].on = 0;
    for (k = 0; k < P_MAX; k++) wk[k].on = 0;
    for (k = 0; k < S_MAX; k++) sh[k].on = 0;
    for (k = 0; k < FX_MAX; k++) fx[k].t = 0;
    car.on = 0; heli.on = 0; car_t = 0; heli_t = 300; spawn_t = 0;
    /* the buildings */
    nb = L->nb; has_deck = L->bridge;
    for (i = 0; i < nb; i++) {
        b = &bld[i];
        b->col = L->b[i].col; b->w = L->b[i].w; b->f = L->b[i].floors;
        b->alive = 1; b->sink = 0; b->sink_t = 0; b->holes = 0; b->cracks = 0;
        b->pal = (u8)(i % 3U);
        if (L->bridge) b->pal = 3;
        for (c = 0; c < (u8)(b->w * b->f); c++) {
            x = (u8)(c % b->w);
            b->cell[c] = 0;
            if (b->w == 2 || (x & 1U) == 1U || (rand16() & 3U) == 0) b->cell[c] = 1;
            if (L->bridge) b->cell[c] = 0;
        }
    }
    if (has_deck) {
        b = &bld[nb];
        b->col = 0; b->w = 20; b->f = 1; b->alive = 1; b->sink = 0; b->sink_t = 0; b->holes = 0; b->cracks = 0; b->pal = 3;
        for (c = 0; c < 20; c++) b->cell[c] = 0;
        nb++;
    }
    /* plane 2: skyline (or the bay and its bridge cables), the street */
    dense = (u8)(level >= 3 && !L->bridge);
    for (k = 0; k < 8; k++) TRAM[k] = 0;
    if (dense) InstallTileSetAt((const unsigned short (*)[8])sky1_tiles, (u16)(N_SKY1 * 8), SKY_BASE);
    else InstallTileSetAt((const unsigned short (*)[8])sky0_tiles, (u16)(N_SKY0 * 8), SKY_BASE);
    if (L->bridge) InstallTileSetAt((const unsigned short (*)[8])cable_tiles, (u16)(N_CABLE * 8), (u16)(SKY_BASE + N_SKY0));
    for (y = 0; y < 32; y++)
        for (x = 0; x < 32; x++) { MAP2[(u16)y * 32 + x] = 0; MAP1[(u16)y * 32 + x] = (u16)(UI_BASE + T_BLANK); }
    for (y = 1; y < STREET_ROW; y++)
        for (x = 0; x < 20; x++) {
            if (dense) c = sky1_map[(u16)y * 20 + x]; else c = sky0_map[(u16)y * 20 + x];
            if (c) MAP2[(u16)y * 32 + x] = (u16)(SKY_BASE + c);
            if (L->bridge && cable_map[(u16)y * 20 + x])
                MAP2[(u16)y * 32 + x] = (u16)((SKY_BASE + N_SKY0 + cable_map[(u16)y * 20 + x]) | ((u16)P2_CABLE << 9));
        }
    for (x = 0; x < 20; x++) {
        if (L->bridge) {
            MAP2[(u16)STREET_ROW * 32 + x] = (u16)((STR_BASE + ST_WATER) | ((u16)P2_STREET << 9));
            MAP2[(u16)(STREET_ROW + 1) * 32 + x] = (u16)((STR_BASE + ST_WATER) | ((u16)P2_STREET << 9));
        } else {
            MAP2[(u16)STREET_ROW * 32 + x] = (u16)((STR_BASE + ST_ROAD) | ((u16)P2_STREET << 9));
            MAP2[(u16)(STREET_ROW + 1) * 32 + x] = (u16)((STR_BASE + ST_LANE) | ((u16)P2_STREET << 9));
        }
    }
    set_level_pals();
    for (y = 1; y < STREET_ROW; y++) redraw_row(y);
    /* the monster drops in */
    mx = 24; my = STREET_Y; st = S_STREET; face = 1; mvy = 0; mfx = 0; mfy = 0;
    hp = HP_MAX; act = A_ROAR; act_t = 50; invul = 0;
    hud(1);
    put_centre(6, L->name, P1_HI);
    put_centre(7, L->kind, P1_DIM);
    sfx(SFX_ROAR);
    mode = G_INTRO; mode_tk = 0;
}

/* ---------------------------------------------------------------- screens */
static void sprite_pals(void) {
    u8 k;
    set_pal(SPAL, SP_MON, 0, mon_pal[mon][0], mon_pal[mon][1], mon_pal[mon][2]);
    set_pal(SPAL, SP_SURV, 0, surv_pal[mon][0], surv_pal[mon][1], surv_pal[mon][2]);
    set_pal(SPAL, SP_VEH, 0, veh_pal[0], veh_pal[1], veh_pal[2]);
    for (k = 0; k < 4; k++) set_pal(SPAL, (u8)(SP_P0 + k), 0, people_pal[k][0], people_pal[k][1], people_pal[k][2]);
    set_pal(SPAL, SP_FX, 0, 0x0CCC, 0x00AF, 0x00FF);
    set_pal(SPAL, SP_SHOT, 0, 0x0FFF, 0x0CCC, 0x044F);
    set_pal(SPAL, SP_FLASH, 0, 0x0FFF, 0x0FFF, 0x0FFF);
}
static void blank_screen(void) {
    u16 k;
    for (k = 0; k < 32 * 32; k++) { MAP2[k] = 0; MAP1[k] = (u16)(UI_BASE + T_BLANK); }
    nb = 0; has_deck = 0;
    hide_all();
    R_BGPAL = 0x0100;
}
static void go_title(void) {
    blank_screen();
    mode = G_TITLE; mode_tk = 0;
    put_centre(3, "DEMOLITION!", P1_RED);
    put_centre(5, "THREE MONSTERS. TEN CITIES.", P1_DIM);
    put_centre(17, "STUDIO SO NOT KANSAI", P1_DIM);
}
static void title_frame(void) {
    if ((mode_tk & 31U) == 0) { if (mode_tk & 32U) put_centre(14, "PRESS A", P1_TEXT); else clear_row(14); }
    if (press & J_A) {
        sfx(SFX_OK);
        blank_screen();
        mode = G_PICK; mode_tk = 0; pick = mon;
        put_centre(2, "PICK YOUR MONSTER", P1_HI);
        put_centre(15, mon_name[mon], P1_TEXT);
        put_text(3, 15, "<", P1_DIM); put_text(16, 15, ">", P1_DIM);
    }
}
static void pick_frame(void) {
    if (press & (J_LEFT | J_RIGHT)) {
        if (press & J_RIGHT) { mon++; if (mon > 2) mon = 0; }
        else { if (mon == 0) mon = 2; else mon--; }
        G = &mon_geom[mon]; mshown = 0xFF; sprite_pals();
        clear_row(15); put_centre(15, mon_name[mon], P1_TEXT);
        put_text(3, 15, "<", P1_DIM); put_text(16, 15, ">", P1_DIM);
        sfx(SFX_MOVE);
    }
    if (press & J_A) { sfx(SFX_OK); level = 0; loop = 0; score = 0; start_level(); }
}
static void intro_frame(void) {
    monster_tick();
    if (mode_tk > 100) { clear_row(6); clear_row(7); mode = G_PLAY; mode_tk = 0; }
}
static void play_tick(void) {
    monster_tick();
    occupants_tick();
    walkers_tick();
    vehicles_tick();
    shots_tick();
    buildings_tick();
    fx_tick();
}
static void clear_frame(void) {
    fx_tick();
    if (mode_tk == 1) { put_centre(6, "CITY FLATTENED", P1_HI); sfx(SFX_CLEAR); act = A_ROAR; act_t = 60; }
    if (act) { act_t--; if (act_t == 0) act = A_NONE; }
    if (act == A_ROAR) mframe = MF_ROAR; else mframe = MF_STAND;
    if (mode_tk > 180) {
        level++;
        if (level >= N_LEVELS) {
            blank_screen();
            mode = G_END; mode_tk = 0;
            return;
        }
        start_level();
    }
}
static void defeat_frame(void) {
    /* stagger, shrink, and walk off as a person */
    if (mode_tk == 1) { invul = 0; act = A_NONE; }
    fx_tick();
    if (mode_tk < 30) mframe = MF_HURT;
    else if (mode_tk < 60) mframe = MF_SHRINK;
    else if (mode_tk < 90) mframe = (u8)(MF_SHRINK + 1);
    else if (mode_tk < 120) mframe = (u8)(MF_SHRINK + 2);
    if (st != S_STREET) {
        mvy = (s16)(mvy + 4); my = (s16)(my + sub_step(&mfy, mvy));
        if (my >= STREET_Y) { my = STREET_Y; st = S_STREET; }
    }
    if (mode_tk == 120) { surv_x = mx; if (mx < 80) face = -1; else face = 1; }
    if (mode_tk > 120) {
        surv_x = (s16)(surv_x + face);
        if (surv_x < -8 || surv_x > 168) {
            mode = G_OVER; mode_tk = 0;
            put_centre(6, "CONTINUE?", P1_HI);
            put_centre(8, "A: YES", P1_TEXT);
            put_centre(9, "OPTION: NO", P1_DIM);
        }
    }
}
static void over_frame(void) {
    if (mode_tk < 20) return;
    if (press & J_A) {
        clear_row(6); clear_row(8); clear_row(9);
        hp = HP_MAX; mx = 80; my = 20; st = S_AIR; mvy = 0; act = A_NONE; invul = 90;
        if (score > 500) score = (u16)(score - 500U); else score = 0;
        mode = G_PLAY; mode_tk = 0;
        hud(1);
    } else if (press & J_OPTION) go_title();
}
static void end_frame(void) {
    char b[8];
    if (mode_tk == 2) {
        sfx(SFX_CLEAR);
        put_centre(3, "TEN CITIES", P1_HI);
        put_centre(4, "FLATTENED", P1_HI);
        num_str(b, score, 5); b[5] = '0'; b[6] = 0;
        put_centre(8, "SCORE", P1_DIM);
        put_centre(9, b, P1_TEXT);
        put_centre(13, "AGAIN, HARDER", P1_RED);
        put_centre(15, "PRESS A", P1_TEXT);
    }
    mframe = MF_ROAR; mx = 80; my = 136;
    if (mode_tk > 200 && (press & J_A)) { if (loop < 8) loop++; level = 0; start_level(); }
}

/* ---------------------------------------------------------------- setup and the loop */
static void load_gfx(void) {
    u8 i;
    const char *fc;
    u16 k;
    for (k = 0; k < 8; k++) TRAM[k] = 0;
    InstallTileSetAt((const unsigned short (*)[8])ui_tiles, (u16)(N_UI * 8), UI_BASE);
    InstallTileSetAt((const unsigned short (*)[8])fx_tiles, (u16)(N_FX * 8), FX_BASE);
    InstallTileSetAt((const unsigned short (*)[8])bld_tiles, (u16)(N_BT * 8), BLD_BASE);
    InstallTileSetAt((const unsigned short (*)[8])street_tiles, 32, STR_BASE);
    InstallTileSetAt((const unsigned short (*)[8])st_tiles, (u16)(N_ST * 8), ST_BASE);
    set_pal(PAL1, P1_TEXT, 0, 0x0FFF, 0x0100, 0x0333);
    set_pal(PAL1, P1_HI, 0, 0x08CE, 0x0100, 0x0333);
    set_pal(PAL1, P1_RED, 0, 0x034F, 0x0100, 0x0333);
    set_pal(PAL1, P1_DIM, 0, 0x0888, 0x0100, 0x0222);
    sprite_pals();
    R_BGPAL = 0x0100;
    R_BGCTL = 0x80;
    fc = FONT_CHARS;
    k = 0;
    for (i = 0; fc[i]; i++) if (fc[i] == ' ') k = i;
    for (i = 0; i < 64; i++) char_tile[i] = (u8)k;
    for (i = 0; fc[i]; i++) char_tile[((u8)fc[i] - 32) & 63] = i;
}
static void pause_info(void) {
    char b[20];
    put_centre(6, "PAUSE", P1_TEXT);
    b[0] = 'F'; b[1] = 'P'; b[2] = 'S'; b[3] = ' ';
    b[4] = (char)('0' + fps / 10U); b[5] = (char)('0' + fps % 10U); b[6] = 0;
    put_centre(8, b, P1_DIM);
    b[0] = 'C'; b[1] = 'P'; b[2] = 'U'; b[3] = ' ';
    num_str(b + 4, cpu_avg, 3);
    b[7] = ' '; b[8] = 'P'; b[9] = 'E'; b[10] = 'A'; b[11] = 'K'; b[12] = ' ';
    num_str(b + 13, cpu_peak, 3);
    put_centre(9, b, P1_DIM);
}

void main(void) {
    u8 vb, now, el, i, line0, f;
    u16 used;
    InitNGPC();
    CpuSpeed(0);
    SysSetSystemFont();
    ClearScreen(SCR_1_PLANE);
    ClearScreen(SCR_2_PLANE);
    rnd = 0xD00DU;
    mon = 0; G = &mon_geom[0];
    load_gfx();
    sound_init();
    level = 0; loop = 0; paused = 0; score = 0; nb = 0; has_deck = 0;
    spn_last = 64; mbuf = 0; mshown = 0xFF; hp = HP_MAX;
    go_title();
    prev = 0;
    vb = VBCounter;
    while (1) {
        while (VBCounter == vb) ;
        now = VBCounter;
        el = (u8)(now - vb);
        vb = now;
        line0 = R_RASV;
        if (el > 2) el = 2;
        sfx_flush();
        for (i = 0; i < el; i++) {
            pad = JOYPAD;
            press = (u8)(pad & (u8)~prev);
            prev = pad;
            rand16();
            if (mode == G_PLAY && (press & J_OPTION)) {
                paused = (u8)(paused ^ 1U);
                if (paused) pause_info(); else { clear_row(6); clear_row(8); clear_row(9); }
            }
            if (paused) continue;
            mode_tk++;
            if (mode == G_TITLE) title_frame();
            else if (mode == G_PICK) pick_frame();
            else if (mode == G_INTRO) intro_frame();
            else if (mode == G_PLAY) play_tick();
            else if (mode == G_CLEAR) clear_frame();
            else if (mode == G_DEFEAT) defeat_frame();
            else if (mode == G_OVER) over_frame();
            else if (mode == G_END) end_frame();
        }
        if (mode == G_TITLE || mode == G_PICK || mode == G_END) {
            spn = 0;
            if (mode == G_PICK) { mx = 80; my = 110; face = 1; mframe = MF_STAND; if ((mode_tk & 63U) < 16U) mframe = MF_ROAR; draw_monster(); }
            if (mode == G_END) { face = 1; draw_monster(); }
            spr_end();
        } else {
            draw_world();
            hud(0);
        }
        frames_drawn++;
        fps_n++;
        fps_vb = (u8)(fps_vb + el);
        if (fps_vb >= 60) { fps = fps_n; fps_n = 0; fps_vb = 0; }
        if (!paused) {
            f = (u8)(VBCounter - now);
            used = (u16)((u16)f * 199U + (u16)R_RASV);
            if (used >= line0) used = (u16)(used - line0); else used = 0;
            used = (u16)((u32)used * 100UL / 199UL);
            load_sum = (u16)(load_sum + used);
            if (used > load_pk) load_pk = used;
            load_n++;
            if (load_n >= 32) { cpu_avg = (u16)(load_sum >> 5); cpu_peak = load_pk; load_sum = 0; load_pk = 0; load_n = 0; }
        }
    }
}
