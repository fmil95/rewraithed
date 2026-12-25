/*
 * The Software renderer (port/psycross/software.cpp): lists of primitives, drawn
 * into PsyCross's VRAM without a window.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "psx/types.h"
#include "psx/libgte.h"
#include "psx/libgpu.h"

#include "PsyX/PsyX_globals.h"
#include "PsyX/PsyX_render.h"
#include "port/software.h"

extern "C" {
#include "../common/psycross.h"

extern DRAWENV activeDrawEnv;
extern DISPENV activeDispEnv;
extern int g_cfg_dithering;
extern int g_cfg_pillarbox;
}

extern unsigned short vram[VRAM_WIDTH * VRAM_HEIGHT];

static int failed;

#define CHECK(expr) do { if (!(expr)) { printf("line %d: %s\n", __LINE__, #expr); failed++; } } while (0)

typedef unsigned int Word;

static Word xy(int x, int y) { return (x & 0xFFFF) | ((Word)y << 16); }
static Word rgb(int r, int g, int b) { return r | (g << 8) | (b << 16); }
static unsigned short &at(int x, int y) { return vram[y * VRAM_WIDTH + x]; }

static void draw(const Word *words, int count)
{
    static Word packet[32];

    packet[0] = 0xFFFFFF | (count << 24);
    memcpy(&packet[1], words, count * sizeof(Word));
    port_software_draw(packet, 1);
}

#define DRAW(...) do { const Word w_[] = {__VA_ARGS__}; draw(w_, sizeof(w_) / sizeof(w_[0])); } while (0)

static void reset(void)
{
    memset(vram, 0, sizeof(vram));
    memset(&activeDrawEnv, 0, sizeof(activeDrawEnv));
    activeDrawEnv.clip.w = 512;
    activeDrawEnv.clip.h = 240;
    g_cfg_dithering = 0;
}

static int count_pixels(void)
{
    int n = 0;

    for (int i = 0; i < VRAM_WIDTH * VRAM_HEIGHT; i++)
    {
        n += vram[i] != 0;
    }

    return n;
}

/* two triangles share an edge: every pixel once, whatever the order of corners */
static void test_edges(void)
{
    srand(1);

    for (int i = 0; i < 2000; i++)
    {
        int x[4], y[4];

        reset();

        /* corners around a point, so that the two do not overlap */
        x[0] = 100 + rand() % 60; y[0] = 40 + rand() % 60;
        x[1] = 200 + rand() % 60; y[1] = 40 + rand() % 60;
        x[2] = 100 + rand() % 60; y[2] = 140 + rand() % 60;
        x[3] = 200 + rand() % 60; y[3] = 140 + rand() % 60;

        /* each adds 1 to red */
        activeDrawEnv.tpage = 0x20;
        DRAW(0x22000000 | rgb(8, 0, 0), xy(x[0], y[0]), xy(x[1], y[1]), xy(x[2], y[2]));
        DRAW(0x22000000 | rgb(8, 0, 0), xy(x[3], y[3]), xy(x[1], y[1]), xy(x[2], y[2]));

        long long twice = 0;
        static const int around[4] = {0, 1, 3, 2};
        int filled = 0;

        for (int k = 0; k < 4; k++)
        {
            int a = around[k], b = around[(k + 1) & 3];

            twice += (long long)x[a] * y[b] - (long long)x[b] * y[a];
        }

        for (int k = 0; k < VRAM_WIDTH * 240; k++)
        {
            if (vram[k] > 1)
            {
                CHECK(!"a pixel drawn twice");
                return;
            }

            filled += vram[k];
        }

        /* as many pixels as the area, but for the edges */
        if (abs(filled - (int)(twice / 2)) > 250)
        {
            CHECK(!"the area");
            return;
        }
    }
}

static void test_shapes(void)
{
    reset();
    DRAW(0x28000000 | rgb(255, 0, 0), xy(10, 10), xy(20, 10), xy(10, 15), xy(20, 15));
    CHECK(count_pixels() == 50);
    CHECK((at(10, 10) == 31) && (at(19, 14) == 31) && (at(20, 10) == 0) && (at(10, 15) == 0));

    reset();
    activeDrawEnv.ofs[1] = 256;
    activeDrawEnv.clip.y = 256;
    DRAW(0x60000000 | rgb(0, 0, 255), xy(-5, 0), xy(10, 4));
    CHECK((count_pixels() == 20) && (at(4, 259) == 31 << 10));

    /* the drawing area, by command */
    reset();
    DRAW(0xE3000000 | 5 | (5 << 10));
    DRAW(0xE4000000 | 8 | (8 << 10));
    DRAW(0x60000000 | rgb(255, 255, 255), xy(0, 0), xy(100, 100));
    CHECK((count_pixels() == 9) && (at(5, 5) == 0x7FFF) && (at(7, 7) == 0x7FFF));

    /* a line has both ends */
    reset();
    DRAW(0x40000000 | rgb(255, 255, 255), xy(20, 20), xy(10, 15));
    CHECK((count_pixels() == 11) && at(10, 15) && at(20, 20));

    /* too large for the GPU */
    reset();
    DRAW(0x20000000 | rgb(255, 255, 255), xy(-600, 0), xy(600, 0), xy(0, 100));
    CHECK(count_pixels() == 0);

    /* Gouraud: from one corner's colour to the other's */
    reset();
    DRAW(0x38000000, xy(0, 0), rgb(255, 0, 0), xy(256, 0), 0, xy(0, 8), rgb(255, 0, 0), xy(256, 8));
    CHECK((at(0, 0) == 0) && (at(128, 4) == 16) && (at(255, 7) == 31));
}

static void test_textures(void)
{
    const Word page4 = 8;                       /* x 512, 4 bits */
    const Word clut = (300 << 6) | (16 / 16);   /* (16, 300) */

    reset();

    for (int i = 0; i < 16; i++)
    {
        at(16 + i, 300) = (unsigned short)(i | ((i & 1) ? 0x8000 : 0));
    }

    for (int i = 0; i < 64; i++)
    {
        at(512 + i, 0) = 0x3210 + (i % 4) * 0x4444;
    }

    /* raw, a sprite of 16 texels. Texel 0 is not drawn */
    activeDrawEnv.tpage = page4;
    DRAW(0x65000000, xy(100, 100), clut << 16, xy(16, 1));

    for (int i = 0; i < 16; i++)
    {
        CHECK(at(100 + i, 100) == at(16 + i, 300));
    }

    /* the same with a polygon, brightness 128 */
    DRAW(0x2C000000 | rgb(128, 128, 128), xy(100, 110), clut << 16, xy(116, 110), 16 | (page4 << 16), xy(100, 112), 0x0100,
        xy(116, 112), 0x0110);

    for (int i = 0; i < 16; i++)
    {
        CHECK(at(100 + i, 110) == at(16 + i, 300));
    }

    /* see-through only where the texel has the mask bit */
    for (int i = 0; i < 16; i++)
    {
        at(100 + i, 120) = 10;
    }

    activeDrawEnv.tpage = page4 | 0x20;
    DRAW(0x67000000, xy(100, 120), clut << 16, xy(16, 1));
    CHECK((at(100, 120) == 10) && (at(101, 120) == (0x8000 | 11)) && (at(102, 120) == 2) && (at(103, 120) == (0x8000 | 13)));
}

/* every pair of values of a channel, against the sums as they are written down */
static void test_blending(void)
{
    static const int shifts[3] = {0, 5, 10};

    for (int mode = 0; mode < 4; mode++)
    {
        for (int b = 0; b < 32; b++)
        {
            for (int f = 0; f < 32; f++)
            {
                int want = (mode == 0) ? (b + f) / 2 : (mode == 1) ? b + f : (mode == 2) ? b - f : b + f / 4;
                /* the other channels as different as can be */
                int back[3] = {b, 31 - b, b ^ 21}, front[3] = {f, f ^ 9, 31 - f};

                want = (want < 0) ? 0 : (want > 31) ? 31 : want;
                reset();
                at(0, 0) = (unsigned short)(back[0] | (back[1] << 5) | (back[2] << 10));
                activeDrawEnv.tpage = mode << 5;
                DRAW(0x6A000000 | rgb(front[0] << 3, front[1] << 3, front[2] << 3), xy(0, 0));

                for (int k = 0; k < 3; k++)
                {
                    int one = (mode == 0) ? (back[k] + front[k]) / 2 : (mode == 1) ? back[k] + front[k]
                        : (mode == 2) ? back[k] - front[k] : back[k] + front[k] / 4;

                    one = (one < 0) ? 0 : (one > 31) ? 31 : one;
                    CHECK(((at(0, 0) >> shifts[k]) & 31) == one);
                }

                CHECK((at(0, 0) & 31) == want);
            }
        }
    }
}

static void test_mask_and_fill(void)
{
    RECT16 r = {0, 0, 2, 1};

    reset();
    DRAW(0xE6000001);
    DRAW(0x68000000 | rgb(8, 0, 0), xy(0, 0));
    MoveImage(&r, 10, 0);
    CHECK((at(0, 0) == 0x8001) && (at(10, 0) == 0x8001) && (at(11, 0) == 0x8000));

    DRAW(0xE6000002);
    DRAW(0x60000000 | rgb(16, 0, 0), xy(0, 0), xy(2, 1));
    CHECK((at(0, 0) == 0x8001) && (at(1, 0) == 2));
    DRAW(0xE6000000);

    ClearImage(&r, 255, 0, 255);
    CHECK((at(0, 0) == 0x7C1F) && (at(2, 0) == 0));
}

/* the window: 4:3 with bars, rows from the last one up */
static void test_window(void)
{
    static unsigned char window[240 * 1000 * 4];
    const Word *pixels = (const Word *)window;

    reset();
    g_cfg_pillarbox = 1;
    activeDispEnv.disp.w = 512;
    activeDispEnv.disp.h = 240;
    DRAW(0x60000000 | rgb(255, 0, 0), xy(0, 0), xy(512, 120));
    DRAW(0x60000000 | rgb(0, 0, 255), xy(0, 120), xy(512, 120));

    for (g_port_software_linear = 0; g_port_software_linear < 2; g_port_software_linear++)
    {
        memset(window, 0xCC, sizeof(window));
        port_software_read_window(window, 1000, 240);
        CHECK((pixels[0] == 0) && (pixels[339] == 0) && (pixels[660] == 0));
        CHECK((pixels[340] == 0x0000FF) && (pixels[659] == 0x0000FF));
        CHECK(pixels[239 * 1000 + 500] == 0xFF0000);
    }

    g_port_software_linear = 0;
}

int main(void)
{
    g_port_software = 1;

    test_edges();
    test_shapes();
    test_textures();
    test_blending();
    test_mask_and_fill();
    test_window();

    printf("software: %s\n", failed ? "FAILED" : "passed");

    return failed != 0;
}
