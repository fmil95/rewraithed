/*
 * The near clip of the terrain (DRAW_DisplayTFace_zclipped_C, DRAW.c) for the
 * PGXP test in pgxp.cpp, which cannot include the game's headers.
 */
#include "common.h"
#include "Game/DRAW.h"

int test_near_clip(SVECTOR *v, void *prim, void *ot)
{
    static UVTYPE uv[3];
    PrimPool pool = {0};

    pool.nextPrim = prim;

    return DRAW_DisplayTFace_zclipped_C(&v[0], &v[1], &v[2], &uv[0], &uv[1], &uv[2],
        0x34808080, 0x34808080, 0x34808080, &pool, ot, 1);
}
