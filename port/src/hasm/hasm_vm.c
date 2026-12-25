/*
 * C versions of the vertex object routines in HASM_2.s. A vertex object moves or
 * colours some of the terrain's vertices, as for water and flickering light.
 * port/tests/native/hasm.c compares them with the assembly.
 */
#include "common.h"
#include "Game/HASM.h"
#include "Game/GAMELOOP.h"
#include "uncut_daylight.h"
#include "hasm_bsp.h"
#include "hasm_math.h"

/* VMObject.flags */
#define VMO_STOPPED         0x2
#define VMO_COLORS          0x4
#define VMO_MOVES           0x8
#define VMO_UNDER_WATER     0x10    /* leaves the vertices above the water as they are */
#define VMO_SWAP_SPECTRAL   0x100   /* red for blue in the Spectral realm */

/* VMObject.vmvertexList, with VMO_COLORS */
typedef struct
{
    short tvIdx;
    short phase;
} ColorVertex;

/* and with VMO_MOVES */
typedef struct
{
    short tvIdx;
    short x;
    short y;
    short z;
    short phase;
} MoveVertex;

/* Each vertex is at its own place in the table, which goes round */
static int table_index(const VMObject *object, int phase)
{
    int index = phase + object->timer;
    int size = object->curVMOffsetTable->numVMOffsets;

    return (index >= size) ? index - size : index;
}

static void unpack_color(int rgb15, int *rgb)
{
    rgb[0] = (rgb15 & 0x1F) << 3;
    rgb[1] = (rgb15 & 0x3E0) >> 2;
    rgb[2] = (rgb15 & 0x7C00) >> 7;
}

static int clamp_color(int value)
{
    return (value < 0) ? 0 : (value > 255) ? 255 : value;
}

/* 0 is the Material realm, and 4096 the Spectral one */
static int spectral_part(void)
{
    int time = gameTrackerX.gameData.asmData.MorphTime;
    int spectral = gameTrackerX.gameData.asmData.MorphType != 0;
    int part;

    if (time == 1000)
    {
        return spectral ? 4096 : 0;
    }

    part = (time << 12) / 1000;

    if (part == 0)
    {
        part = 1;
    }

    return spectral ? 4096 - part : part;
}

/* The vertex's colour in the realm of the moment, before the object's */
static void realm_color(const Terrain *terrain, int tvIdx, int spectral, int *rgb)
{
    unpack_color(terrain->vertexList[tvIdx].rgb15, rgb);

    if (spectral != 0)
    {
        int other[3];
        int i;

        unpack_color(terrain->MorphColorList[tvIdx].morphColor15, other);

        for (i = 0; i < 3; i++)
        {
            rgb[i] += (spectral * (other[i] - rgb[i])) >> 12;
        }
    }
}

/* Vertices above this do not take the offsets of an object under water. The
 * assembly has bspIdx count in fours, not in trees, so it only finds the height
 * of tree 0. The game looks like this, so it stays. */
static int water_level(const Level *level, const VMObject *object)
{
    const char *trees = (const char *)level->terrain->BSPTreeArray;
    const BSPTree *tree = (const BSPTree *)(trees + object->bspIdx * 4);

    return level->waterZLevel - tree->globalOffset.z;
}

static void color_vertices(Level *level, VMObject *object)
{
    Terrain *terrain = level->terrain;
    const VMColorOffset *offsets = &object->curVMOffsetTable->offsets.colorOffsets;
    const ColorVertex *vertex = object->vmvertexList;
    int spectral = spectral_part();
    int underWater = object->flags & VMO_UNDER_WATER;
    int water = underWater ? water_level(level, object) : 0;
    int swap = (object->flags & VMO_SWAP_SPECTRAL) && (gameTrackerX.gameData.asmData.MorphTime == 1000) &&
        (spectral != 0);
    int i;

    for (i = 0; i < object->numVMVertices; i++, vertex++)
    {
        TVertex *v = &terrain->vertexList[vertex->tvIdx];
        const VMColorOffset *offset = &offsets[table_index(object, vertex->phase)];
        int rgb[3];

        realm_color(terrain, vertex->tvIdx, spectral, rgb);

        if (!underWater || (v->vertex.z <= water))
        {
            rgb[0] += (signed char)(swap ? offset->db : offset->dr);
            rgb[1] += (signed char)offset->dg;
            rgb[2] += (signed char)(swap ? offset->dr : offset->db);
        }

        v->r0 = clamp_color(rgb[0]);
        v->g0 = clamp_color(rgb[1]);
        v->b0 = clamp_color(rgb[2]);

        port_daylight_vertex(level, v);
    }
}

static void move_vertices(TVertex *vertices, const VMObject *object)
{
    const VMMoveOffset *offsets = &object->curVMOffsetTable->offsets.moveOffsets;
    const MoveVertex *vertex = object->vmvertexList;
    int i;

    for (i = 0; i < object->numVMVertices; i++, vertex++)
    {
        TVertex *v = &vertices[vertex->tvIdx];
        const VMMoveOffset *offset = &offsets[table_index(object, vertex->phase)];

        v->vertex.x = vertex->x + offset->dx;
        v->vertex.y = vertex->y + offset->dy;
        v->vertex.z = vertex->z + offset->dz;
    }
}

/* The rest of the object's vertices are between two others */
static void interpolate_colors(TVertex *vertices, const VMObject *object)
{
    const VMInterpolated *between = object->vminterpolatedList;
    int i;

    for (i = 0; i < object->numVMInterpolated; i++, between++)
    {
        TVertex start = vertices[between->startIdx];
        TVertex end = vertices[between->endIdx];
        TVertex *v = &vertices[between->tvIdx];

        v->r0 = start.r0 + hasm_scale(between->time, end.r0 - start.r0);
        v->g0 = start.g0 + hasm_scale(between->time, end.g0 - start.g0);
        v->b0 = start.b0 + hasm_scale(between->time, end.b0 - start.b0);
    }
}

static void interpolate_positions(TVertex *vertices, const VMObject *object)
{
    const VMInterpolated *between = object->vminterpolatedList;
    int i;

    for (i = 0; i < object->numVMInterpolated; i++, between++)
    {
        Vertex start = vertices[between->startIdx].vertex;
        Vertex end = vertices[between->endIdx].vertex;
        Vertex *v = &vertices[between->tvIdx].vertex;

        v->x = start.x + hasm_scale(between->time, end.x - start.x);
        v->y = start.y + hasm_scale(between->time, end.y - start.y);
        v->z = start.z + hasm_scale(between->time, end.z - start.z);
    }
}

/* Applies the object as it is now to the terrain */
void VM_ProcessVMObjectSetColor_S(Level *level, VMObject *vmobject)
{
    TVertex *vertices = level->terrain->vertexList;

    if (vmobject->flags & VMO_COLORS)
    {
        color_vertices(level, vmobject);
        interpolate_colors(vertices, vmobject);
    }
    else if (vmobject->flags & VMO_MOVES)
    {
        move_vertices(vertices, vmobject);
        interpolate_positions(vertices, vmobject);
    }
}

/* Moves each running object on by a step. Only those in view change the terrain. */
void VM_ProcessVMObjectList_S(Level *level, Camera *camera)
{
    VMObject *object = level->vmobjectList;
    int i;

    for (i = 0; i < level->numVMObjects; i++, object++)
    {
        if (object->flags & VMO_STOPPED)
        {
            continue;
        }

        if (++object->timer >= object->curVMOffsetTable->numVMOffsets)
        {
            object->timer = 0;
        }

        if (hasm_sphere_in_view(&object->position, (unsigned short)object->radius, &camera->core))
        {
            VM_ProcessVMObjectSetColor_S(level, object);
        }
    }
}
