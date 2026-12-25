/*
 * The Software renderer: the PlayStation's GPU on the CPU, without OpenGL.
 *
 * PsyCross collects a frame's polygons and has OpenGL draw them into the
 * window. Here each primitive is drawn at once into PsyCross's copy of VRAM, at
 * the PlayStation's own resolution and in its 15-bit colours, and the window
 * shows the display area of that VRAM. So everything the game does with
 * pictures in VRAM (loading them under a frame, copying the screen, drawing with
 * what is already drawn) works as on the console, and needs none of the
 * detours that the OpenGL renderer takes (psyx_port.cpp, port/src/gpu_hooks.c).
 *
 * PGXP, texture filtering and antialiasing are OpenGL's only. The Dreamcast
 * models work: their textures from outside VRAM, their depth buffer, and
 * their fading (pgxp.cpp says how those are drawn).
 *
 * port_software_draw is the way in, from ParsePrimitivesLinkedList (PsyX_GPU.cpp,
 * fixup). Commands that do not draw stay with PsyCross's ParsePrimitive.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <vector>

#include <SDL.h>

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include "psx/types.h"
#include "psx/libgte.h"
#include "psx/libgpu.h"

#include "PsyX/PsyX_globals.h"
#include "PsyX/PsyX_public.h"
#include "PsyX/PsyX_render.h"

#include "port/pgxp.h"
#include "port/software.h"

/* Every pixel goes through here: optimised in the Debug build too, which could
 * not keep up otherwise. */
#if defined(_MSC_VER) && defined(_DEBUG)
#pragma optimize("gt", on)
#endif

extern SDL_Window *g_window;                            /* PsyX_render.cpp */
extern unsigned short vram[VRAM_WIDTH * VRAM_HEIGHT];
int ParsePrimitive(P_TAG *polyTag);                     /* PsyX_GPU.cpp */

extern "C" {
extern DRAWENV activeDrawEnv;                           /* PsyX_GPU.cpp */
extern DISPENV activeDispEnv;
extern int g_cfg_dithering;                             /* psyx_port.cpp */
extern int g_cfg_pillarbox;
const unsigned char *PsyX_PortExtPixels(int slot, int *width, int *height);
void port_save_screenshot(const unsigned char *rgba, int w, int h);     /* port/src/native/screenshot.c */

int g_port_software;
int g_port_software_linear;
}

typedef unsigned short Pixel;       /* 5 bits each of red (the lowest), green, blue; then the mask bit */

#define MASK_BIT 0x8000

/* ---- pixels --------------------------------------------------------------- */

enum Blend { BLEND_AVERAGE, BLEND_ADD, BLEND_SUBTRACT, BLEND_ADD_QUARTER, BLEND_NONE };

static inline int clamp(int v, int low, int high)
{
    return (v < low) ? low : ((v > high) ? high : v);
}

static inline unsigned int pack(int r, int g, int b)
{
    return (unsigned int)(r | (g << 5) | (b << 10));
}

/* f over b, both without the mask bit. All three channels at once: the bits
 * that carry out of one (bits 5, 10, 15) say which to saturate. */
static inline unsigned int blend(unsigned int b, unsigned int f, int mode)
{
    unsigned int sum, over;

    switch (mode)
    {
    case BLEND_AVERAGE:
        return ((f & 0x7BDE) >> 1) + ((b & 0x7BDE) >> 1) + (f & b & 0x0421);

    case BLEND_SUBTRACT:
        return pack(std::max((int)(b & 31) - (int)(f & 31), 0),
            std::max((int)((b >> 5) & 31) - (int)((f >> 5) & 31), 0),
            std::max((int)((b >> 10) & 31) - (int)((f >> 10) & 31), 0));

    case BLEND_ADD_QUARTER:
        f = (f >> 2) & 0x1CE7;
        /* fall through */
    default:
        sum = b + f;
        /* without the lowest bits, which a carry could run through */
        over = (sum - ((b ^ f) & 0x0421)) & 0x8420;
        return ((sum - over) | (over - (over >> 5))) & 0x7FFF;
    }
}

static const signed char ditherPattern[4][4] = {
    {-4, 0, -3, 1}, {2, -2, 3, -1}, {-3, 1, -4, 0}, {3, -1, 2, -2},
};

/* ---- primitives ------------------------------------------------------------ */

struct Corner
{
    int x, y;           /* in VRAM */
    int r, g, b;
    int u, v;
    float nearness;         /* 1 / depth, 0 without */
};

enum Texture { TEXTURE_4BIT, TEXTURE_8BIT, TEXTURE_16BIT, TEXTURE_OUTSIDE, TEXTURE_NONE };

struct Paint
{
    int texture;        /* TEXTURE_* */
    int pageX, pageY;
    const Pixel *clut;
    int clutX;
    const unsigned char *rgba;      /* TEXTURE_OUTSIDE: not in VRAM (the Dreamcast models') */
    int rgbaWidth, rgbaHeight;

    bool raw;           /* the texture's own colours */
    bool dither;
    int blend;          /* BLEND_* */
    bool depth;         /* with the depth buffer */
    bool depthOnly;
    int fade;           /* not 0: the picture behind stays by fade / 4096, and the polygon is added */
};

static float *depthBuffer;          /* 1 / depth of each pixel of VRAM */
static bool depthUsed;

/* GP0(E6): the mask bit of what is drawn is set, and pixels with it are kept */
static unsigned int maskSet;
static unsigned int maskKeep;

static int clipLeft, clipTop, clipRight, clipBottom;    /* the last two are outside */

static void set_clip(void)
{
    const RECT16 &c = activeDrawEnv.clip;

    clipLeft = clamp(c.x, 0, VRAM_WIDTH);
    clipTop = clamp(c.y, 0, VRAM_HEIGHT);
    clipRight = clamp(c.x + c.w, 0, VRAM_WIDTH);
    clipBottom = clamp(c.y + c.h, 0, VRAM_HEIGHT);
}

/* The texel at (u, v), 0 to 255 each. 0 is transparent. */
static inline Pixel texel(const Paint &p, int texture, unsigned int u, unsigned int v)
{
    const Pixel *row = &vram[(p.pageY + v) * VRAM_WIDTH];

    switch (texture)
    {
    case TEXTURE_4BIT:
        return p.clut[(p.clutX + ((row[(p.pageX + (u >> 2)) & (VRAM_WIDTH - 1)] >> ((u & 3) * 4)) & 15)) & (VRAM_WIDTH - 1)];
    case TEXTURE_8BIT:
        return p.clut[(p.clutX + ((row[(p.pageX + (u >> 1)) & (VRAM_WIDTH - 1)] >> ((u & 1) * 8)) & 255)) & (VRAM_WIDTH - 1)];
    default:
        return row[(p.pageX + u) & (VRAM_WIDTH - 1)];
    }
}

/* One pixel, its colour 0 to 255 a channel (128 leaves a texture as it is). */
template <int TEXTURE>
static inline void draw_pixel(const Paint &p, int x, int y, int r, int g, int b, unsigned int u, unsigned int v, float nearness)
{
    Pixel *at = &vram[y * VRAM_WIDTH + x];
    unsigned int mask = 0;
    unsigned int color;
    int mode = p.blend;

    if (*at & maskKeep)
    {
        return;
    }

    if (p.depth && (nearness < depthBuffer[y * VRAM_WIDTH + x]))
    {
        return;
    }

    if (TEXTURE == TEXTURE_OUTSIDE)
    {
        const unsigned char *t = &p.rgba[(std::min((int)v, p.rgbaHeight - 1) * p.rgbaWidth + std::min((int)u, p.rgbaWidth - 1)) * 4];

        if (t[3] < 128)
        {
            return;
        }

        /* its texels have no mask bit, so averaging, which needs that, leaves
         * them solid, as with OpenGL */
        if (mode == BLEND_AVERAGE)
        {
            mode = BLEND_NONE;
        }

        r = (t[0] * r) >> 7;
        g = (t[1] * g) >> 7;
        b = (t[2] * b) >> 7;
    }
    else if (TEXTURE != TEXTURE_NONE)
    {
        Pixel t = texel(p, TEXTURE, u, v);

        if (t == 0)
        {
            return;
        }

        mask = t & MASK_BIT;

        /* only texels with the mask bit are see-through */
        if (mask == 0)
        {
            mode = BLEND_NONE;
        }

        if (p.raw)
        {
            r = (t & 31) << 3;
            g = ((t >> 5) & 31) << 3;
            b = ((t >> 10) & 31) << 3;
        }
        else
        {
            r = ((t & 31) * r) >> 4;
            g = (((t >> 5) & 31) * g) >> 4;
            b = (((t >> 10) & 31) * b) >> 4;
        }
    }

    if (p.depth)
    {
        depthBuffer[y * VRAM_WIDTH + x] = nearness;

        if (p.depthOnly)
        {
            return;
        }
    }

    if (p.dither)
    {
        int d = ditherPattern[y & 3][x & 3];

        r += d;
        g += d;
        b += d;
    }

    r = clamp(r, 0, 255) >> 3;
    g = clamp(g, 0, 255) >> 3;
    b = clamp(b, 0, 255) >> 3;

    if (p.fade != 0)
    {
        r = std::min(r + (((*at & 31) * p.fade) >> 12), 31);
        g = std::min(g + ((((*at >> 5) & 31) * p.fade) >> 12), 31);
        b = std::min(b + ((((*at >> 10) & 31) * p.fade) >> 12), 31);
        color = pack(r, g, b);
    }
    else
    {
        color = pack(r, g, b);

        if (mode != BLEND_NONE)
        {
            color = blend(*at & 0x7FFF, color, mode);
        }
    }

    *at = (Pixel)(color | mask | maskSet);
}

/* n / d, up to the next whole number; d > 0 */
static inline int divide_up(int n, int d)
{
    return (n >= 0) ? (n + d - 1) / d : -(-n / d);
}

/* A value across a triangle, in 1/65536. Steps wrap: a thin triangle's can be
 * past 32 bits, but the value at each of its pixels is not. */
struct Slope
{
    long long start, dx, dy;

    Slope(const Corner *c, int area, int a0, int a1, int a2)
    {
        long long d1 = a1 - a0, d2 = a2 - a0;

        dx = (d1 * (c[2].y - c[0].y) - d2 * (c[1].y - c[0].y)) * 65536 / area;
        dy = (d2 * (c[1].x - c[0].x) - d1 * (c[2].x - c[0].x)) * 65536 / area;
        start = (long long)a0 * 65536 + 32768;
    }

    unsigned int at(int x, int y) const { return (unsigned int)(start + dx * x + dy * y); }
};

/* The pixels from the left edge, up to but without the right one, as the GPU
 * does: polygons that share an edge draw each pixel once. */
template <int TEXTURE>
static void fill_triangle(const Paint &p, const Corner *c)
{
    const int area = (c[1].x - c[0].x) * (c[2].y - c[0].y) - (c[2].x - c[0].x) * (c[1].y - c[0].y);
    const Corner *top = &c[0], *middle = &c[1], *bottom = &c[2];

    if (area == 0)
    {
        return;
    }

    if (middle->y < top->y) std::swap(top, middle);
    if (bottom->y < middle->y) std::swap(middle, bottom);
    if (middle->y < top->y) std::swap(top, middle);

    const Slope r(c, area, c[0].r, c[1].r, c[2].r), g(c, area, c[0].g, c[1].g, c[2].g), b(c, area, c[0].b, c[1].b, c[2].b);
    const Slope u(c, area, c[0].u, c[1].u, c[2].u), v(c, area, c[0].v, c[1].v, c[2].v);
    const float n1 = c[1].nearness - c[0].nearness, n2 = c[2].nearness - c[0].nearness;
    const float nearX = (n1 * (c[2].y - c[0].y) - n2 * (c[1].y - c[0].y)) / area;
    const float nearY = (n2 * (c[1].x - c[0].x) - n1 * (c[2].x - c[0].x)) / area;
    const int last = std::min(bottom->y, clipBottom);

    for (int y = std::max(top->y, clipTop); y < last; y++)
    {
        const Corner *from = (y < middle->y) ? top : middle;
        const Corner *to = (y < middle->y) ? middle : bottom;
        int left = top->x + divide_up((bottom->x - top->x) * (y - top->y), bottom->y - top->y);
        int right = from->x + divide_up((to->x - from->x) * (y - from->y), to->y - from->y);

        if (left > right) std::swap(left, right);

        left = std::max(left, clipLeft);
        right = std::min(right, clipRight);

        if (left >= right)
        {
            continue;
        }

        const int x0 = left - c[0].x, y0 = y - c[0].y;
        unsigned int cr = r.at(x0, y0), cg = g.at(x0, y0), cb = b.at(x0, y0), cu = u.at(x0, y0), cv = v.at(x0, y0);
        float nearness = c[0].nearness + nearX * x0 + nearY * y0;

        for (int x = left; x < right; x++)
        {
            draw_pixel<TEXTURE>(p, x, y, (cr >> 16) & 255, (cg >> 16) & 255, (cb >> 16) & 255,
                (cu >> 16) & 255, (cv >> 16) & 255, nearness);
            cr += (unsigned int)r.dx;
            cg += (unsigned int)g.dx;
            cb += (unsigned int)b.dx;
            cu += (unsigned int)u.dx;
            cv += (unsigned int)v.dx;
            nearness += nearX;
        }
    }
}

static void draw_triangle(const Paint &p, const Corner *c)
{
    /* the GPU leaves out polygons larger than this */
    if ((std::max(c[0].x, std::max(c[1].x, c[2].x)) - std::min(c[0].x, std::min(c[1].x, c[2].x)) >= 1024) ||
        (std::max(c[0].y, std::max(c[1].y, c[2].y)) - std::min(c[0].y, std::min(c[1].y, c[2].y)) >= 512))
    {
        return;
    }

    switch (p.texture)
    {
    case TEXTURE_4BIT: fill_triangle<TEXTURE_4BIT>(p, c); break;
    case TEXTURE_8BIT: fill_triangle<TEXTURE_8BIT>(p, c); break;
    case TEXTURE_16BIT: fill_triangle<TEXTURE_16BIT>(p, c); break;
    case TEXTURE_OUTSIDE: fill_triangle<TEXTURE_OUTSIDE>(p, c); break;
    default: fill_triangle<TEXTURE_NONE>(p, c); break;
    }
}

template <int TEXTURE>
static void fill_rectangle(const Paint &p, const Corner &c, int w, int h)
{
    for (int y = std::max(c.y, clipTop); y < std::min(c.y + h, clipBottom); y++)
    {
        for (int x = std::max(c.x, clipLeft); x < std::min(c.x + w, clipRight); x++)
        {
            draw_pixel<TEXTURE>(p, x, y, c.r, c.g, c.b, (c.u + x - c.x) & 255, (c.v + y - c.y) & 255, 0.0f);
        }
    }
}

static void draw_rectangle(const Paint &p, const Corner &c, int w, int h)
{
    switch (p.texture)
    {
    case TEXTURE_4BIT: fill_rectangle<TEXTURE_4BIT>(p, c, w, h); break;
    case TEXTURE_8BIT: fill_rectangle<TEXTURE_8BIT>(p, c, w, h); break;
    case TEXTURE_16BIT: fill_rectangle<TEXTURE_16BIT>(p, c, w, h); break;
    case TEXTURE_OUTSIDE: fill_rectangle<TEXTURE_OUTSIDE>(p, c, w, h); break;
    default: fill_rectangle<TEXTURE_NONE>(p, c, w, h); break;
    }
}

/* with both ends */
static void draw_line(const Paint &p, const Corner &a, const Corner &b)
{
    const int dx = b.x - a.x, dy = b.y - a.y;
    const int steps = std::max(abs(dx), abs(dy));
    const int n = std::max(steps, 1);

    if ((abs(dx) >= 1024) || (abs(dy) >= 512))
    {
        return;
    }

    for (int i = 0; i <= steps; i++)
    {
        const int x = a.x + (dx * i * 2 + ((dx < 0) ? -n : n)) / (n * 2);
        const int y = a.y + (dy * i * 2 + ((dy < 0) ? -n : n)) / (n * 2);

        if ((x >= clipLeft) && (x < clipRight) && (y >= clipTop) && (y < clipBottom))
        {
            draw_pixel<TEXTURE_NONE>(p, x, y, a.r + (b.r - a.r) * i / n, a.g + (b.g - a.g) * i / n,
                a.b + (b.b - a.b) * i / n, 0, 0, 0.0f);
        }
    }
}

/* ---- packets --------------------------------------------------------------- */

static void set_color(Corner *c, unsigned int word)
{
    c->r = word & 255;
    c->g = (word >> 8) & 255;
    c->b = (word >> 16) & 255;
}

static void set_place(Corner *c, unsigned int word)
{
    c->x = (short)word + activeDrawEnv.ofs[0];
    c->y = (short)(word >> 16) + activeDrawEnv.ofs[1];
}

/* `page` and `clut` are the GPU's, and the port's marks in the page: bit 15 for
 * a texture from outside VRAM, its number in the low bits (bit 14 is for the
 * texture filter). */
static void set_texture(Paint *p, unsigned int page, unsigned int clut)
{
    if (g_dbg_texturelessMode)
    {
        p->texture = TEXTURE_NONE;
        return;
    }

    if (page & 0x8000)
    {
        p->rgba = PsyX_PortExtPixels(page & 0x1F, &p->rgbaWidth, &p->rgbaHeight);

        if (p->rgba != NULL)
        {
            p->texture = TEXTURE_OUTSIDE;
            return;
        }
    }

    p->texture = std::min((int)((page >> 7) & 3), (int)TEXTURE_16BIT);
    p->pageX = (page & 15) * 64;
    p->pageY = ((page >> 4) & 1) * 256;
    p->clut = &vram[((clut >> 6) & (VRAM_HEIGHT - 1)) * VRAM_WIDTH];
    p->clutX = (clut & 63) * 16;
}

static bool have_depth_buffer(void)
{
    if (depthBuffer == NULL)
    {
        depthBuffer = (float *)calloc(VRAM_WIDTH * VRAM_HEIGHT, sizeof(float));
    }

    return depthBuffer != NULL;
}

/* Codes 0x20 to 0x3F. Returns the length in words. `depthOnly`: only the depths of
 * a polygon that fades. */
static int polygon(const unsigned int *w, bool depthOnly)
{
    const unsigned int code = w[0] >> 24;
    const bool gouraud = (code & 0x10) != 0, textured = (code & 4) != 0;
    const int count = (code & 8) ? 4 : 3;
    const int step = 1 + textured + gouraud;    /* from a corner's place to the next one's */
    const int length = 1 + count * step - gouraud;
    unsigned int page = activeDrawEnv.tpage;
    Corner c[4];
    Paint p = {};
    int i;

    p.texture = TEXTURE_NONE;

    for (i = 0; i < count; i++)
    {
        const unsigned int *corner = &w[1 + i * step];

        set_color(&c[i], gouraud ? corner[-1] : w[0]);
        set_place(&c[i], corner[0]);
        c[i].u = textured ? (corner[1] & 255) : 0;
        c[i].v = textured ? ((corner[1] >> 8) & 255) : 0;
        c[i].nearness = 0.0f;
    }

    if (textured)
    {
        page = w[2 + step] >> 16;
        set_texture(&p, page, w[2] >> 16);

        if (!depthOnly)
        {
            activeDrawEnv.tpage = page;
        }
    }

    p.raw = textured && (code & 1);
    p.dither = g_cfg_dithering && (activeDrawEnv.dtd || (page & 0x200)) && !p.raw && (gouraud || textured);
    p.blend = (code & 2) ? ((page >> 5) & 3) : BLEND_NONE;

    if (p.raw)
    {
        for (i = 0; i < count; i++)
        {
            c[i].r = c[i].g = c[i].b = 128;
        }
    }

    if (count == 3)
    {
        float z[3];

        for (i = 0; i < 3; i++)
        {
            z[i] = port_depth_at(&w[1 + i * step]);
        }

        if ((z[0] > 0.0f) && (z[1] > 0.0f) && (z[2] > 0.0f) && have_depth_buffer())
        {
            for (i = 0; i < 3; i++)
            {
                c[i].nearness = 1.0f / z[i];
            }

            p.depth = true;
            p.fade = (code & 2) ? port_depth_fade(&w[1]) : 0;
            depthUsed = true;
        }
    }

    if (depthOnly)
    {
        if (p.fade == 0)
        {
            return length;
        }

        p.depthOnly = true;
    }

    draw_triangle(p, c);

    if (count == 4)
    {
        draw_triangle(p, &c[1]);
    }

    return length;
}

/* codes 0x40 to 0x5F */
static int line(const unsigned int *w)
{
    static const int corners[4] = {2, 2, 3, 4};
    const unsigned int code = w[0] >> 24;
    const bool gouraud = (code & 0x10) != 0;
    const int count = corners[(code >> 2) & 3];
    const int step = 1 + gouraud;
    Corner c[4];
    Paint p = {};
    int i;

    p.texture = TEXTURE_NONE;
    p.dither = g_cfg_dithering && activeDrawEnv.dtd && gouraud;
    p.blend = (code & 2) ? ((activeDrawEnv.tpage >> 5) & 3) : BLEND_NONE;

    for (i = 0; i < count; i++)
    {
        const unsigned int *corner = &w[1 + i * step];

        set_color(&c[i], gouraud ? corner[-1] : w[0]);
        set_place(&c[i], corner[0]);
    }

    for (i = 0; i + 1 < count; i++)
    {
        draw_line(p, c[i], c[i + 1]);
    }

    /* longer lines end with a word of their own */
    return 1 + count * step - gouraud + (count > 2);
}

/* codes 0x60 to 0x7F: sprites and tiles */
static int rectangle(const unsigned int *w)
{
    static const int sizes[4] = {0, 1, 8, 16};
    const unsigned int code = w[0] >> 24;
    const bool textured = (code & 4) != 0;
    int size = sizes[(code >> 3) & 3];
    int length = 2 + textured;
    int width = size, height = size;
    Corner c = {};
    Paint p = {};

    p.texture = TEXTURE_NONE;
    p.raw = textured && (code & 1);
    p.blend = (code & 2) ? ((activeDrawEnv.tpage >> 5) & 3) : BLEND_NONE;
    set_color(&c, w[0]);
    set_place(&c, w[1]);

    if (textured)
    {
        set_texture(&p, (unsigned short)activeDrawEnv.tpage, w[2] >> 16);
        c.u = w[2] & 255;
        c.v = (w[2] >> 8) & 255;
    }

    if (size == 0)
    {
        width = w[length] & 1023;
        height = (w[length] >> 16) & 511;
        length++;
    }

    draw_rectangle(p, c, width, height);

    return length;
}

/* ---- ordering tables -------------------------------------------------------- */

/* PSX RAM's links are 24-bit (port/memory_map.h) */
static unsigned int *next_packet(const unsigned int *packet)
{
    unsigned int address = packet[0] & 0xFFFFFF;

    return (unsigned int *)(size_t)((address < 0x400000) ? (address | 0x80000000u) : address);
}

/* The depths of the polygons that fade, from this one to the end of the list
 * or a new drawing area, before any of them is drawn: a model's far side does
 * not show through it. */
static void draw_fading_depths(const unsigned int *packet, const unsigned int *w)
{
    for (;;)
    {
        const unsigned int *end = packet + 1 + (packet[0] >> 24);

        while (w < end)
        {
            unsigned int code = w[0] >> 24;

            if ((code >= 0x20) && (code < 0x40))
            {
                w += polygon(w, true);
            }
            else if ((code >= 0xE3) && (code <= 0xE5))
            {
                return;
            }
            else if (code >= 0xE0)
            {
                w++;
            }
            else
            {
                break;      /* nothing of a model: on to the next packet */
            }
        }

        if ((packet[0] & 0xFFFFFF) == 0xFFFFFF)
        {
            return;
        }

        packet = next_packet(packet);
        w = packet + 1;
    }
}

static bool starts_fade(const unsigned int *w)
{
    unsigned int code = w[0] >> 24;

    return ((code & 0xE8) == 0x20) && (code & 2) && (port_depth_fade(&w[1]) != 0);
}

/* `single`: one packet, whose link is not used (DrawPrim) */
void port_software_draw(unsigned int *list, int single)
{
    unsigned int *packet = list;
    bool fading = false;

    set_clip();

    for (;;)
    {
        unsigned int *w = packet + 1;
        unsigned int *end = w + (packet[0] >> 24);

        while (w < end)
        {
            const unsigned int code = w[0] >> 24;

            if ((code >= 0x20) && (code < 0x40))
            {
                if (!fading && !single && starts_fade(w))
                {
                    fading = true;
                    draw_fading_depths(packet, w);
                }

                w += polygon(w, false);
            }
            else if ((code >= 0x40) && (code < 0x60))
            {
                w += line(w);
            }
            else if ((code >= 0x60) && (code < 0x80))
            {
                w += rectangle(w);
            }
            else if (code == 0xE6)
            {
                maskSet = (w[0] & 1) ? MASK_BIT : 0;
                maskKeep = (w[0] & 2) ? MASK_BIT : 0;
                w++;
            }
            else
            {
                w += std::max(ParsePrimitive((P_TAG *)(w - 1)), 1);

                if ((code >= 0xE3) && (code <= 0xE5))
                {
                    set_clip();
                    fading = false;
                }
            }
        }

        if (single || ((packet[0] & 0xFFFFFF) == 0xFFFFFF))
        {
            return;
        }

        packet = next_packet(packet);
    }
}

/* ClearImage and GP0(02), which neither the drawing area nor the mask limits */
void port_software_fill(int x, int y, int w, int h, int r, int g, int b)
{
    const Pixel color = (Pixel)pack(r >> 3, g >> 3, b >> 3);
    const int right = clamp(x + w, 0, VRAM_WIDTH), bottom = clamp(y + h, 0, VRAM_HEIGHT);

    x = clamp(x, 0, VRAM_WIDTH);

    for (y = clamp(y, 0, VRAM_HEIGHT); y < bottom; y++)
    {
        for (int i = x; i < right; i++)
        {
            vram[y * VRAM_WIDTH + i] = color;
        }
    }
}

/* a row that MoveImage wrote */
void port_software_moved(unsigned short *row, int w)
{
    if (maskSet != 0)
    {
        while (w-- > 0)
        {
            *row++ |= MASK_BIT;
        }
    }
}

/* a new frame */
void port_software_begin(void)
{
    if (depthUsed)
    {
        memset(depthBuffer, 0, VRAM_WIDTH * VRAM_HEIGHT * sizeof(float));
        depthUsed = false;
    }
}

/* ---- the window ------------------------------------------------------------- */

typedef unsigned int Color;     /* 0x00RRGGBB */

static std::vector<Color> picture;      /* what the next swap shows */
static int pictureWidth, pictureHeight;
static bool pictureReady;
static RECT16 shown;                    /* the area of VRAM last shown */
static int swapInterval;

int port_software_create_window(const char *title, int fullscreen)
{
    Uint32 flags = SDL_WINDOW_RESIZABLE;

    /* the window's own memory, not a texture of some other graphics API */
    SDL_SetHint(SDL_HINT_FRAMEBUFFER_ACCELERATION, "0");

    if (fullscreen)
    {
        flags |= SDL_WINDOW_FULLSCREEN;
    }

    if ((g_windowWidth <= 0) || (g_windowHeight <= 0))
    {
        flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    }

    g_window = SDL_CreateWindow(title, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, g_windowWidth, g_windowHeight, flags);

    if (g_window == NULL)
    {
        printf("[rewraithed] no window: %s\n", SDL_GetError());
        return 0;
    }

    SDL_GetWindowSize(g_window, &g_windowWidth, &g_windowHeight);
    printf("[rewraithed] Software renderer\n");

    return 1;
}

void port_software_swap_interval(int interval)
{
    swapInterval = interval;
}

static void read_vram(int x, int y, int w, int h)
{
    w = clamp(w, 0, VRAM_WIDTH);
    h = clamp(h, 0, VRAM_HEIGHT);
    picture.resize((size_t)w * h);
    pictureWidth = w;
    pictureHeight = h;

    for (int row = 0; row < h; row++)
    {
        const Pixel *from = &vram[((y + row) & (VRAM_HEIGHT - 1)) * VRAM_WIDTH];
        Color *to = &picture[(size_t)row * w];

        for (int i = 0; i < w; i++)
        {
            const Color c = from[(x + i) & (VRAM_WIDTH - 1)];
            const Color spread = ((c & 31) << 19) | ((c & 0x3E0) << 6) | ((c >> 7) & 0xF8);

            to[i] = spread | ((spread >> 5) & 0x070707);
        }
    }
}

void port_software_show_vram(int x, int y, int w, int h)
{
    read_vram(x, y, w, h);
    pictureReady = true;
    shown.x = x;
    shown.y = y;
    shown.w = w;
    shown.h = h;
}

void port_software_show_rgb(const unsigned char *rgb, int w, int h, int stride)
{
    picture.resize((size_t)w * h);
    pictureWidth = w;
    pictureHeight = h;
    pictureReady = true;

    for (int row = 0; (row < h) && (w > 0); row++)
    {
        const unsigned char *from = rgb + (size_t)row * stride;
        Color *to = &picture[(size_t)row * w];

        for (int i = 0; i < w; i++, from += 3)
        {
            to[i] = (from[0] << 16) | (from[1] << 8) | from[2];
        }
    }
}

/* The frame last shown, into (x, y, w, h) of VRAM. It is still in VRAM, most
 * often at that very place. */
void port_software_keep_shown(int x, int y, int w, int h)
{
    if ((shown.w == 0) || ((shown.x == x) && (shown.y == y)))
    {
        return;
    }

    RECT16 from = shown;

    from.w = (short)std::min((int)shown.w, w);
    from.h = (short)std::min((int)shown.h, h);
    MoveImage(&from, x, y);
}

/* a and b mixed, t / 256 of b */
static inline Color mix(Color a, Color b, unsigned int t)
{
    const unsigned int rb = (((a & 0xFF00FF) * (256 - t) + (b & 0xFF00FF) * t) >> 8) & 0xFF00FF;
    const unsigned int g = (((a & 0x00FF00) * (256 - t) + (b & 0x00FF00) * t) >> 8) & 0x00FF00;

    return rb | g;
}

/* Where output pixel `i` of `size` is in a picture of `from` pixels, 1/256ths. */
static inline int source_at(int i, int from, int size)
{
    return clamp((int)(((2 * i + 1) * (long long)from * 128) / size) - 128, 0, (from - 1) * 256);
}

/* The picture, enlarged to the view (4:3 with bars, or all of the window).
 * `stride` is in pixels. */
static void compose(Color *to, int stride, int w, int h)
{
    static std::vector<int> columns;
    static std::vector<Color> wide;     /* the picture's rows, each at the view's width */
    int viewW = w, viewH = h;

    if (g_cfg_pillarbox)
    {
        if (w * 3 > h * 4)
        {
            viewW = h * 4 / 3;
        }
        else
        {
            viewH = w * 3 / 4;
        }
    }

    const int viewX = (w - viewW) / 2, viewY = (h - viewH) / 2;
    const bool empty = (pictureWidth <= 0) || (pictureHeight <= 0) || (viewW <= 0) || (viewH <= 0);

    if (!empty)
    {
        columns.resize(viewW);
        wide.resize((size_t)viewW * pictureHeight);

        for (int x = 0; x < viewW; x++)
        {
            columns[x] = g_port_software_linear ? source_at(x, pictureWidth, viewW)
                : (int)((2 * x + 1) * (long long)pictureWidth / (viewW * 2));
        }

        for (int y = 0; y < pictureHeight; y++)
        {
            const Color *from = &picture[(size_t)y * pictureWidth];
            Color *row = &wide[(size_t)y * viewW];

            if (g_port_software_linear)
            {
                for (int x = 0; x < viewW; x++)
                {
                    const int at = columns[x] >> 8;

                    row[x] = mix(from[at], from[std::min(at + 1, pictureWidth - 1)], columns[x] & 255);
                }
            }
            else
            {
                for (int x = 0; x < viewW; x++)
                {
                    row[x] = from[columns[x]];
                }
            }
        }
    }

    for (int y = 0; y < h; y++, to += stride)
    {
        if (empty || (y < viewY) || (y >= viewY + viewH))
        {
            memset(to, 0, w * sizeof(Color));
            continue;
        }

        memset(to, 0, viewX * sizeof(Color));
        memset(to + viewX + viewW, 0, (w - viewX - viewW) * sizeof(Color));

        if (g_port_software_linear)
        {
            const int at = source_at(y - viewY, pictureHeight, viewH);
            const Color *a = &wide[(size_t)(at >> 8) * viewW];
            const Color *b = &wide[(size_t)std::min((at >> 8) + 1, pictureHeight - 1) * viewW];
            const unsigned int t = at & 255;
            Color *out = to + viewX;

            for (int x = 0; x < viewW; x++)
            {
                out[x] = mix(a[x], b[x], t);
            }
        }
        else
        {
            const int at = (int)((2 * (y - viewY) + 1) * (long long)pictureHeight / (viewH * 2));

            memcpy(to + viewX, &wide[(size_t)at * viewW], viewW * sizeof(Color));
        }
    }
}

/* the picture to show: the display area, if no other was given */
static void need_picture(void)
{
    if (!pictureReady)
    {
        const RECT16 &d = activeDispEnv.disp;

        read_vram(d.x, d.y, d.w, d.h);
    }
}

/* VSync: the desktop's compositor shows a new picture at its next refresh. Without
 * Windows' there is nothing to wait for, and the FPS limit paces the frames. */
static void wait_for_refresh(void)
{
#ifdef _WIN32
    typedef HRESULT(WINAPI *Flush)(void);
    static Flush flush;
    static bool looked;

    if (!looked)
    {
        HMODULE dwm = LoadLibraryA("dwmapi.dll");

        looked = true;
        flush = (dwm != NULL) ? (Flush)GetProcAddress(dwm, "DwmFlush") : NULL;
    }

    if (flush != NULL)
    {
        flush();
    }
#endif
}

static void present(void)
{
    static std::vector<Color> converted;
    SDL_Surface *surface = SDL_GetWindowSurface(g_window);     /* a new one when the size changed */

    if ((surface == NULL) || (SDL_LockSurface(surface) != 0))
    {
        return;
    }

    if ((surface->format->format == SDL_PIXELFORMAT_RGB888) || (surface->format->format == SDL_PIXELFORMAT_ARGB8888))
    {
        compose((Color *)surface->pixels, surface->pitch / 4, surface->w, surface->h);
    }
    else
    {
        converted.resize((size_t)surface->w * surface->h);
        compose(converted.data(), surface->w, surface->w, surface->h);
        SDL_ConvertPixels(surface->w, surface->h, SDL_PIXELFORMAT_RGB888, converted.data(), surface->w * 4,
            surface->format->format, surface->pixels, surface->pitch);
    }

    SDL_UnlockSurface(surface);
    SDL_UpdateWindowSurface(g_window);
}

void port_software_swap(void)
{
    need_picture();
    present();
    pictureReady = false;

    if (swapInterval > 0)
    {
        wait_for_refresh();
    }
}

void port_software_black(void)
{
    pictureWidth = 0;
    pictureHeight = 0;
    present();
    pictureReady = false;
}

void port_software_read_window(unsigned char *bgrx, int w, int h)
{
    need_picture();
    compose((Color *)bgrx + (size_t)(h - 1) * w, -w, w, h);
}

/* F12: the picture without the bars, at the size it has in the window */
void port_software_screenshot(void)
{
    int w = g_windowWidth, h = g_windowHeight;

    if (g_cfg_pillarbox)
    {
        if (w * 3 > h * 4)
        {
            w = h * 4 / 3;
        }
        else
        {
            h = w * 3 / 4;
        }
    }

    if ((w <= 0) || (h <= 0))
    {
        return;
    }

    std::vector<Color> pixels((size_t)w * h);
    const int pillarbox = g_cfg_pillarbox;

    need_picture();
    g_cfg_pillarbox = 0;
    compose(pixels.data(), w, w, h);
    g_cfg_pillarbox = pillarbox;

    for (size_t i = 0; i < pixels.size(); i++)
    {
        const Color c = pixels[i];

        pixels[i] = 0xFF000000 | ((c & 255) << 16) | (c & 0xFF00) | ((c >> 16) & 255);
    }

    port_save_screenshot((const unsigned char *)pixels.data(), w, h);
}
