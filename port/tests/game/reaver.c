/*
 * The glow of the Soul Reaver on a new reaver's first frame, which has no
 * 30-per-second step yet (the 60 FPS fixups of _SoulReaverAnimate).
 *
 * The reaver's memory still has what was there before it, as after "Load game".
 * All quads of the glow must be quads for the GPU, and not other commands.
 */
#include "common.h"
#include "Game/CAMERA.h"
#include "Game/FX.h"
#include "Game/REAVER.h"
#include "../common/check.h"

#include <string.h>

enum { QUADS = 39, QUAD = 0x2E, GLOW = 0x0C380F, DEPTHS = 3072 };

GameTracker gameTrackerX;
Camera theCamera;
ObjectAccess objectAccess[11];
unsigned int port_reaver_seed;

static ReaverData memory;       /* not zero before the reaver gets it */
static int steps;               /* what port_game_ticks gives */

char *MEMPACK_Malloc(unsigned long allocSize, unsigned char memType)
{
    (void)memType;
    CHECK(allocSize == sizeof(memory));
    return (char *)&memory;
}

int port_game_ticks(long *accumulator)
{
    (void)accumulator;
    return steps;
}

void port_uncut_reaver_colors(Instance *reaver)
{
    (void)reaver;
}

void port_qol_reaver_light(Instance *instance)
{
    (void)instance;
}

void COLLIDE_SegmentCollisionOff(Instance *instance, int segment)
{
    (void)instance;
    (void)segment;
}

/* Draws the glow. All its quads have the GPU's command for a quad: gives their colour. */
static unsigned long draw(Instance *reaver)
{
    static PrimPool pool;
    static unsigned long *order[DEPTHS];
    POLY_FT4 *quad = (POLY_FT4 *)pool.prim;
    int i;

    pool.nextPrim = pool.prim;
    pool.lastPrim = &pool.prim[COUNT(pool.prim)];
    gameTrackerX.primPool = &pool;

    FX_SoulReaverBlade(reaver, order);

    CHECK((POLY_FT4 *)pool.nextPrim == &quad[QUADS]);

    for (i = 0; i < QUADS; i++)
    {
        CHECK(quad[i].code == QUAD);
        CHECK((*(unsigned long *)&quad[i].r0 & 0xFFFFFF) == (*(unsigned long *)&quad[0].r0 & 0xFFFFFF));
    }

    return *(unsigned long *)&quad[0].r0 & 0xFFFFFF;
}

int main(void)
{
    static ReaverTuneData tune = {.materialGlowColor = GLOW};
    static MATRIX matrix[2] = {{.m = {{4096, 0, 0}, {0, 4096, 0}, {0, 0, 4096}}, .t = {0, 0, 1000}},
                               {.m = {{4096, 0, 0}, {0, 4096, 0}, {0, 0, 4096}}, .t = {0, 0, 1000}}};
    static MATRIX camera = {.m = {{4096, 0, 0}, {0, 4096, 0}, {0, 0, 4096}}};
    static TextureMT3 textures[2];
    static FX_PRIM face = {.process = (void *)textures};        /* FX_GetTextureObject reads the first face so */
    static Model model = {.faceList = (MFace *)&face};
    static Model *models[] = {&model};
    static Object object = {.modelList = models};
    static Instance reaver = {.data = &tune, .matrix = matrix, .oldMatrix = matrix, .flags = 0x200};

    InitGeom();
    SetGeomScreen(320);
    theCamera.core.wcTransform = &camera;
    objectAccess[10].object = &object;

    scenario = "a new reaver before its first step";
    memset(&memory, 0x72, sizeof(memory));
    SoulReaverInit(&reaver, &gameTrackerX);
    SoulReaverProcess(&reaver, &gameTrackerX);
    CHECK(draw(&reaver) == 0);          /* no light */
    CHECK((memory.ReaverBladeColor == 0) && (memory.ReaverBladeGlowColor == 0));

    scenario = "its first step";
    steps = 1;
    SoulReaverProcess(&reaver, &gameTrackerX);
    CHECK(draw(&reaver) == GLOW);

    return 0;
}
