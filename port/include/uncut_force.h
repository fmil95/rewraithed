#ifndef PORT_UNCUT_FORCE_H
#define PORT_UNCUT_FORCE_H

#include "common.h"

/* -uncut: the plain and the amplified force (port/src/uncut_force.c) */

#define ABILITY_AMPLIFIED_FORCE 0x100

/* Which of the two Raziel has. Both are 0 without -uncut. */
int port_uncut_force_amplified(void);
int port_uncut_force_plain(void);

/* PhysObGetWeapon (PHYSOBS.c): the damage and the push of a projectile */
PhysObWeaponAttributes *port_uncut_force_weapon(Instance *instance, PhysObWeaponAttributes *weapon);

/* GetPhysObCollisionType (PHYSOBS.c): how fast a hit throws an enemy, 0 for
 * no throw */
int port_uncut_force_throw(void);

/* FX_StartInstanceEffect (FX.c): 0 for the plain projectile, which has no
 * ripples */
int port_uncut_force_ripples(Instance *instance);

/* February's AbsorbPhysOb: a projectile glides to segment `node` of `Force`
 * and shrinks to nothing in `time` (of GameTracker.timeMult) */
void port_uncut_absorb(Instance *instance, int time, Instance *Force, int node);

/* FX_DrawFField (FX.c): how many steps a force field takes in this frame */
int port_uncut_field_ticks(void);

#endif
