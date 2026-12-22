/* sound.c - DEMOLITION! sound effects. One new effect a frame (the Z80 mailbox);
 * sfx() keeps the most important request, sfx_flush() sends it in V-blank.
 * Channels 1 and 2 only. Tone ~ 96000 / tone Hz; a positive step falls.
 * The table MUST be const (the startup never copies initialised RAM data). */
#include "sound.h"

static const SOUNDEFFECT game_sounds[N_SFX] = {
 /*      Ch Len Rpt  Tone   Step  TSpd OWB  TLo    THi   Vol VS VSpd OWB VLo VHi */
 /* 1 PUNCH  */ { 2,  5, 0, 0x01C0,0x0070,1,0, 0x01C0,0x03FF, 12,3,1,0,0,15 },
 /* 2 SMASH  */ { 2,  6, 0, 0x0040,0x0030,1,1, 0x0030,0x0100, 13,2,1,0,0,15 },
 /* 3 CRUNCH */ { 2, 12, 0, 0x0030,0x0006,2,0, 0x0010,0x0080, 15,1,2,0,0,15 },
 /* 4 COLLAPSE*/{ 2, 40, 0, 0x0300,0x0008,1,0, 0x0300,0x03FF, 15,1,3,0,0,15 },
 /* 5 GULP   */ { 1,  8, 0, 0x0200,0x0040,1,1, 0x0180,0x0300, 13,2,1,0,0,15 },
 /* 6 ROAR   */ { 2, 24, 0, 0x0380,0x0010,1,1, 0x0300,0x03FF, 15,1,2,0,0,15 },
 /* 7 GUN    */ { 1,  2, 0, 0x0090,0x0010,1,0, 0x0090,0x00C0,  8,4,1,0,0,15 },
 /* 8 SHELL  */ { 2,  8, 0, 0x0100,0x0020,2,0, 0x0080,0x0380, 13,2,2,0,0,15 },
 /* 9 HURT   */ { 2,  8, 0, 0x0100,0x0020,2,0, 0x0080,0x0380, 14,2,2,0,0,15 },
 /*10 JUMP   */ { 1,  4, 0, 0x0100,0x0020,1,0, 0x0100,0x0200, 10,3,1,0,0,15 },
 /*11 MOVE   */ { 1,  2, 0, 0x0180,0x0040,1,0, 0x0180,0x0200,  9,4,1,0,0,15 },
 /*12 OK     */ { 1,  5, 0, 0x00C0,0x0020,1,1, 0x00A0,0x00E0, 13,2,1,0,0,15 },
 /*13 CLEAR  */ { 1, 24, 0, 0x00A0,0x0008,2,1, 0x0070,0x00C0, 15,1,2,1,6,15 },
 /*14 SHRINK */ { 1, 40, 0, 0x0080,0x0004,1,0, 0x0080,0x0200, 13,1,4,0,0,15 }
};
static const u8 prio[N_SFX + 1] = { 0, 3, 5, 6, 9, 7, 8, 1, 4, 6, 2, 3, 4, 9, 9 };
static u8 pending;

void sound_init(void) {
    InstallSoundDriver();
    InstallSounds(game_sounds, N_SFX);
    pending = 0;
}
void sfx(u8 id) {
    if (id == 0 || id > N_SFX) return;
    if (pending == 0 || prio[id] >= prio[pending]) pending = id;
}
void sfx_flush(void) {
    if (pending) { PlaySound(pending); pending = 0; }
}
