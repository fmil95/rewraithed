#include "common.h"
#include "Game/HASM.h"
#include "Game/GAMELOOP.h"
#include "hasm_polygon.h"

#define SCREEN_CORNER       0x00F00200  /* 512, 240 */
#define SIGNS               0x80008000

int hasm_off_screen(void)
{
    unsigned int a = MFC2(12);
    unsigned int b = MFC2(13);
    unsigned int c = MFC2(14);

    return ((a & b & c & SIGNS) != 0) ||
        (((SCREEN_CORNER - a) & (SCREEN_CORNER - b) & (SCREEN_CORNER - c) & SIGNS) != 0);
}

void hasm_draw_background(Polygons *out, int depth)
{
    unsigned int *prim = out->prim;
    unsigned char *bytes = (unsigned char *)prim;
    unsigned int corner[3];
    int left = 0xFFFF;
    int page;
    int i;

    for (i = 0; i < 3; i++)
    {
        corner[i] = MFC2(12 + i);
        left = ((int)(corner[i] & 0xFFFF) < left) ? (int)(corner[i] & 0xFFFF) : left;
    }

    /* texture pages start at each 64th column */
    page = left & 0xFFC0;

    MTC2(0x808080, 6);
    gte_dpcs();
    prim[1] = 0x24808080 - MFC2(22);
    gte_stsxy3(&prim[2], &prim[4], &prim[6]);

    for (i = 0; i < 3; i++)
    {
        bytes[12 + i * 8] = (corner[i] & 0xFFFF) - page;
        bytes[13 + i * 8] = corner[i] >> 16;
    }

    /* 15-bit colours, from the picture that is not on display */
    ((unsigned short *)prim)[11] = (page >> 6) | ((gameTrackerX.gameData.asmData.dispPage ^ 1) << 4) | 0x100;
    hasm_add_polygon(out, depth, 7);
}

void hasm_draw_fog(Polygons *out, int depth)
{
    unsigned int *prim = out->prim;
    unsigned int color;

    MTC2(depthQBackColor, 6);
    gte_dpcs();
    color = (0x30000000 | depthQBackColor) - MFC2(22);
    prim[1] = color;
    prim[3] = color;
    prim[5] = color;
    gte_stsxy3(&prim[2], &prim[4], &prim[6]);
    hasm_add_polygon(out, depth, 6);
}

void hasm_begin_fog_color(unsigned int saved[3])
{
    const signed char *fog = (const signed char *)&depthQBackColor;
    int i;

    for (i = 0; i < 3; i++)
    {
        saved[i] = CFC2(21 + i);
        CTC2(fog[i] * 16, 21 + i);
    }
}

void hasm_end_fog_color(const unsigned int saved[3])
{
    int i;

    for (i = 0; i < 3; i++)
    {
        CTC2(saved[i], 21 + i);
    }
}
