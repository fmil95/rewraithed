/*
 * C version of the routine in HASM_1.s that draws the faces of an animated model.
 * port/tests/native/hasm.c compares it with the assembly.
 */
#include "common.h"
#include "Game/HASM.h"
#include "Game/FONT.h"
#include "Game/GAMELOOP.h"
#include "Game/VM.h"
#include "port/pgxp.h"
#include "hasm_math.h"
#include "hasm_polygon.h"

/* MFace.flags */
#define FACE_GOURAUD        0x1
#define FACE_TEXTURED       0x2
#define FACE_MEAN_DEPTH     0x4     /* of its corners, and not the depth of the farthest one */
#define FACE_HIDDEN         0x10

#define TEXTURE_HAS_HOLES   0x10    /* TextureMT3.pad1: transparent texels */
#define COLOR_RAW           0x01000000  /* bit of a polygon's code: the texture without the colour */

/* of the colours from PIPE3D_TransformAnimatedInstanceVertices_S, in all three corners */
#define COLOR_NO_TEXTURE    0x80000000
#define COLOR_IS_LIT        0x01000000

typedef struct
{
    const MVertex *modelVertices;
    const unsigned int *colors;
    Polygons out;
    int fade;
} Drawing;

/* a face, and its corners on the screen in the GTE */
typedef struct
{
    const MFace *face;
    const TextureMT3 *texture;
    int depth;                  /* offset in the ordering table */
} Corners;

static void load_normal(const MFace *face)
{
    gte_ldv0(&gNormalList[face->normal]);
}

static void load_vertex_normals(const Drawing *d, const MFace *face)
{
    gte_ldv3(&gNormalList[(short)d->modelVertices[face->face.v0].normal],
        &gNormalList[(short)d->modelVertices[face->face.v1].normal],
        &gNormalList[(short)d->modelVertices[face->face.v2].normal]);
}

/* The words of a texture: u and v, with the CLUT and the texture page in the first two */
static void set_texture(unsigned int *uv0, unsigned int *uv1, unsigned int *uv2, const TextureMT3 *texture)
{
    const unsigned int *words = (const unsigned int *)texture;

    *uv0 = words[0];
    *uv1 = words[1];
    *uv2 = words[2];
}

/* `color`: of the face, before the light */
static void draw_flat(Drawing *d, const Corners *c, unsigned int color)
{
    unsigned int *prim = d->out.prim;

    load_normal(c->face);
    MTC2(color, 6);
    gte_ncds();
    gte_strgb(&prim[1]);
    gte_stsxy3(&prim[2], &prim[3], &prim[4]);
    hasm_add_polygon(&d->out, c->depth, 4);
}

static void draw_gouraud(Drawing *d, const Corners *c, unsigned int color)
{
    unsigned int *prim = d->out.prim;

    load_vertex_normals(d, c->face);
    MTC2(color, 6);
    gte_ncdt();
    gte_strgb3(&prim[1], &prim[3], &prim[5]);
    gte_stsxy3(&prim[2], &prim[4], &prim[6]);
    hasm_add_polygon(&d->out, c->depth, 6);
}

/* The corners already have their light. */
static void draw_lit(Drawing *d, const Corners *c, unsigned int color0, unsigned int color1, unsigned int color2)
{
    unsigned int *prim = d->out.prim;

    prim[1] = 0x30000000 | (color0 & RGB);
    prim[3] = 0x30000000 | (color1 & RGB);
    prim[5] = 0x30000000 | (color2 & RGB);
    gte_stsxy3(&prim[2], &prim[4], &prim[6]);
    hasm_add_polygon(&d->out, c->depth, 6);
}

/* Returns the polygon, for a change to its texture page (the upper half of word 5) */
static unsigned int *draw_flat_textured(Drawing *d, const Corners *c, unsigned int color)
{
    unsigned int *prim = d->out.prim;

    load_normal(c->face);
    MTC2(color, 6);
    gte_ncds();
    gte_strgb(&prim[1]);
    gte_stsxy3(&prim[2], &prim[4], &prim[6]);
    set_texture(&prim[3], &prim[5], &prim[7], c->texture);
    hasm_add_polygon(&d->out, c->depth, 7);

    return prim;
}

/* The same, in word 6 */
static unsigned int *draw_gouraud_textured(Drawing *d, const Corners *c, unsigned int color0, unsigned int color1,
    unsigned int color2)
{
    unsigned int *prim = d->out.prim;

    prim[1] = color0;
    prim[4] = color1;
    prim[7] = color2;
    gte_stsxy3(&prim[2], &prim[5], &prim[8]);
    set_texture(&prim[3], &prim[6], &prim[9], c->texture);
    hasm_add_polygon(&d->out, c->depth, 9);

    return prim;
}

/* Fog on a texture is another polygon over it, with the fog's part of the colour. */
static void draw_fog(Drawing *d, const Corners *c)
{
    if (!(c->texture->pad1 & TEXTURE_HAS_HOLES))
    {
        hasm_draw_fog(&d->out, c->depth);
    }
    else
    {
        /* with the holes of the texture */
        unsigned int *prim;
        unsigned int color;

        MTC2(depthQBackColor, 6);
        gte_dpcs();
        color = (0x34000000 | depthQBackColor) - MFC2(22);
        prim = draw_gouraud_textured(d, c, color, color, color);
        ((unsigned short *)prim)[7] = SpecialFogClut;
    }
}

static void draw_untextured(Drawing *d, const Corners *c)
{
    const MFace *face = c->face;

    if (face->flags & FACE_GOURAUD)
    {
        unsigned int color1 = d->colors[face->face.v1];
        unsigned int color2 = d->colors[face->face.v2];

        if (d->colors[face->face.v0] & color1 & color2 & COLOR_IS_LIT)
        {
            /* The assembly has the vertex numbers in the register by now, and not
             * the first corner's colour. The game looks like this, so it stays. */
            draw_lit(d, c, *(const unsigned int *)face, color1, color2);
        }
        else
        {
            draw_gouraud(d, c, face->color);
        }
    }
    else
    {
        draw_flat(d, c, face->color);
    }
}

/* `small`: too small for the difference between flat and Gouraud to show */
static void draw_textured(Drawing *d, const Corners *c, int small)
{
    const MFace *face = c->face;
    const TextureMT3 *texture = c->texture;
    int blended = (texture->color & COLOR_BLENDED) != 0;
    int hasHoles = (texture->pad1 & TEXTURE_HAS_HOLES) != 0;
    unsigned int color = texture->color;

    if (d->fade)
    {
        color = (color & ~COLOR_RAW) | COLOR_BLENDED;

        if (d->out.hasCornerDepth && !blended)
        {
            /* the renderer darkens the picture behind it */
            d->out.fade = modelFadeValue;
            hasHoles = 0;
        }
    }

    if (small || !(face->flags & FACE_GOURAUD))
    {
        unsigned int *prim = draw_flat_textured(d, c, color);

        prim[1] &= ~0x10000000;

        if (d->fade)
        {
            prim[5] = (prim[5] & ~(TPAGE_BLENDING << 16)) | (TPAGE_ADD << 16);
        }
    }
    else
    {
        unsigned int color0 = d->colors[face->face.v0];
        unsigned int color1 = d->colors[face->face.v1];
        unsigned int color2 = d->colors[face->face.v2];
        unsigned int *prim;

        if (color0 & color1 & color2 & COLOR_NO_TEXTURE)
        {
            d->out.fade = 0;
            draw_untextured(d, c);
            return;
        }

        color &= ~RGB;
        prim = draw_gouraud_textured(d, c, color | (color0 & RGB), color | (color1 & RGB), color | (color2 & RGB));

        if (d->fade && !blended)
        {
            prim[6] = (prim[6] & ~(TPAGE_BLENDING << 16)) | (hasHoles ? 0 : TPAGE_ADD << 16);
        }
    }

    if (d->out.fade != 0)
    {
        d->out.fade = 0;
    }
    else if (d->fade && !blended && !hasHoles)
    {
        hasm_draw_background(&d->out, c->depth);
    }
}

static void draw_textured_in_fog(Drawing *d, const Corners *c, int small)
{
    const MFace *face = c->face;

    if (small || !(face->flags & FACE_GOURAUD))
    {
        unsigned int *prim = draw_flat_textured(d, c, (c->texture->color | COLOR_BLENDED) & ~0x10000000);

        prim[5] |= TPAGE_ADD << 16;
    }
    else
    {
        unsigned int *prim = draw_gouraud_textured(d, c,
            0x34000000 | COLOR_BLENDED | (d->colors[face->face.v0] & RGB),
            d->colors[face->face.v1] | COLOR_BLENDED,
            d->colors[face->face.v2] | COLOR_BLENDED);

        prim[6] |= TPAGE_ADD << 16;
    }

    draw_fog(d, c);
}

/* Without a texture, the light has the fog in it. */
static void draw_untextured_in_fog(Drawing *d, const Corners *c)
{
    unsigned int saved[3];

    hasm_begin_fog_color(saved);

    if (c->face->flags & FACE_GOURAUD)
    {
        draw_gouraud(d, c, c->face->color);
    }
    else
    {
        draw_flat(d, c, c->face->color);
    }

    hasm_end_fog_color(saved);
}

/* PGXP follows the corners from the vertex pool to the GTE and to the polygon. */
static void load_corner(const PVertex *vertex, int reg)
{
    MTC2(*(const unsigned int *)vertex, reg);
    port_pgxp_load((unsigned int)vertex, reg);
}

static int face_depth(const MFace *face, long z0, long z1, long z2)
{
    long farthest;

    MTC2(z0, 17);
    MTC2(z1, 18);
    MTC2(z2, 19);

    if (face->flags & FACE_MEAN_DEPTH)
    {
        gte_avsz3();

        return MFC2(7) << 2;
    }

    farthest = (z0 < z1) ? z1 : z0;
    farthest = (farthest < z2) ? z2 : farthest;

    return farthest & 0xFFFC;
}

/* Returns the end of the polygons. The caller set the fog of the model in the GTE,
 * and checked that they have room. */
int *DRAW_AnimatedModel_S(Model *model, PVertex *poolVertex, PrimPool *primPool, unsigned long **ot, CVECTOR *vertexColor)
{
    Drawing d;
    int inFog = (modelFadeValue == 0) && (depthQFogFar >= depthQBlendStart) && (MFC2(8) != 0);
    int isPort = hasm_is_port_model(model);
    int i;

    d.modelVertices = model->vertexList;
    d.colors = (const unsigned int *)vertexColor;
    d.out.ot = ot;
    d.out.prim = (unsigned int *)primPool->nextPrim;
    d.out.hasCornerDepth = isPort;
    d.out.fade = 0;
    d.fade = modelFadeValue != 0;

    if ((model->numFaces != 0) && d.fade)
    {
        gte_lddp(modelFadeValue);
    }

    for (i = 0; i < model->numFaces; i++)
    {
        const MFace *face = &model->faceList[i];
        const PVertex *v0 = &poolVertex[face->face.v0];
        const PVertex *v1 = &poolVertex[face->face.v1];
        const PVertex *v2 = &poolVertex[face->face.v2];
        Corners c;
        int size;

        if (face->flags & FACE_HIDDEN)
        {
            continue;
        }

        load_corner(v0, 12);
        load_corner(v2, 14);
        load_corner(v1, 13);
        gte_nclip();

        /* negative in front */
        size = MFC2(24);

        if (gameTrackerX.gameData.asmData.drawBackFaces != 0)
        {
            size = -size;
        }

        if (isPort)
        {
            /* From both sides, always with the light of the corners: that of the face is
             * for its front. Also without a size: that is in whole pixels, and with PGXP
             * a thin face has one between them. */
            size = -0x10000;
        }

        if ((size >= -1) || hasm_off_screen())
        {
            continue;
        }

        d.out.cornerDepth[0] = v0->otz;
        d.out.cornerDepth[1] = v1->otz;
        d.out.cornerDepth[2] = v2->otz;

        c.face = face;
        c.texture = NULL;
        c.depth = face_depth(face, v0->otz, v1->otz, v2->otz);

        /* A colour is above 0. The addresses of textures are negative. */
        if (face->color <= 0)
        {
            c.texture = hasm_input((const void *)face->color);
            c.depth += (signed char)c.texture->sortPush * 8;
        }

        if ((c.depth <= 0) || (c.depth >= MAX_DEPTH))
        {
            continue;
        }

        if (!(face->flags & FACE_TEXTURED))
        {
            if (inFog)
            {
                draw_untextured_in_fog(&d, &c);
            }
            else
            {
                draw_untextured(&d, &c);
            }
        }
        else if (inFog && !(c.texture->color & COLOR_BLENDED))
        {
            draw_textured_in_fog(&d, &c, size >= -5);
        }
        else
        {
            draw_textured(&d, &c, size >= -5);
        }
    }

    return (int *)d.out.prim;
}
