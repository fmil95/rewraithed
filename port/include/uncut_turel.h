#ifndef PORT_UNCUT_TUREL_H
#define PORT_UNCUT_TUREL_H

#include "common.h"

/* -uncut: Turel's fight (port/src/uncut_turel.c) */

/* MonsterTranslateAnim (MONAPI.c): gives the Lost Levels' morboss object its
 * function table */
void port_uncut_turel_bind(Object *object);

/* SoulReaverCollide and CollideReaverProjectile (REAVER.c): the Reaver that
 * holds Turel's projectile. Returns 1 when the game's own hit must not run. */
int port_uncut_turel_reaver(Instance *instance);

/* His way through the arena (port/src/uncut_turel_route.c) */

/* Returns 1 when terrain (type 1), or terrain or an object (type 3), stops
 * the line. `end` then has the height where it stops. */
int port_uncut_turel_line(Level *level, Position *start, Position *end, int type);

enum
{
    TUREL_NO_WAY,
    TUREL_WAY,
    TUREL_WAY_NEAR,         /* only as near to his enemy as a marker goes */
    TUREL_WAY_DOWN          /* over the edge of a narrow step, which has no other way */
};

/* The point that he walks to next on his way to `enemy`, in `next`, and what
 * it is */
int port_uncut_turel_route(Instance *instance, Instance *enemy, Position *next);

#endif
