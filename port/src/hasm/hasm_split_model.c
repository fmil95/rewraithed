/*
 * C version of the routines in HASM_1.s that draw a model which a plane cuts in two:
 * a character that dissolves or comes back. The part under the plane is drawn or not.
 * port/tests/native/hasm.c compares it with the assembly.
 */
#include "common.h"
#include "Game/HASM.h"
#include "Game/VM.h"
#include "hasm_polygon.h"

/* MFace.flags */
#define FACE_GOURAUD        0x1
#define FACE_TEXTURED       0x2
#define FACE_MEAN_DEPTH     0x4     /* of its corners, and not the depth of the farthest one */
#define FACE_UNLIT          0x8
#define FACE_HIDDEN         0x10

#define FLAG_TOO_NEAR       0x60000 /* the GTE's flag register */

typedef struct
{
    const Model *model;
    const VertexPool *pool;     /* positions relative to the plane: z above 0 is over it */
    Polygons out;
} Drawing;

/* a corner of a part of a face */
typedef struct
{
    SVECTOR position;
    unsigned char u, v;
    const Normal *normal;
    unsigned int color;         /* from the light, if the face has a texture and Gouraud shading */
} Corner;

static void load_normals(const Corner *const c[3])
{
    gte_ldv3(c[0]->normal, c[1]->normal, c[2]->normal);
}

/* The first texture word also has the CLUT, and the second one the texture page. */
static void set_texture(unsigned int *uv0, unsigned int *uv1, unsigned int *uv2, const Corner *const c[3],
    const TextureMT3 *texture, int tpage)
{
    *uv0 = c[0]->u | (c[0]->v << 8) | (texture->clut << 16);
    *uv1 = c[1]->u | (c[1]->v << 8) | (tpage << 16);
    *uv2 = c[2]->u | (c[2]->v << 8);
}

static void draw_flat(Polygons *out, int depth, const MFace *face, const Corner *const c[3], unsigned int blend)
{
    unsigned int *prim = out->prim;
    unsigned int color = face->color;

    if (!(face->flags & FACE_UNLIT))
    {
        gte_ldv0(c[0]->normal);
        MTC2(color, 6);
        gte_ncds();
        color = MFC2(22);
    }

    prim[1] = color | blend;
    gte_stsxy3(&prim[2], &prim[3], &prim[4]);
    hasm_add_polygon(out, depth, 4);
}

/* In fog, the assembly leaves out the corners, and the polygon has those of an old one. */
static void draw_gouraud(Polygons *out, int depth, const MFace *face, const Corner *const c[3], unsigned int blend)
{
    unsigned int *prim;

    load_normals(c);
    MTC2(face->color, 6);
    gte_ncdt();

    if (blend && (MFC2(8) == 0))
    {
        /* Without a texture page, the drawing mode has the blending. It and the
         * polygon are one entry of the ordering table. */
        out->prim[1] = 0xE1000268;
        prim = out->prim + 1;
        hasm_add_polygon(out, depth, 7);
    }
    else
    {
        prim = out->prim;
        hasm_add_polygon(out, depth, 6);
    }

    gte_strgb3(&prim[1], &prim[3], &prim[5]);
    prim[1] |= blend;
    gte_stsxy3(&prim[2], &prim[4], &prim[6]);
}

static void draw_flat_textured(Polygons *out, int depth, const MFace *face, const TextureMT3 *texture,
    const Corner *const c[3], unsigned int blend, int inFog)
{
    unsigned int *prim = out->prim;
    unsigned int color = texture->color;
    int tpage = texture->tpage;

    if (inFog)
    {
        color = (color | COLOR_BLENDED) & ~0x10000000;
        tpage |= TPAGE_ADD;
    }

    if (inFog || !(face->flags & FACE_UNLIT))
    {
        gte_ldv0(c[0]->normal);
        MTC2(color, 6);
        gte_ncds();
        color = MFC2(22);
    }

    prim[1] = color | blend;
    gte_stsxy3(&prim[2], &prim[4], &prim[6]);
    set_texture(&prim[3], &prim[5], &prim[7], c, texture, tpage);
    hasm_add_polygon(out, depth, 7);
}

static void draw_gouraud_textured(Polygons *out, int depth, const TextureMT3 *texture, const Corner *const c[3],
    unsigned int blend, int inFog)
{
    unsigned int *prim = out->prim;
    int tpage = texture->tpage;
    int i;

    if (inFog)
    {
        tpage |= TPAGE_ADD;
    }
    else if (modelFadeValue != 0)
    {
        tpage = (tpage & ~TPAGE_BLENDING) | TPAGE_ADD;
    }

    for (i = 0; i < 3; i++)
    {
        prim[1 + i * 3] = 0x34000000 | (inFog ? COLOR_BLENDED | (c[i]->color & RGB) : c[i]->color & (COLOR_BLENDED | RGB));
    }

    prim[1] |= blend;
    gte_stsxy3(&prim[2], &prim[5], &prim[8]);
    set_texture(&prim[3], &prim[6], &prim[9], c, texture, tpage);
    hasm_add_polygon(out, depth, 9);
}

static int part_depth(const MFace *face)
{
    int z0 = MFC2(17);
    int z1 = MFC2(18);
    int z2 = MFC2(19);
    int farthest = (z0 < z1) ? z1 : z0;

    if (face->flags & FACE_MEAN_DEPTH)
    {
        gte_avsz3();

        return MFC2(7) << 2;
    }

    farthest = (farthest < z2) ? z2 : farthest;

    return farthest & ~3;
}

/* `blend`: COLOR_BLENDED or 0 */
static void draw_part(Drawing *d, const MFace *face, const Corner *c0, const Corner *c1, const Corner *c2, unsigned int blend)
{
    const Corner *const c[3] = { c0, c1, c2 };
    const TextureMT3 *texture = (const TextureMT3 *)face->color;
    int depth;
    int inFog;

    gte_ldv3(&c0->position, &c1->position, &c2->position);
    gte_rtpt();

    if (CFC2(31) & FLAG_TOO_NEAR)
    {
        return;
    }

    gte_nclip();

    if (!d->out.hasCornerDepth && ((int)MFC2(24) >= 0))
    {
        return;
    }

    d->out.cornerDepth[0] = MFC2(17);
    d->out.cornerDepth[1] = MFC2(18);
    d->out.cornerDepth[2] = MFC2(19);

    inFog = MFC2(8) != 0;
    depth = part_depth(face);

    if (face->flags & FACE_TEXTURED)
    {
        depth += (signed char)texture->sortPush * 8;
    }

    if ((depth <= 0) || (depth >= MAX_DEPTH))
    {
        return;
    }

    switch (face->flags & (FACE_GOURAUD | FACE_TEXTURED))
    {
    case 0:
        draw_flat(&d->out, depth, face, c, blend);
        break;

    case FACE_GOURAUD:
        if (inFog)
        {
            unsigned int saved[3];

            hasm_begin_fog_color(saved);
            draw_gouraud(&d->out, depth, face, c, blend);
            hasm_end_fog_color(saved);
        }
        else
        {
            draw_gouraud(&d->out, depth, face, c, blend);
        }
        break;

    case FACE_TEXTURED:
        draw_flat_textured(&d->out, depth, face, texture, c, blend, inFog);

        if (inFog)
        {
            hasm_draw_fog(&d->out, depth);
        }
        break;

    default:
        d->out.fade = (d->out.hasCornerDepth && !inFog) ? modelFadeValue : 0;
        draw_gouraud_textured(&d->out, depth, texture, c, blend, inFog);

        if (inFog)
        {
            hasm_draw_fog(&d->out, depth);
        }
        else if ((modelFadeValue != 0) && (d->out.fade == 0))
        {
            gte_lddp(modelFadeValue);
            hasm_draw_background(&d->out, depth);
        }

        d->out.fade = 0;
        break;
    }
}

/* The corners of a face, and their light */
static void load_corners(const Drawing *d, const MFace *face, Corner corner[3])
{
    const unsigned short *number = &face->face.v0;
    int i;

    for (i = 0; i < 3; i++)
    {
        const PVertex *vertex = &d->pool->vertex[number[i]];

        corner[i].position.vx = vertex->x;
        corner[i].position.vy = vertex->y;
        corner[i].position.vz = (short)vertex->otz;
        corner[i].position.pad = 0;
        corner[i].u = 0;
        corner[i].v = 0;
        corner[i].color = 0;
        corner[i].normal = &gNormalList[(face->flags & FACE_GOURAUD) ?
            d->model->vertexList[number[i]].normal : face->normal];

        if (face->flags & FACE_TEXTURED)
        {
            /* u and v are 4 bytes apart */
            const unsigned char *uv = (const unsigned char *)face->color + i * 4;

            corner[i].u = uv[0];
            corner[i].v = uv[1];

            if (face->flags & FACE_GOURAUD)
            {
                corner[i].color = *(const unsigned int *)&d->pool->color[number[i]];
            }
        }
    }

    if ((face->flags & (FACE_GOURAUD | FACE_TEXTURED)) == FACE_GOURAUD)
    {
        /* The assembly reuses the register of this normal's address, and reads zeros. The
         * corner only has the light from everywhere. The game looks like this, so it stays. */
        static const Normal none;

        corner[1].normal = &none;
    }
}

/* Where the plane cuts an edge, z / height of the way from a, over it, to b. The
 * light is not between them: the assembly has that of one or the other. */
static void cut_edge(Corner *cut, const Corner *a, const Corner *b)
{
    int z = a->position.vz;
    int height = z - b->position.vz;

    cut->position.vx = a->position.vx + (b->position.vx - a->position.vx) * z / height;
    cut->position.vy = a->position.vy + (b->position.vy - a->position.vy) * z / height;
    cut->position.vz = 0;
    cut->position.pad = 0;
    cut->u = a->u + (b->u - a->u) * z / height;
    cut->v = a->v + (b->v - a->v) * z / height;
}

static void set_light(Corner *corner, const Corner *from)
{
    corner->normal = from->normal;
    corner->color = from->color;
}

/* Only corner a is over the plane. The other two are in the order of the face. */
static void draw_one_above(Drawing *d, const MFace *face, const Corner *a, const Corner *b, const Corner *c, unsigned int blend)
{
    Corner ab, ac;

    cut_edge(&ab, a, b);
    cut_edge(&ac, a, c);
    set_light(&ab, b);
    set_light(&ac, c);
    draw_part(d, face, a, &ab, &ac, blend);

    if (draw_belowSplit)
    {
        draw_part(d, face, &ab, b, &ac, 0);
        draw_part(d, face, &ac, b, c, 0);
    }
}

/* Only corner c, the face's corner `number`, is under the plane. */
static void draw_two_above(Drawing *d, const MFace *face, const Corner *a, const Corner *b, const Corner *c, int number,
    unsigned int blend)
{
    Corner ac, bc;

    cut_edge(&ac, a, c);
    cut_edge(&bc, b, c);
    set_light(&ac, a);
    set_light(&bc, b);
    draw_part(d, face, a, b, &bc, blend);
    draw_part(d, face, a, &bc, &ac, blend);

    if (draw_belowSplit)
    {
        /* The assembly has a copy of this for each corner. They are not the same:
         * one has the other light, and one is semi-transparent. */
        Corner under = *c;

        set_light(&under, (number == 1) ? b : a);
        draw_part(d, face, &ac, &bc, &under, (number == 0) ? COLOR_BLENDED : 0);
    }
}

/* Returns the end of the polygons. */
unsigned long *DRAW_SplitModel_S(Model *model, Instance *instance, VertexPool *textexPool, MATRIX *transform,
    PrimPool *primPool, unsigned long **ot)
{
    const unsigned int *lastPrim = (const unsigned int *)primPool->lastPrim;
    unsigned int blend = (modelFadeValue != 0) ? COLOR_BLENDED : 0;
    Drawing d;
    int i;

    (void)instance;

    d.model = model;
    d.pool = textexPool;
    d.out.ot = ot;
    d.out.prim = (unsigned int *)primPool->nextPrim;
    d.out.hasCornerDepth = hasm_is_port_model(model);
    d.out.fade = 0;

    gte_SetRotMatrix(transform);
    gte_SetTransMatrix(transform);

    for (i = 0; (i < model->numFaces) && (d.out.prim < lastPrim); i++)
    {
        const MFace *face = &model->faceList[i];
        Corner corner[3];
        int above[3];
        int count;
        int j;

        if (face->flags & FACE_HIDDEN)
        {
            continue;
        }

        load_corners(&d, face, corner);

        for (j = 0; j < 3; j++)
        {
            above[j] = corner[j].position.vz > 0;
        }

        count = above[0] + above[1] + above[2];

        if (count == 3)
        {
            draw_part(&d, face, &corner[0], &corner[1], &corner[2], blend);
        }
        else if (count == 0)
        {
            if (draw_belowSplit)
            {
                draw_part(&d, face, &corner[0], &corner[1], &corner[2], COLOR_BLENDED);
            }
        }
        else
        {
            /* the corner on its own side of the plane */
            int single = (above[0] == above[1]) ? 2 : (above[0] == above[2]) ? 1 : 0;
            const Corner *next = &corner[(single + 1) % 3];
            const Corner *last = &corner[(single + 2) % 3];

            if (count == 1)
            {
                draw_one_above(&d, face, &corner[single], next, last, blend);
            }
            else
            {
                draw_two_above(&d, face, next, last, &corner[single], single, blend);
            }
        }
    }

    return (unsigned long *)d.out.prim;
}
