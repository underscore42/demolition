/* sound.h - DEMOLITION! sound effects (Studio So Not Kansai) */
#ifndef SOUND_H
#define SOUND_H
#include "ngpc.h"
#include "library.h"

#define SFX_PUNCH     1    /* a fist hits a wall */
#define SFX_SMASH     2    /* a window goes / a hole opens */
#define SFX_CRUNCH    3    /* a vehicle crushed */
#define SFX_COLLAPSE  4    /* a building comes down */
#define SFX_GULP      5    /* dinner */
#define SFX_ROAR      6
#define SFX_GUN       7    /* soldiers, jeep, chopper */
#define SFX_SHELL     8    /* the tank */
#define SFX_HURT      9
#define SFX_JUMP     10
#define SFX_MOVE     11
#define SFX_OK       12
#define SFX_CLEAR    13    /* city flattened */
#define SFX_SHRINK   14    /* defeat */
#define N_SFX        14

void sound_init(void);
void sfx(u8 id);
void sfx_flush(void);
#endif
