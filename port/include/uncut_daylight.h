#ifndef PORT_UNCUT_DAYLIGHT_H
#define PORT_UNCUT_DAYLIGHT_H

#include "common.h"

/* -uncut: the time of day (port/src/uncut_daylight.c) */

/* the world's light (GAMELOOP.c, STREAM.c, port/src/hasm/hasm_vm.c) */
void port_daylight_load(StreamUnit *unit);
void port_daylight_update(void);
void port_daylight_tint(Level *level, long *r, long *g, long *b);
void port_daylight_shift(Level *level);
void port_daylight_vertex(Level *level, TVertex *v);

/* the sun on vampires (MONLIB.c) */
int port_daylight_sun(void);

/* the night mixes (RAZIEL.c) */
long port_daylight_music(Level *level);

/* the memory card (SAVEINFO.c) */
void port_daylight_save(void);
void port_daylight_restore(void);

#endif
