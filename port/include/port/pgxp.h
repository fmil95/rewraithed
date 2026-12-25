/*
 * PGXP: exact screen positions for 3D polygons, and the depths of those that are
 * drawn with a depth buffer (port/psycross/pgxp.cpp).
 */
#ifndef REWRAITHED_PGXP_H
#define REWRAITHED_PGXP_H

#ifdef __cplusplus
#include "PsyX/PsyX_render.h"

extern "C" {
#endif

extern int g_port_pgxp;     /* the PGXP setting and F7 */

/* `reg` is the GTE register of the screen position: 12, 13 or 14 */
void port_pgxp_store(unsigned int address, int reg);
void port_pgxp_load(unsigned int address, int reg);

void port_pgxp_clip(void *corner, int n, const short *v0, const short *v1, const short *v2);
void port_pgxp_swap(void *corner, void *other);

/* The depth of a polygon's corner. With all three, it is drawn with the depth buffer.
 * `fade`: how much of the picture behind it stays, up to 4096. The polygon is added. */
void port_depth_store(void *corner, int z, int fade);

#ifdef __cplusplus
}

/* what port_pgxp_pass tells DrawAllSplits to draw */
#define PORT_PGXP_DONE      0
#define PORT_PGXP_OPAQUE    1
#define PORT_PGXP_ALL       2

void port_pgxp_project(int vx, int vy, int vz);
void port_pgxp_vertex(char *index, const short *corner, float ofsX, float ofsY);
int port_pgxp_pass(int pass, const GrVertex *vertices, int count);

/* the depth of a polygon's corner, 0 without */
float port_depth_at(const void *corner);

/* the polygon with this first corner has depths */
int port_depth_has(const void *corner);
int port_depth_fade(const void *corner);
void port_depth_test(int on);
void port_depth_begin_fade(int fade);
void port_depth_end_fade(void);
void port_depth_only(int on);
#endif

#endif
