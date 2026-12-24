/*
 * -uncut: the Undercity's blocks go over ramps (port/src/uncut_ramp.c).
 */
#ifndef PORT_UNCUT_RAMP_H
#define PORT_UNCUT_RAMP_H

#include "common.h"

/* PushPhysOb and FlipPhysOb (PHYSOBS.c), before the game's own check. 7: no ramp, or
 * a block of another room, so the game decides. 3: the block goes over a ramp. 0: it stays. */
int port_uncut_ramp_move(Instance *block);

/* UpdateEngagementList (SENSES.c): how far over Raziel's feet a block can be for a
 * shove. 256 is the game's. */
int port_uncut_ramp_reach(Instance *block);

/* ProcessPhysicalObject (PHYSOBS.c): one frame of the block's way on a ramp */
void port_uncut_ramp_slide(Instance *block);

#endif
