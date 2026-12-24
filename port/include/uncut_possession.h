#ifndef PORT_UNCUT_POSSESSION_H
#define PORT_UNCUT_POSSESSION_H

#include "common.h"

/* -uncut: Raziel's possession ability (port/src/uncut_possession.c) */

/* game commands (GAMEPAD's translation of the pad) */
#define CMD_TELEKINESIS 0x0010  /* Triangle */
#define CMD_ATTACK      0x0020  /* Square */
#define CMD_FEED        0x0040  /* Circle */
#define CMD_AIM         0x0C00  /* L2 + R2 */

#define STAYS_AWAKE     0x80    /* flags2: also far from the camera (INSTANCE_DeactivateFarInstances) */

#define SOUL_BLUE       0x802020    /* blue, green, red: the shield and the bolt's ring */

/* The living monster with this introUniqueID, or NULL */
Instance *port_uncut_living_monster(long id);

/* The monster that Raziel aims at, or NULL */
Instance *port_uncut_aimed_monster(void);

/* The bolt arrives: Raziel leaves his body for `monster` */
void port_uncut_possess(Instance *monster);

/* 1 while Raziel is out of his body */
int port_uncut_raziel_away(void);

/* His bolt (port/src/uncut_possession_bolt.c) */

enum
{
    BOLT_NONE,
    BOLT_HELD,
    BOLT_THROWN,    /* until it leaves his hand */
    BOLT_FLIES,     /* to the monster */
    BOLT_MISSES
};

/* One frame of the bolt, and what it does. Raziel has no controls while it is
 * thrown and flies. */
int port_uncut_bolt_frame(long held, long pressed);

/* The bolt goes out */
void port_uncut_bolt_drop(void);

/* ProcessHealth (HEALTH.c): Raziel's pose with the bolt and out of his body,
 * where nothing hurts him */
void port_uncut_raziel_body(Player *player, RazielData *data);

#endif
