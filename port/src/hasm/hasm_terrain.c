/*
 * C versions of the routines in HASM_1.s that draw the terrain.
 * port/tests/native/hasm.c compares them with the assembly.
 */
#include "common.h"
#include "Game/HASM.h"
#include "Game/DRAW.h"
#include "Game/FONT.h"
#include "Game/GAMELOOP.h"
#include "port/terrain_light.h"
#include "hasm_math.h"

/* BSPLeaf.flags */
#define LEAF_DRAWN          0x2

/* TFace.attr */
#define FACE_NO_FOG_OVERLAY 0x1
#define FACE_SECOND_OF_QUAD 0x2     /* divided if the face before it was */
#define FACE_HIDDEN         0x4
#define FACE_FADES_NEAR     0x8     /* to the fog's colour, towards the camera */

/* the GTE's flag register: a vertex too near, or too far from the screen */
#define FLAG_DEPTH          0x00040000
#define FLAG_DIVIDE         0x00020000
#define FLAG_SCREEN         0x00006000

#define COLOR_BLENDED       0x02000000  /* bit of a polygon's code: semi-transparent */
#define TPAGE_ADD           0x20    /* the blending of a texture page: background + polygon */
#define TPAGE_BLENDING      0x60

#define RGB                 0x00FFFFFF
#define SCREEN_CORNER       0x00F00200  /* 512, 240 */
#define SIGNS               0x80008000
#define MIN_DEPTH           160
#define MAX_DEPTH           0x3000
#define DIVIDE_DEPTH        640     /* nearer faces are divided, */
#define DIVIDE_SIZE         20000   /* and larger ones (twice the area on the screen) */
#define POLYGON_WIDTH       1024    /* what the PSX's GPU can draw */
#define POLYGON_HEIGHT      512
#define LEAF_PRIMS          0xC00   /* bytes of polygons to have left for a leaf */

typedef struct
{
    TVertex *vertices;
    const char *textures;
    unsigned long **ot;
    unsigned int *prim;         /* the next polygon */
    TerrainLight light;
    int divided;                /* the last face was too large */
} Drawing;

/* a corner of a part of a face */
typedef struct
{
    SVECTOR position;
    UVTYPE uv;
    unsigned int color;
} Corner;

/* Puts the polygon in front of what the ordering table has at `depth`. `size` is
 * in words, without the link. */
static void add_polygon(Drawing *d, int depth, int size)
{
    unsigned int *entry = (unsigned int *)((char *)d->ot + depth);

    d->prim[0] = *entry | (size << 24);
    *entry = (unsigned int)d->prim & RGB;
    d->prim += size + 1;
}

static int off_screen(void)
{
    unsigned int a = MFC2(12);
    unsigned int b = MFC2(13);
    unsigned int c = MFC2(14);

    return ((a & b & c & SIGNS) != 0) ||
        (((SCREEN_CORNER - a) & (SCREEN_CORNER - b) & (SCREEN_CORNER - c) & SIGNS) != 0);
}

/* The light is a cube, and adds the more the nearer the vertex is to its centre. */
static unsigned int light_vertex(const TerrainLight *light, const TVertex *vertex, unsigned int color)
{
    int x = abs(vertex->vertex.x - light->position.x);
    int y = abs(vertex->vertex.y - light->position.y);
    int z = abs(vertex->vertex.z - light->position.z);
    int distance = (x < y) ? y : x;

    distance = (distance < z) ? z : distance;

    if (distance >= light->light->radius)
    {
        return color;
    }

    gte_ldlvl(&light->light->r);
    gte_lddp((light->light->radius - distance) * 16);
    MTC2(color, 6);
    MTC2((color & 0xFF) << 4, 25);
    MTC2(((color >> 8) & 0xFF) << 4, 26);
    MTC2(((color >> 16) & 0xFF) << 4, 27);
    gte_gpl12();

    return MFC2(22);
}

/* `amount`: of the fog's colour, up to 4096 */
static unsigned int add_fog(unsigned int color, int amount)
{
    MTC2(color, 6);
    gte_lddp(amount);
    gte_dpcs();

    return MFC2(22);
}

static void fade_near(unsigned int color[3])
{
    int i;

    for (i = 0; i < 3; i++)
    {
        int z = MFC2(17 + i);

        color[i] = add_fog(color[i], (z < 4096) ? 4096 - z : 0);
    }
}

/* Corners in PsyQ's order: u, v and a colour each. Their positions are in the GTE. */
static void set_textured(unsigned int *prim, const unsigned int color[3], const unsigned int uv[3])
{
    int i;

    for (i = 0; i < 3; i++)
    {
        prim[1 + i * 3] = color[i];
        prim[3 + i * 3] = uv[i];
    }

    gte_stsxy3(&prim[2], &prim[5], &prim[8]);
}

/*
 * A distant texture has its fog in another polygon under it, to which the texture
 * then adds its colours. `fog`: how much each corner has.
 */
static void draw_fog(Drawing *d, int depth, const unsigned int uv[3], int hasHoles, const int fog[3])
{
    unsigned int *prim = d->prim;
    unsigned int color[3];
    int i;

    for (i = 0; i < 3; i++)
    {
        color[i] = depthQBackColor - add_fog(depthQBackColor, fog[i]);
    }

    if (!hasHoles)
    {
        prim[1] = 0xE1000640;       /* drawing mode, without a texture */
        prim[2] = 0x30000000 | color[0];
        prim[4] = color[1];
        prim[6] = color[2];
        gte_stsxy3(&prim[3], &prim[5], &prim[7]);
        add_polygon(d, depth, 7);
    }
    else
    {
        /* with the holes of the texture */
        color[0] |= 0x34000000;
        set_textured(prim, color, uv);
        prim[6] &= ~(TPAGE_BLENDING << 16);
        ((unsigned short *)prim)[7] = SpecialFogClut;
        add_polygon(d, depth, 9);
    }
}

/* A part of a face. The near clip draws it if it crosses the camera's plane, or is
 * too large for the GPU. Returns 0 if the part faces away, or the clip drew nothing. */
static int draw_part(Drawing *d, const Corner *c0, const Corner *c1, const Corner *c2, int sortPush)
{
    unsigned int *prim = d->prim;
    int x[3], y[3];
    int flag;
    int depth = 0;
    int clip;
    int i;

    gte_ldv3(&c0->position, &c1->position, &c2->position);
    gte_rtpt();
    flag = CFC2(31);

    /* The near clip takes these from the polygon and from the GTE. */
    prim[3] = *(const unsigned int *)&c0->uv;
    prim[6] = *(const unsigned int *)&c1->uv;
    prim[9] = *(const unsigned int *)&c2->uv;
    MTC2(c0->color, 20);
    MTC2(c1->color, 21);
    MTC2(c2->color, 22);
    MTC2(c0->color, 6);
    gte_nclip();

    if (off_screen())
    {
        return 1;
    }

    clip = (flag & (FLAG_DEPTH | FLAG_DIVIDE | FLAG_SCREEN)) != 0;

    if (!clip)
    {
        int z0 = MFC2(17);
        int z1 = MFC2(18);
        int z2 = MFC2(19);

        if ((int)MFC2(24) >= 0)
        {
            return 0;
        }

        depth = (z0 < z1) ? z1 : z0;
        depth = (depth < z2) ? z2 : depth;
        depth = (depth & 0xFFFC) + sortPush * 16;

        if ((depth < MIN_DEPTH) || (depth >= MAX_DEPTH))
        {
            return 1;
        }

        gte_dpct();

        for (i = 0; i < 3; i++)
        {
            x[i] = (short)MFC2(12 + i);
            y[i] = (int)MFC2(12 + i) >> 16;
        }

        for (i = 0; i < 3; i++)
        {
            int next = (i + 1) % 3;

            clip |= (abs(x[i] - x[next]) >= POLYGON_WIDTH) || (abs(y[i] - y[next]) >= POLYGON_HEIGHT);
        }
    }

    if (clip)
    {
        unsigned int *end = (unsigned int *)DRAW_Zclip_subdiv((POLY_GT3 *)prim, d->ot, 0);

        if (end == NULL)
        {
            return 0;
        }

        d->prim = end;

        return 1;
    }

    gte_strgb3(&prim[1], &prim[4], &prim[7]);
    gte_stsxy3(&prim[2], &prim[5], &prim[8]);
    add_polygon(d, depth, 9);

    return 1;
}

/* The corner between two others. The CLUT, the texture page and the code are not
 * between them: see draw_divided. */
static void set_middle(Corner *middle, const Corner *a, const Corner *b)
{
    const unsigned char *colorA = (const unsigned char *)&a->color;
    const unsigned char *colorB = (const unsigned char *)&b->color;
    unsigned char *color = (unsigned char *)&middle->color;
    int i;

    middle->position.vx = (a->position.vx + b->position.vx) >> 1;
    middle->position.vy = (a->position.vy + b->position.vy) >> 1;
    middle->position.vz = (a->position.vz + b->position.vz) >> 1;
    middle->position.pad = 0;
    middle->uv.u = (a->uv.u + b->uv.u) >> 1;
    middle->uv.v = (a->uv.v + b->uv.v) >> 1;

    for (i = 0; i < 3; i++)
    {
        color[i] = (colorA[i] + colorB[i]) >> 1;
    }
}

/*
 * Draws a face in four parts, as the PSX's textures bend on large polygons. If the
 * parts face the camera, there are also three slivers, one sort step behind them,
 * between each edge and its two halves: rounding leaves gaps there.
 *
 * In a polygon the first corner's texture word has the CLUT, and the second one's
 * the texture page.
 */
static void draw_divided(Drawing *d, const TFace *face, const TVertex *const vertex[3], const unsigned int uv[3],
    unsigned int color[3])
{
    Corner c0, c1, c2, c01, c12, c20;
    Corner *corners[3];
    int sortPush = face->sortPush;
    short clut;
    short tpage;
    int i;

    corners[0] = &c0;
    corners[1] = &c1;
    corners[2] = &c2;

    if (face->attr & FACE_FADES_NEAR)
    {
        fade_near(color);
    }

    for (i = 0; i < 3; i++)
    {
        corners[i]->position.vx = vertex[i]->vertex.x;
        corners[i]->position.vy = vertex[i]->vertex.y;
        corners[i]->position.vz = vertex[i]->vertex.z;
        corners[i]->position.pad = 0;
        *(unsigned int *)&corners[i]->uv = uv[i];
        corners[i]->color = color[i];
    }

    set_middle(&c01, &c0, &c1);
    set_middle(&c12, &c1, &c2);
    set_middle(&c20, &c2, &c0);
    ((ColorType *)&c01.color)->code = c2.color >> 24;
    ((ColorType *)&c12.color)->code = c2.color >> 24;
    ((ColorType *)&c20.color)->code = c2.color >> 24;

    clut = c0.uv.pad;
    tpage = c1.uv.pad;
    c01.uv.pad = tpage;
    c12.uv.pad = tpage;
    c20.uv.pad = clut;

    if (!draw_part(d, &c0, &c01, &c20, sortPush) || !draw_part(d, &c20, &c12, &c2, sortPush))
    {
        return;
    }

    c01.uv.pad = clut;
    c20.uv.pad = tpage;

    if (!draw_part(d, &c01, &c12, &c20, sortPush) || !draw_part(d, &c01, &c1, &c12, sortPush))
    {
        return;
    }

    sortPush = (signed char)(sortPush + 1);
    draw_part(d, &c0, &c1, &c01, sortPush);
    c12.uv.pad = clut;
    draw_part(d, &c12, &c1, &c2, sortPush);
    draw_part(d, &c0, &c20, &c2, sortPush);
}

/* `fog`: of each corner. `far`: the depth of the farthest one */
static void draw_whole(Drawing *d, const TFace *face, const unsigned int uv[3], unsigned int color[3],
    const int fog[3], int far)
{
    int depth = far + face->sortPush * 16;
    unsigned int *prim = d->prim;
    int i;

    if (far < depthQFogStart)
    {
        if (face->attr & FACE_FADES_NEAR)
        {
            fade_near(color);
        }

        set_textured(prim, color, uv);
        add_polygon(d, depth, 9);
    }
    else
    {
        int blended = (color[0] & COLOR_BLENDED) != 0;

        for (i = 0; i < 3; i++)
        {
            color[i] = add_fog(color[i], fog[i]);
        }

        set_textured(prim, color, uv);
        add_polygon(d, depth, 9);

        if ((far > depthQBlendStart) && !(face->attr & FACE_NO_FOG_OVERLAY) && !blended)
        {
            prim[1] |= COLOR_BLENDED;
            prim[6] = (prim[6] & ~(TPAGE_BLENDING << 16)) | (TPAGE_ADD << 16);
            draw_fog(d, depth, uv, (uv[2] & 0xFF0000) != 0, fog);
        }
    }
}

static void draw_face(Drawing *d, const TFace *face)
{
    const TVertex *vertex[3];
    unsigned int color[3];
    const unsigned int *uv;
    int fog[3];
    int flag = 0;
    int wasDivided = d->divided;
    int z0, z1, z2;
    int nearest;
    int farthest;
    int size;
    int i;

    d->divided = 0;

    if (face->attr & FACE_HIDDEN)
    {
        return;
    }

    vertex[0] = &d->vertices[face->face.v0];
    vertex[1] = &d->vertices[face->face.v1];
    vertex[2] = &d->vertices[face->face.v2];

    for (i = 0; i < 3; i++)
    {
        gte_ldv0(vertex[i]);
        gte_rtps();
        flag |= CFC2(31);
        fog[i] = MFC2(8);
    }

    /* a TextureFT3. The assembly has a signed offset. */
    uv = (const unsigned int *)(d->textures + (short)face->textoff);
    gte_nclip();
    size = MFC2(24);        /* negative in front */
    z0 = MFC2(17);
    z1 = MFC2(18);
    z2 = MFC2(19);

    if (size >= 0)
    {
        /* Vertices behind the camera can turn a face around. */
        if (!(flag & (FLAG_DIVIDE | FLAG_SCREEN)) || (z0 > 0x800) ||
            ((z0 < MIN_DEPTH) && (z1 < MIN_DEPTH) && (z2 < MIN_DEPTH)))
        {
            return;
        }
    }

    if (off_screen())
    {
        return;
    }

    for (i = 0; i < 3; i++)
    {
        color[i] = *(const unsigned int *)&vertex[i]->r0;

        if (d->light.light != NULL)
        {
            color[i] = light_vertex(&d->light, vertex[i], color[i]);
        }
    }

    if (!(face->attr & FACE_FADES_NEAR))
    {
        if (((face->attr & FACE_SECOND_OF_QUAD) && wasDivided) || (size < -DIVIDE_SIZE))
        {
            d->divided = 1;
            draw_divided(d, face, vertex, uv, color);
            return;
        }
    }

    if (flag & (FLAG_DEPTH | FLAG_DIVIDE | FLAG_SCREEN))
    {
        draw_divided(d, face, vertex, uv, color);
        return;
    }

    nearest = (z0 < z1) ? z0 : z1;
    nearest = (nearest < z2) ? nearest : z2;
    farthest = (z0 < z1) ? z1 : z0;
    farthest = ((farthest < z2) ? z2 : farthest) & 0xFFFC;

    if ((farthest < MIN_DEPTH) || (farthest + face->sortPush * 16 <= 0) ||
        (farthest + face->sortPush * 16 >= MAX_DEPTH) || (nearest >= depthQFogFar))
    {
        return;
    }

    if (nearest < DIVIDE_DEPTH)
    {
        draw_divided(d, face, vertex, uv, color);
    }
    else
    {
        draw_whole(d, face, uv, color, fog, farthest);
    }
}

/* Finds the game's own light if it reaches the leaf, and then the Reaver's. */
static void find_light(TerrainLight *result, const BSPLeaf *leaf, const Position *offset)
{
    LightInstance *light = &gameTrackerX.gameData.asmData.lightInstances[0];

    result->light = NULL;

    if (light->lightInstance != NULL)
    {
        const MATRIX *matrix = hasm_input(light->lightInstance->matrix);
        const Position *centre = &leaf->sphere.position;
        int x, y, z;
        int distance;

        result->position.x = matrix->t[0] - offset->x;
        result->position.y = matrix->t[1] - offset->y;
        result->position.z = matrix->t[2] - offset->z;

        x = abs(result->position.x - centre->x);
        y = abs(result->position.y - centre->y);
        z = abs(result->position.z - centre->z);
        distance = (x < y) ? y : x;
        distance = (distance < z) ? z : distance;

        if (distance < light->radius + (short)leaf->sphere.radius)
        {
            result->light = light;
        }
    }

    port_qol_projectile_terrain_light(leaf, offset, result);
}

/* Returns the end of the polygons. */
unsigned long *DRAW_DisplayPolytopeList_S(PolytopeList *polytopeList, Terrain *terrain, Camera *camera, PrimPool *primPool,
    unsigned long **drawot, Position *globalOffset)
{
    const char *lastPrim = (const char *)primPool->lastPrim;
    Drawing d;
    int i;
    int j;

    d.vertices = terrain->vertexList;
    d.textures = (const char *)terrain->StartTextureList;
    d.ot = drawot;
    d.prim = (unsigned int *)primPool->nextPrim;

    gte_SetRotMatrix(camera->core.wcTransform);
    gte_SetTransMatrix(camera->core.wcTransform);

    for (i = 0; i < polytopeList->numPolytopes; i++)
    {
        const BSPLeaf *leaf = polytopeList->polytope[i];

        if (!(leaf->flags & LEAF_DRAWN) || ((const char *)d.prim + LEAF_PRIMS >= lastPrim))
        {
            continue;
        }

        find_light(&d.light, leaf, globalOffset);
        d.divided = 0;

        for (j = 0; j < leaf->numFaces; j++)
        {
            draw_face(&d, &leaf->faceList[j]);
        }
    }

    return (unsigned long *)d.prim;
}
