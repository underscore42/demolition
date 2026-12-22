/* sim-only, appended to main.c */
#include <string.h>
void dbg_state(char *b) {
    u8 i, nbl = 0, ns = 0, no = 0;
    for (i = 0; i < nb; i++) if (bld[i].alive) nbl++;
    for (i = 0; i < S_MAX; i++) if (sh[i].on) ns++;
    for (i = 0; i < W_MAX; i++) if (occ[i].on) no++;
    sprintf(b, "mode%u lvl%u drawn%u pad%02x face%d | mon %3d,%3d st%u act%u hp%3u | bld %u/%u | win %u shots %u car%u heli%u | spr %2u | score %u",
        mode, level, frames_drawn, pad, face, mx, my, st, act, hp, nbl, nb, no, ns, car.on, heli.on, spn_last, score);
}
static int env_i(const char *n, int d) { const char *e = getenv(n); return e ? atoi(e) : d; }
/* AUTO=1: climb the nearest standing building and punch it down; swat what comes near.
   GOD=1 keeps HP up. LEVEL=n starts there. MON=0..2 picks the monster. */
int dbg_auto_pad(int vb) {
    static int pm = -1, target = -1, side = 1;
    int i, best = -1, bd = 999, keys = 0;
    if (mode != pm) { printf("MODE %d -> %u at vb %d (level %u)\n", pm, mode, vb, level); pm = mode; target = -1; }
    if (mode == G_TITLE) return (vb % 30 < 2) ? J_A : 0;
    if (mode == G_PICK) {
        if (env_i("MON", 0) && mon != env_i("MON", 0)) return (vb % 10 < 2) ? J_RIGHT : 0;
        if (env_i("LEVEL", 0) && vb % 30 == 1) { level = (u8)(env_i("LEVEL", 1) - 1); }
        return (vb % 30 < 2) ? J_A : 0;
    }
    if (mode == G_INTRO && env_i("LEVEL", 0) && level != env_i("LEVEL", 1) - 1 && level == 0) { level = (u8)(env_i("LEVEL", 1) - 1); start_level(); return 0; }
    if (mode == G_OVER) return (vb % 30 < 2) ? J_A : 0;
    if (mode != G_PLAY) return 0;
    if (env_i("GOD", 0)) hp = HP_MAX;
    /* pick the nearest standing building */
    for (i = 0; i < nb; i++) {
        int c;
        if (!bld[i].alive || bld[i].sink_t || is_deck((u8)i)) continue;
        c = (b_x0((u8)i) + b_x1((u8)i)) / 2;
        if (abs(c - mx) < bd) { bd = abs(c - mx); best = i; }
    }
    if (best < 0) return 0;
    if (act) return 0;
    /* swat the helicopter if it's close */
    if (heli.on && !heli.down && abs(heli.x - mx) < 20 && heli.y < my - 20) return (vb & 1) ? (J_UP | J_A) : 0;
    if (car.on && st == S_STREET && abs(car.x - mx) < 30) {
        if ((car.x < mx && face > 0) || (car.x > mx && face < 0)) return (car.x < mx) ? J_LEFT : J_RIGHT;
        return (vb & 1) ? J_A : 0;
    }
    if (st == S_AIR) return 0;
    /* aim at the lowest cell of that building that isn't a hole yet */
    {
        BUILDING *bb = &bld[best];
        int c, cr = -1, ccol = 0, tmx, tmy, tface, r0 = b_roof_row((u8)best);
        for (c = bb->w * bb->f - 1; c >= 0; c--) if (bb->cell[c] < 3) { cr = c / bb->w; ccol = c % bb->w; break; }
        if (cr < 0) return 0;
        tmy = (r0 + 1 + cr) * 8 + 4 + 12;
        if (tmy > STREET_Y) tmy = STREET_Y;
        tface = 1; tmx = (bb->col + ccol) * 8 + 4 - 6;
        if (tmx < b_x0((u8)best) - 4) { tface = -1; tmx = (bb->col + ccol) * 8 + 4 + 6; }
        if (st != S_CLIMB) {
            if (st == S_ROOF) { if (mx < tmx - 2) return J_RIGHT; if (mx > tmx + 2) return J_LEFT; return J_DOWN; }
            /* a ground-floor cell: punch it from the street */
            if ((r0 + 1 + cr) == STREET_ROW - 1) {
                int gx = (bb->col + ccol) * 8 + 4 - 8 * tface;
                if (gx < 14) { tface = -1; gx = (bb->col + ccol) * 8 + 12; }
                if (gx > 146) { tface = 1; gx = (bb->col + ccol) * 8 - 4; }
                if (mx < gx - 3) return J_RIGHT;
                if (mx > gx + 3) return J_LEFT;
                if (face != tface) return tface > 0 ? J_RIGHT : J_LEFT;
                return (vb & 1) ? (J_DOWN | J_A) : 0;
            }
            if (mx < tmx - 2) return J_RIGHT;
            if (mx > tmx + 2) return J_LEFT;
            return J_UP;
        }
        if (my > tmy + 2) return J_UP;
        if (my < tmy - 2) return J_DOWN;
        if (mx < tmx - 3) return J_RIGHT;
        if (mx > tmx + 3) return J_LEFT;
        if (face != tface) return tface > 0 ? J_RIGHT : J_LEFT;
        return (vb & 1) ? J_A : 0;
    }
    return keys;
}
