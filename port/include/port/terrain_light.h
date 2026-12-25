/*
 * The one light that the faces of a BSP leaf get: its position is relative to the
 * BSP tree, as the vertices are. DRAW_DisplayPolytopeList_S (port/src/hasm) picks
 * the game's own light. The Reaver's lights (port/src/qol.c) can replace it.
 */
#ifndef REWRAITHED_TERRAIN_LIGHT_H
#define REWRAITHED_TERRAIN_LIGHT_H

#include "common.h"

typedef struct
{
    LightInstance *light;       /* NULL: none */
    Vector position;
} TerrainLight;

LightInstance *port_qol_projectile_terrain_light(const BSPLeaf *leaf, const Position *offset, TerrainLight *terrain_light);

#endif
