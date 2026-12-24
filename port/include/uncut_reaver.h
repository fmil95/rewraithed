#ifndef PORT_UNCUT_REAVER_H
#define PORT_UNCUT_REAVER_H

#include "common.h"

/* -uncut: the elements of the Soul Reaver (port/src/uncut_reaver.c) */
#define REAVER_FIRST 3 /* Sunlight */
#define REAVER_LAST 8  /* Sound */
#define REAVER_BIT(n) (1UL << ((n) + 9)) /* of a reaver in Raziel's abilities and debugRazielFlags2 */
/* April's bit of Raziel's abilities. The release has no use for it */
#define ABILITY_AMPLIFIED_REAVER 0x200

/* Each hit on `target` kills: the amplified Reaver, but not on a boss */
int port_uncut_reaver_amplified(Instance *target);

/* the power of a hit (REAVER.c), and what it does to a monster (MONMSG.c, MONSTER.c, MONLIB.c) */
long port_uncut_reaver_power(long number, long power, Instance *target);
int port_uncut_reaver_hit(Instance *instance, evMonsterHitData *data, int *fatal, int *damage);
int port_uncut_bolt_shatters(Instance *instance, evMonsterHitData *data);

/* a death by Sound, from the hit to the shatter */
#define PORT_SOUND_DEATH_MS 1000
int port_uncut_sound_death(Instance *instance);
void port_uncut_sound_dying(Instance *instance);
int port_uncut_sound_shatters(Instance *instance);
void port_uncut_sound_end(Instance *instance);

/* how near Raziel must be to a source of an element (SENSES.c) */
PhysObInteractProperties *port_uncut_source_reach(PhysObInteractProperties *source);

void port_uncut_reaver_colors(Instance *reaver);

/* the pictures in the pause screen (HUD_Draw, port/src/uncut_reaver_icons.c) */
void port_uncut_reaver_hud(void);

#endif
