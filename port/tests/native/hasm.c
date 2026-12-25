/*
 * The C versions of the game's hand-written assembly (port/src/hasm) against the
 * assembly itself, which tools/hasm2c.py recompiles as asm_<name>
 * (cmake/Hasm.cmake). Both get the same arguments, and must
 * return the same value and leave the same memory.
 */
#include "common.h"
#include "Game/HASM.h"
#include "../common/check.h"
#include "port/memory_map.h"
#include "port/terrain_light.h"
#ifdef _WIN32
/* windows.h has names of the game */
__declspec(dllimport) void *__stdcall VirtualAlloc(void *address, size_t size, unsigned long type, unsigned long protect);
#else
#include <sys/mman.h>
#endif
#include "../common/psycross.h"
#include "psx/gtereg.h"
#include <stddef.h>

/* named by functions of MATH3D.c and VM.c that the test does not call */
void G2EulerAngles_FromMatrix(G2EulerAngles *euler, G2Matrix *matrix, long order) { (void)euler; (void)matrix; (void)order; abort(); }
MATRIX *TransposeMatrix(MATRIX *m0, MATRIX *m1) { (void)m0; (void)m1; abort(); }
char *MEMPACK_Malloc(unsigned long size, unsigned char type) { (void)size; (void)type; abort(); }
void MEMPACK_Free(char *address) { (void)address; abort(); }

GameTracker gameTrackerX;
unsigned short SpecialFogClut;
long modelFadeValue;
long draw_belowSplit;
long depthQPTable;           /* the assembly copies it */

/* The near clip, which is C in the game too. Here it writes what it got as a polygon,
 * and sometimes draws nothing. */
static unsigned int clipSum;
static int clipped;

int DRAW_Zclip_subdiv(void *polygon, void *ot, int ndiv)
{
    unsigned int *prim = polygon;
    unsigned int got[13];
    int i;

    for (i = 0; i < 3; i++)
    {
        got[i] = prim[3 + i * 3];
        got[3 + i] = gteRegs.CP2D.r[i * 2];
        got[6 + i] = gteRegs.CP2D.r[i * 2 + 1] & 0xFFFF;
        got[9 + i] = gteRegs.CP2D.r[20 + i];
    }

    got[12] = (unsigned int)ot + ndiv;
    clipped++;

    for (i = 0; i < 13; i++)
    {
        clipSum = (clipSum ^ got[i]) * 16777619;
        clipSum ^= clipSum >> 15;
    }

    if ((clipSum & 0x700) == 0)
    {
        return 0;
    }

    for (i = 0; i < 10; i++)
    {
        prim[i] = got[i];
    }

    return (int)(prim + 10);
}

/* the Reaver's light: takes the place of the game's own when it reaches the leaf */
static LightInstance reaverLight;
static Vector reaverPosition;
static int reaverLights;

LightInstance *port_qol_projectile_terrain_light(const BSPLeaf *leaf, const Position *offset, TerrainLight *light)
{
    if (reaverLight.lightInstance != NULL)
    {
        long x = labs(reaverPosition.x - offset->x - leaf->sphere.position.x);
        long y = labs(reaverPosition.y - offset->y - leaf->sphere.position.y);
        long z = labs(reaverPosition.z - offset->z - leaf->sphere.position.z);
        long reach = reaverLight.radius + (short)leaf->sphere.radius;

        if ((x < reach) && (y < reach) && (z < reach))
        {
            light->light = &reaverLight;
            light->position.x = reaverPosition.x - offset->x;
            light->position.y = reaverPosition.y - offset->y;
            light->position.z = reaverPosition.z - offset->z;
            reaverLights++;
        }
    }

    return light->light;
}

/* -uncut's light on a vertex object: half of it, when it is on */
static int halfLight;
static int litVertices;

void port_daylight_vertex(Level *level, TVertex *v)
{
    (void)level;
    litVertices++;

    if (halfLight)
    {
        v->r0 >>= 1;
        v->g0 >>= 1;
        v->b0 >>= 1;
    }
}

#define ROUNDS  300000

short asm_MATH3D_racos_S(long a);
int asm_rsin(int a);
int asm_rcos(int a);
void asm_RotMatrix(const void *r, void *m);
void asm_RotMatrixZYX(const void *r, void *m);
void asm_RotMatrixX(long r, void *m);
void asm_RotMatrixY(long r, void *m);
void asm_RotMatrixZ(long r, void *m);
void *asm_ScaleMatrix(void *m, const void *v);
void asm_G2Quat_ToMatrix_S(const void *quat, void *matrix);
void asm_G2Quat_FromMatrix_S(void *quat, const void *matrix);
void asm_G2Quat_FromEuler_S(void *quat, const void *euler);
long asm_COLLIDE_IntersectLineAndPlane_S(void *out, const void *from, const void *to, const void *normal, long z);
int asm_COLLIDE_NearestPointOnLine_S(void *out, const void *from, const void *to, const void *position);
void asm_COLLIDE_NearestPointOnPlane_S(void *out, const void *normal, long z, const void *position);
void asm_BSP_MarkVisibleLeaves_S(void *bsp, void *camera, void *list);
void asm_VM_ProcessVMObjectList_S(void *level, void *camera);
void asm_VM_ProcessVMObjectSetColor_S(void *level, void *object);
long asm_PIPE3D_TransformAnimatedInstanceVertices_S(void *vertices, void *poolVertex, void *model, void *camera,
    void *bones, void *light, void *vertexColor, void *perVertexColor);
unsigned long *asm_DRAW_DisplayPolytopeList_S(void *list, void *terrain, void *camera, void *primPool, void *ot, void *offset);
unsigned long *asm_DRAW_SplitModel_S(void *model, void *instance, void *pool, void *transform, void *primPool, void *ot);
int *asm_DRAW_AnimatedModel_S(void *model, void *poolVertex, void *primPool, void *ot, void *vertexColor);

/* everything a routine reads or writes, with room around it */
typedef struct
{
    int before[4];
    short v[5][4];
    MATRIX m;
    VECTOR scale;
    int after[4];
} Memory;

static Memory c, assembly;

static unsigned int random_bits(void)
{
    static unsigned int state = 0x2545F491;

    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;

    return state;
}

/* a coordinate: of any size, of a room, of a short line, or an extreme */
static short random_short(void)
{
    static const short extremes[] = { 0, 1, -1, 4096, -4096, 32767, -32768, 2048 };
    int bits = random_bits() >> 8;

    switch (random_bits() >> 30)
    {
    case 0:  return (short)bits;
    case 1:  return (short)(bits % 8193 - 4096);
    case 2:  return (short)(bits % 129 - 64);
    default: return ((bits & 0xF00) == 0) ? extremes[bits & 7] : (short)(bits % 2001 - 1000);
    }
}

static void randomise(void)
{
    unsigned int *word = (unsigned int *)&c;
    int i;

    for (i = 0; i < (int)(sizeof(c) / 4); i++)
    {
        word[i] = random_bits();
    }

    for (i = 0; i < 20; i++)
    {
        c.v[i / 4][i % 4] = random_short();
    }

    for (i = 0; i < 9; i++)
    {
        c.m.m[i / 3][i % 3] = random_short();
    }

    /* scales of the game are near 4096, and 32 bits */
    if (random_bits() & 0x100)
    {
        c.scale.vx = random_short();
        c.scale.vy = random_short();
        c.scale.vz = random_short();
    }

    /* the end of a line near its start */
    if (random_bits() & 0x100)
    {
        for (i = 0; i < 3; i++)
        {
            c.v[2][i] = c.v[1][i] + (int)(random_bits() >> 25) - 64;
        }
    }

    assembly = c;
}

static void compare(const char *name)
{
    int i;

    scenario = name;

    if (memcmp(&c, &assembly, sizeof(c)) != 0)
    {
        for (i = 0; i < (int)(sizeof(c) / 2); i++)
        {
            if (((short *)&c)[i] != ((short *)&assembly)[i])
            {
                fprintf(stderr, "%s: byte %d is %d, and %d in the assembly\n", name, i * 2, ((short *)&c)[i],
                    ((short *)&assembly)[i]);
            }
        }

        CHECK(!"different");
    }
}

static void test_tables(void)
{
    int i;

    scenario = "sines";

    for (i = -70000; i <= 70000; i++)
    {
        CHECK(rsin(i) == asm_rsin(i));
        CHECK(rcos(i) == asm_rcos(i));
        CHECK(MATH3D_racos_S(i) == asm_MATH3D_racos_S(i));
    }
}

static void test_matrices(void)
{
    int i;

    for (i = 0; i < ROUNDS; i++)
    {
        int angle;

        randomise();

        /* rotations about z alone have a path of their own */
        if ((i & 7) == 0)
        {
            c.v[0][0] = assembly.v[0][0] = 0;
            c.v[0][1] = assembly.v[0][1] = 0;
        }

        angle = c.v[1][0];

        RotMatrix((SVECTOR *)c.v[0], &c.m);
        asm_RotMatrix(assembly.v[0], &assembly.m);
        compare("RotMatrix");

        randomise();
        RotMatrixZYX((SVECTOR *)c.v[0], &c.m);
        asm_RotMatrixZYX(assembly.v[0], &assembly.m);
        compare("RotMatrixZYX");

        randomise();
        RotMatrixX(angle, &c.m);
        asm_RotMatrixX(angle, &assembly.m);
        compare("RotMatrixX");

        randomise();
        RotMatrixY(angle, &c.m);
        asm_RotMatrixY(angle, &assembly.m);
        compare("RotMatrixY");

        randomise();
        RotMatrixZ(angle, &c.m);
        asm_RotMatrixZ(angle, &assembly.m);
        compare("RotMatrixZ");

        randomise();
        CHECK(ScaleMatrix(&c.m, &c.scale) == &c.m);
        CHECK(asm_ScaleMatrix(&assembly.m, &assembly.scale) == &assembly.m);
        compare("ScaleMatrix");
    }
}

static void test_quaternions(void)
{
    int i;

    for (i = 0; i < ROUNDS; i++)
    {
        randomise();
        G2Quat_ToMatrix_S((G2Quat *)c.v[0], (G2Matrix *)&c.m);
        asm_G2Quat_ToMatrix_S(assembly.v[0], &assembly.m);
        compare("G2Quat_ToMatrix_S");

        randomise();

        /* most matrices of the game are rotations */
        if (i & 1)
        {
            RotMatrix((SVECTOR *)c.v[1], &c.m);
            assembly = c;
        }

        G2Quat_FromMatrix_S((G2Quat *)c.v[0], (G2Matrix *)&c.m);
        asm_G2Quat_FromMatrix_S(assembly.v[0], &assembly.m);
        compare("G2Quat_FromMatrix_S");

        randomise();
        c.v[1][3] = assembly.v[1][3] = i & 31;      /* each order of the axes */
        G2Quat_FromEuler_S((G2Quat *)c.v[0], (G2EulerAngles *)c.v[1]);
        asm_G2Quat_FromEuler_S(assembly.v[0], assembly.v[1]);
        compare("G2Quat_FromEuler_S");
    }
}

static void test_collision(void)
{
    int crossed = 0;
    int along = 0;
    int shortLines = 0;
    int i;

    for (i = 0; i < ROUNDS * 4; i++)
    {
        /* the game also has the result replace an argument */
        int out = ((i & 3) == 0) ? 1 + ((i >> 2) & 3) : 0;
        long distance;
        long result;

        randomise();
        distance = (random_bits() & 0x100) ? random_short() : (long)random_bits() >> (random_bits() >> 27);

        result = COLLIDE_IntersectLineAndPlane_S((SVector *)c.v[out], (Position *)c.v[1], (Position *)c.v[2],
            (SVector *)c.v[3], distance);
        scenario = "COLLIDE_IntersectLineAndPlane_S";
        CHECK(result == asm_COLLIDE_IntersectLineAndPlane_S(assembly.v[out], assembly.v[1], assembly.v[2],
            assembly.v[3], distance));
        compare(scenario);
        crossed += result;

        randomise();
        shortLines += abs(c.v[2][0] - c.v[1][0]) < 32 && abs(c.v[2][1] - c.v[1][1]) < 32 &&
            abs(c.v[2][2] - c.v[1][2]) < 32;
        result = COLLIDE_NearestPointOnLine_S((SVector *)c.v[out], (SVECTOR *)c.v[1], (SVECTOR *)c.v[2],
            (Position *)c.v[3]);
        scenario = "COLLIDE_NearestPointOnLine_S";
        CHECK(result == asm_COLLIDE_NearestPointOnLine_S(assembly.v[out], assembly.v[1], assembly.v[2],
            assembly.v[3]));
        compare(scenario);
        along += (result >= 0) && (result <= 4096);

        randomise();
        COLLIDE_NearestPointOnPlane_S((SVector *)c.v[out], (SVector *)c.v[1], distance, (Position *)c.v[2]);
        asm_COLLIDE_NearestPointOnPlane_S(assembly.v[out], assembly.v[1], distance, assembly.v[2]);
        compare("COLLIDE_NearestPointOnPlane_S");
    }

    /* the numbers reached each path */
    scenario = "paths";
    CHECK(crossed > 1000 && crossed < ROUNDS * 4 - 1000);
    CHECK(along > 1000 && along < ROUNDS * 4 - 1000);
    CHECK(shortLines > 1000);
}

/* A member of a NULL structure reads as zeros */
static void test_null(void)
{
    void *member = (void *)0x20;

    randomise();
    RotMatrix(member, &c.m);
    asm_RotMatrix(member, &assembly.m);
    compare("RotMatrix, NULL");

    RotMatrixZYX(member, &c.m);
    asm_RotMatrixZYX(member, &assembly.m);
    compare("RotMatrixZYX, NULL");

    ScaleMatrix(&c.m, member);
    asm_ScaleMatrix(&assembly.m, member);
    compare("ScaleMatrix, NULL");

    G2Quat_ToMatrix_S(member, (G2Matrix *)&c.m);
    asm_G2Quat_ToMatrix_S(member, &assembly.m);
    compare("G2Quat_ToMatrix_S, NULL");

    G2Quat_FromMatrix_S((G2Quat *)c.v[0], member);
    asm_G2Quat_FromMatrix_S(assembly.v[0], member);
    compare("G2Quat_FromMatrix_S, NULL");

    G2Quat_FromEuler_S((G2Quat *)c.v[0], member);
    asm_G2Quat_FromEuler_S(assembly.v[0], member);
    compare("G2Quat_FromEuler_S, NULL");

    CHECK(COLLIDE_IntersectLineAndPlane_S((SVector *)c.v[0], member, member, member, 5) ==
        asm_COLLIDE_IntersectLineAndPlane_S(assembly.v[0], member, member, member, 5));
    compare("COLLIDE_IntersectLineAndPlane_S, NULL");

    CHECK(COLLIDE_NearestPointOnLine_S((SVector *)c.v[0], member, member, member) ==
        asm_COLLIDE_NearestPointOnLine_S(assembly.v[0], member, member, member));
    compare("COLLIDE_NearestPointOnLine_S, NULL");

    COLLIDE_NearestPointOnPlane_S((SVector *)c.v[0], member, 5, member);
    asm_COLLIDE_NearestPointOnPlane_S(assembly.v[0], member, 5, member);
    compare("COLLIDE_NearestPointOnPlane_S, NULL");
}

/* A camera in a room: its planes' normals are unit vectors, or any numbers */
static void random_camera(CameraCore *camera, MATRIX *toWorld)
{
    /* with the short one, many corners of the view are just at a node's error (test_visibility) */
    static const int farPlanes[] = { 100, 6000, 12000, 20000 };
    unsigned int *word = (unsigned int *)camera;
    SVECTOR turn;
    int i;

    for (i = 0; i < (int)(sizeof(*camera) / 4); i++)
    {
        word[i] = random_bits();
    }

    for (i = 0; i < 2; i++)
    {
        turn.vx = random_bits() & 0xFFF;
        turn.vy = random_bits() & 0xFFF;
        turn.vz = random_bits() & 0xFFF;
        RotMatrix(&turn, &camera->vvNormalWorVecMat[i]);
    }

    RotMatrix(&turn, toWorld);

    camera->position.x = random_bits() % 8001 - 4000;
    camera->position.y = random_bits() % 8001 - 4000;
    camera->position.z = random_bits() % 8001 - 4000;

    for (i = 0; i < 5; i++)
    {
        /* PlaneConsts of planes through the camera, as CAMERA.c has them */
        const short *normal = camera->vvNormalWorVecMat[i / 3].m[i % 3];

        camera->vvPlaneConsts[i] = (normal[0] * camera->position.x + normal[1] * camera->position.y +
            normal[2] * camera->position.z) >> 12;
    }

    camera->cwTransform2 = (void *)toWorld;
    camera->farPlane = farPlanes[random_bits() >> 30];
    depthQFogFar = farPlanes[random_bits() >> 30];
    camera->projDistance = 320;
    camera->leftX = (random_bits() & 0x100) ? 0 : random_bits() % 160;
    camera->rightX = (random_bits() & 0x100) ? 320 : 160 + random_bits() % 160;
    camera->topY = (random_bits() & 0x100) ? 0 : random_bits() % 120;
    camera->bottomY = (random_bits() & 0x100) ? 240 : 120 + random_bits() % 120;
}

static void random_realm(void)
{
    gameTrackerX.gameData.asmData.MorphType = random_bits() >> 31;
    gameTrackerX.gameData.asmData.MorphTime = (random_bits() & 0x100) ? 1000 : random_bits() % 1001;
}

#define NODES   255

static void test_visibility(void)
{
    static BSPNode nodes[NODES];
    static Camera camera;
    static PolytopeList list, assemblyList;
    MATRIX toWorld;
    BSPTree tree;
    int total = 0;
    int pruned = 0;
    int i;
    int j;

    scenario = "BSP_MarkVisibleLeaves_S";
    memset(&tree, 0, sizeof(tree));
    tree.bspRoot = nodes;

    for (i = 0; i < ROUNDS / 10; i++)
    {
        int leaves = 0;

        random_camera(&camera.core, &toWorld);
        random_realm();

        for (j = 0; j < NODES; j++)
        {
            BSPNode *node = &nodes[j];
            SVECTOR turn;
            MATRIX m;
            int hasChildren = (j * 2 + 2 < NODES) && ((random_bits() & 0xF00) != 0 || j == 0);

            turn.vx = random_bits() & 0xFFF;
            turn.vy = random_bits() & 0xFFF;
            turn.vz = random_bits() & 0xFFF;
            RotMatrix(&turn, &m);

            node->sphere.position.x = random_bits() % 8001 - 4000;
            node->sphere.position.y = random_bits() % 8001 - 4000;
            node->sphere.position.z = random_bits() % 8001 - 4000;
            node->sphere.radius = random_bits() % ((j < 31) ? 32768 : 4000);
            node->a = m.m[0][0];
            node->b = m.m[0][1];
            node->c = m.m[0][2];
            node->flags = (random_bits() & ~1) | hasChildren;
            node->d = (int)(random_bits() % 8001) - 4000;
            node->front = (random_bits() & 0xF00) ? &nodes[j * 2 + 1] : NULL;
            node->back = (random_bits() & 0xF00) ? &nodes[j * 2 + 2] : NULL;
            node->front_spectral_error = random_bits() % 200;
            node->back_spectral_error = -(int)(random_bits() % 200);
            node->front_material_error = random_bits() % 200;
            node->back_material_error = -(int)(random_bits() % 200);

            /* an error near the camera's height over the plane, for exact ties */
            if (random_bits() & 0x100)
            {
                const Position *eye = &camera.core.position;
                int error = ((node->a * eye->x + node->b * eye->y + node->c * eye->z) >> 12) - node->d +
                    (int)(random_bits() % 257) - 128;

                node->front_spectral_error = node->back_spectral_error = error;
                node->front_material_error = node->back_material_error = error;
            }

            leaves += !hasChildren;
        }

        memset(&list, 0x55, sizeof(list));
        assemblyList = list;
        BSP_MarkVisibleLeaves_S(&tree, &camera, &list);
        asm_BSP_MarkVisibleLeaves_S(&tree, &camera, &assemblyList);
        CHECK(memcmp(&list, &assemblyList, sizeof(list)) == 0);

        total += list.numPolytopes;
        pruned += list.numPolytopes < leaves;
    }

    CHECK(total > ROUNDS / 10 && pruned > 1000);
}

#define VERTICES    16
#define STEPS       8
#define OBJECTS     3

/* a unit with vertex objects, in one block that a comparison covers */
typedef struct
{
    TVertex vertices[VERTICES];
    MorphColor morphColors[VERTICES];
    BSPTree trees[3];
    Terrain terrain;
    Level level;
    VMObject objects[OBJECTS];
    struct { long size; short offsets[STEPS * 3]; } tables[OBJECTS];
    short list[OBJECTS][6][5];
    VMInterpolated between[OBJECTS][4];
} Unit;

static void random_unit(Unit *unit, const CameraCore *camera)
{
    static const int kinds[] = { 0x4, 0x4 | 0x10, 0x4 | 0x100, 0x4 | 0x110, 0x8, 0xC, 0, 0x4 };
    unsigned int *word = (unsigned int *)unit;
    int i;
    int j;

    for (i = 0; i < (int)(sizeof(*unit) / 4); i++)
    {
        word[i] = random_bits();
    }

    unit->level.terrain = &unit->terrain;
    unit->level.waterZLevel = random_short();
    unit->level.numVMObjects = random_bits() % (OBJECTS + 1);
    unit->level.vmobjectList = unit->objects;
    unit->terrain.vertexList = unit->vertices;
    unit->terrain.MorphColorList = unit->morphColors;
    unit->terrain.BSPTreeArray = unit->trees;

    for (i = 0; i < OBJECTS; i++)
    {
        VMObject *object = &unit->objects[i];
        int moves;

        object->flags = kinds[random_bits() >> 29] | ((random_bits() & 0x700) ? 0 : 0x2) | (random_bits() & 0xFE00);
        moves = !(object->flags & 0x4);
        object->bspIdx = random_bits() % 18;
        unit->tables[i].size = 1 + random_bits() % STEPS;
        object->timer = random_bits() % unit->tables[i].size;
        object->curVMOffsetTable = (VMOffsetTable *)&unit->tables[i];
        object->numVMVertices = random_bits() % 6;
        object->vmvertexList = unit->list[i];
        object->numVMInterpolated = random_bits() % 5;
        object->vminterpolatedList = unit->between[i];
        object->position.x = camera->position.x + (int)(random_bits() % 8001) - 4000;
        object->position.y = camera->position.y + (int)(random_bits() % 8001) - 4000;
        object->position.z = camera->position.z + (int)(random_bits() % 8001) - 4000;
        object->radius = (random_bits() & 0x700) ? random_bits() % 4000 : random_bits();

        for (j = 0; j < 6; j++)
        {
            short *entry = moves ? unit->list[i][j] : &unit->list[i][0][j * 2];

            entry[0] = random_bits() % VERTICES;
            entry[moves ? 4 : 1] = random_bits() % unit->tables[i].size;
        }

        for (j = 0; j < 4; j++)
        {
            unit->between[i][j].tvIdx = random_bits() % VERTICES;
            unit->between[i][j].startIdx = random_bits() % VERTICES;
            unit->between[i][j].endIdx = random_bits() % VERTICES;
            unit->between[i][j].time = (random_bits() & 0x700) ? random_bits() % 4097 : random_short();
        }
    }
}

static void test_vertex_objects(void)
{
    static Unit unit, start, result;
    static Camera camera;
    MATRIX toWorld;
    int changed = 0;
    int i;
    int j;

    for (i = 0; i < ROUNDS; i++)
    {
        random_camera(&camera.core, &toWorld);
        random_realm();
        random_unit(&unit, &camera.core);
        start = unit;

        scenario = "VM_ProcessVMObjectList_S";
        VM_ProcessVMObjectList_S(&unit.level, &camera);
        result = unit;
        unit = start;
        asm_VM_ProcessVMObjectList_S(&unit.level, &camera);
        CHECK(memcmp(&unit, &result, sizeof(unit)) == 0);
        changed += memcmp(unit.vertices, start.vertices, sizeof(unit.vertices)) != 0;

        scenario = "VM_ProcessVMObjectSetColor_S";
        unit = start;
        litVertices = 0;
        VM_ProcessVMObjectSetColor_S(&unit.level, &unit.objects[0]);
        CHECK(litVertices == ((unit.objects[0].flags & 0x4) ? unit.objects[0].numVMVertices : 0));
        result = unit;
        unit = start;
        asm_VM_ProcessVMObjectSetColor_S(&unit.level, &unit.objects[0]);
        CHECK(memcmp(&unit, &result, sizeof(unit)) == 0);

        /* The light goes on each vertex of the list as it is written, before the
         * vertices between them */
        scenario = "port_daylight_vertex";

        if ((i & 15) == 0 && (start.objects[0].flags & 0x4))
        {
            int count = start.objects[0].numVMVertices;

            unit = start;
            halfLight = 1;
            VM_ProcessVMObjectSetColor_S(&unit.level, &unit.objects[0]);
            halfLight = 0;
            result = unit;
            unit = start;
            unit.objects[0].numVMInterpolated = 0;
            unit.objects[0].numVMVertices = 1;

            for (j = 0; j < count; j++)
            {
                TVertex *v = &unit.vertices[unit.list[0][0][j * 2]];

                unit.objects[0].vmvertexList = &unit.list[0][0][j * 2];
                asm_VM_ProcessVMObjectSetColor_S(&unit.level, &unit.objects[0]);
                v->r0 >>= 1;
                v->g0 >>= 1;
                v->b0 >>= 1;
            }

            unit.objects[0] = start.objects[0];
            unit.objects[0].numVMVertices = 0;
            asm_VM_ProcessVMObjectSetColor_S(&unit.level, &unit.objects[0]);
            CHECK(memcmp(unit.vertices, result.vertices, sizeof(unit.vertices)) == 0);
        }
    }

    CHECK(changed > ROUNDS / 100 && changed < ROUNDS - ROUNDS / 100);
}

#define MODEL_VERTICES  60
#define SEGMENTS        6
#define FACES           40

/* a model. It is in PSX RAM, as the drawing knows textures by their addresses */
typedef struct
{
    Model model;
    MVertex vertices[MODEL_VERTICES];
    Segment segments[SEGMENTS];
    MATRIX bones[SEGMENTS];
    CVECTOR perVertexColor[MODEL_VERTICES];
    MFace faces[FACES];
    TextureMT3 textures[16];
    PrimPool *primPool;
} ModelMemory;

/* and what the routines write */
typedef struct
{
    PVertex pool[MODEL_VERTICES * 2];
    CVECTOR colors[MODEL_VERTICES * 2];
    unsigned int ot[0x3000 / 4];
    unsigned int prims[FACES * 20];
} ModelOutput;

#define MODEL   ((ModelMemory *)PORT_PSX_RAM)
#define OUTPUT  ((ModelOutput *)(PORT_PSX_RAM + 0x10000))

/* The GTE, less the unused halves of the last word of its matrices */
static void compare_gte(const GTERegisters *result)
{
    int i;

    for (i = 0; i < 32; i++)
    {
        unsigned int unused = ((i == 4) || (i == 12)) ? 0xFFFF0000 : 0;

        /* The assembly multiplies its matrices in the GTE: accumulators, and what the
         * flag and the vector registers have in the end */
        CHECK((i >= 9 && i <= 11) || (i >= 24) || (i < 6) || result->CP2D.r[i] == gteRegs.CP2D.r[i]);
        CHECK((i == 31) || (result->CP2C.r[i] | unused) == (gteRegs.CP2C.r[i] | unused));
    }
}

static void random_gte(void)
{
    int i;

    memset(&gteRegs, 0, sizeof(gteRegs));

    for (i = 0; i < 9; i++)
    {
        ((short *)&gteRegs.CP2C.r[8])[i] = random_bits() % 8193 - 4096;     /* light */
        ((short *)&gteRegs.CP2C.r[16])[i] = random_bits() % 4097;           /* its colours */
    }

    for (i = 0; i < 3; i++)
    {
        CTC2(random_bits() % 2048, 13 + i);     /* the light from everywhere */
        CTC2(random_bits() % 4096, 21 + i);     /* fog */
    }

    CTC2(256 << 16, 24);
    CTC2(120 << 16, 25);
    CTC2(320, 26);
    CTC2(-(int)(random_bits() % 8000), 27);
    CTC2(random_bits() % 0x1800000, 28);
    CTC2(341, 29);
    MTC2((random_bits() & 0x300) ? random_bits() % 4097 : 0, 8);

    for (i = 12; i < 23; i++)
    {
        if (i != 15)
        {
            MTC2(random_bits(), i);
        }
    }
}

static void test_transform(void)
{
    static ModelOutput start, result;
    ModelMemory *memory = MODEL;
    ModelOutput *out = OUTPUT;
    int seen = 0;
    int i;
    int j;

    scenario = "PIPE3D_TransformAnimatedInstanceVertices_S";

    for (i = 0; i < ROUNDS / 6; i++)
    {
        const int size = offsetof(ModelOutput, ot);
        MATRIX view, light;
        GTERegisters before, after;
        CVECTOR *colors = (random_bits() & 0x300) ? out->colors : NULL;
        CVECTOR *own = (random_bits() & 0x100) ? memory->perVertexColor : NULL;
        SVECTOR turn;
        long flags;
        int first = 0;

        for (j = 0; j < (int)(sizeof(*memory) / 4); j++)
        {
            ((unsigned int *)memory)[j] = random_bits();
        }

        memory->model.numSegments = 1 + random_bits() % SEGMENTS;
        memory->model.segmentList = memory->segments;

        for (j = 0; j < MODEL_VERTICES; j++)
        {
            /* a hand is within 300 units of its bone */
            memory->vertices[j].vertex.x = random_bits() % 601 - 300;
            memory->vertices[j].vertex.y = random_bits() % 601 - 300;
            memory->vertices[j].vertex.z = random_bits() % 601 - 300;
            memory->vertices[j].normal = random_bits() % 244;
        }

        for (j = 0; j < 4; j++)
        {
            turn.vx = random_bits() & 0xFFF;
            turn.vy = random_bits() & 0xFFF;
            turn.vz = random_bits() & 0xFFF;
            RotMatrix(&turn, (j == 0) ? &view : (j == 1) ? &light : &memory->bones[j - 2]);
        }

        view.t[0] = random_bits() % 4001 - 2000;
        view.t[1] = random_bits() % 4001 - 2000;
        view.t[2] = random_bits() % 8001;

        for (j = 0; j < SEGMENTS; j++)
        {
            Segment *segment = &memory->segments[j];
            int count = random_bits() % 10;

            /* bones with a scale, and some out of range */
            if ((j >= 2) && (random_bits() & 0x700))
            {
                memory->bones[j] = memory->bones[j & 1];
                memory->bones[j].m[0][0] += random_bits() % 2000;
            }

            memory->bones[j].t[0] = (random_bits() & 0xF00) ? random_bits() % 4001 - 2000 : random_bits();
            memory->bones[j].t[1] = random_bits() % 4001 - 2000;
            memory->bones[j].t[2] = random_bits() % 4001 - 2000;
            segment->firstVertex = first;
            segment->lastVertex = (count == 0) ? -1 : first + count - 1;
            first += count;
        }

        modelFadeValue = (random_bits() & 0x100) ? 0 : random_bits() % 4096;
        random_gte();
        before = gteRegs;
        memset(out, 0x55, size);
        memcpy(&start, out, size);

        flags = PIPE3D_TransformAnimatedInstanceVertices_S((VertexPool *)memory->vertices, out->pool, &memory->model, &view,
            memory->bones, &light, colors, own);
        after = gteRegs;
        memcpy(&result, out, size);
        memcpy(out, &start, size);
        gteRegs = before;
        CHECK(flags == asm_PIPE3D_TransformAnimatedInstanceVertices_S(memory->vertices, out->pool, &memory->model, &view,
            memory->bones, &light, colors, own));
        CHECK(memcmp(&result, out, size) == 0);

        /* RGB, S and SZ of the last vertices, and the fog */
        compare_gte(&after);
        seen += (flags & ~0x1000) == 0;
    }

    CHECK(seen > 1000);
}

static void test_draw_model(void)
{
    static ModelOutput start, result;
    ModelMemory *memory = MODEL;
    ModelOutput *out = OUTPUT;
    PrimPool *pool = (PrimPool *)(PORT_PSX_RAM + 0x20000);
    int polygons = 0;
    int i;
    int j;

    scenario = "DRAW_AnimatedModel_S";

    for (i = 0; i < ROUNDS / 6; i++)
    {
        /* bits that all corners have */
        unsigned int all = ((random_bits() & 0x300) ? 0 : 0x80000000) | ((random_bits() & 0x100) ? 0 : 0x01000000);
        GTERegisters before, after;
        int *end;

        for (j = 0; j < (int)(sizeof(*memory) / 4); j++)
        {
            ((unsigned int *)memory)[j] = random_bits();
        }

        memory->model.numFaces = random_bits() % (FACES + 1);
        memory->model.faceList = memory->faces;
        memory->model.vertexList = memory->vertices;
        memset(out->ot, 0, sizeof(out->ot));
        memset(out->prims, 0x55, sizeof(out->prims));

        for (j = 0; j < MODEL_VERTICES; j++)
        {
            PVertex *v = &out->pool[j];

            memory->vertices[j].normal = random_bits() % 244;
            *(unsigned int *)&out->colors[j] = random_bits() | all;

            /* on and around the screen, and a small face now and then */
            v->x = random_bits() % 700 - 90;
            v->y = random_bits() % 340 - 50;
            v->otz = random_bits() % ((random_bits() & 0x700) ? 0x2000 : 0x4000);

            if ((j > 0) && (random_bits() & 0x100))
            {
                v->x = v[-1].x + random_bits() % 9 - 4;
                v->y = v[-1].y + random_bits() % 9 - 4;
                v->otz = v[-1].otz;
            }
        }

        for (j = 0; j < 16; j++)
        {
            memory->textures[j].sortPush = random_bits() % 41 - 20;
        }

        for (j = 0; j < FACES; j++)
        {
            MFace *face = &memory->faces[j];
            int first = random_bits() % (MODEL_VERTICES - 2);

            face->face.v0 = first;
            face->face.v1 = (random_bits() & 0x100) ? first + 1 : random_bits() % MODEL_VERTICES;
            face->face.v2 = (random_bits() & 0x100) ? first + 2 : random_bits() % MODEL_VERTICES;
            face->normal = random_bits() % 244;
            face->flags = (random_bits() & 0x7) | ((random_bits() & 0x700) ? 0 : 0x10);
            face->color = ((face->flags & 0x2) || !(random_bits() & 0xF00)) ? (long)&memory->textures[random_bits() & 15] :
                (long)(0x20000000 | (random_bits() & 0xFFFFFF));

            if ((random_bits() & 0x3F00) == 0)
            {
                face->color = 0;        /* a texture at NULL */
            }
        }

        pool->nextPrim = (unsigned long *)out->prims;
        modelFadeValue = (random_bits() & 0x100) ? 0 : 1 + random_bits() % 4093;
        gameTrackerX.gameData.asmData.dispPage = random_bits() >> 31;
        gameTrackerX.gameData.asmData.drawBackFaces = random_bits() >> 31;
        SpecialFogClut = random_bits();
        depthQBackColor = random_bits() & 0xFFFFFF;
        depthQFogFar = 1000;
        depthQBlendStart = 998 + (random_bits() & 3);
        random_gte();
        before = gteRegs;
        start = *out;

        end = DRAW_AnimatedModel_S(&memory->model, out->pool, pool, (unsigned long **)out->ot, out->colors);
        after = gteRegs;
        result = *out;
        *out = start;
        gteRegs = before;
        CHECK(end == asm_DRAW_AnimatedModel_S(&memory->model, out->pool, pool, out->ot, out->colors));
        CHECK(memcmp(&result, out, sizeof(result)) == 0);
        compare_gte(&after);
        polygons += end != (int *)out->prims;
    }

    CHECK(polygons > ROUNDS / 12);
}

#define TERRAIN_FACES   12
#define LEAVES          2

typedef struct
{
    unsigned int ot[0x3000 / 4];
    unsigned int prims[LEAVES * TERRAIN_FACES * 7 * 10 + 10];
} TerrainOutput;

static void random_terrain(TVertex *vertices, TFace *faces, BSPLeaf *leaves, const MATRIX *view)
{
    static const int depths[] = { 800, 2000, 6000, 14000 };
    static const int sizes[] = { 40, 300, 1200, 5000 };
    int i, j, k;

    for (i = 0; i < LEAVES * TERRAIN_FACES; i++)
    {
        int depth = depths[random_bits() >> 30];
        int size = sizes[random_bits() >> 30];
        int centre[3];

        /* in front of the camera, and somewhat behind it */
        centre[2] = (int)(random_bits() % (depth + 200)) - 200;
        centre[0] = (int)(random_bits() % (abs(centre[2]) * 2 + 1)) - abs(centre[2]);
        centre[1] = (int)(random_bits() % (abs(centre[2]) + 1)) - abs(centre[2]) / 2;

        for (j = 0; j < 3; j++)
        {
            TVertex *v = &vertices[i * 3 + j];
            int p[3];

            for (k = 0; k < 3; k++)
            {
                p[k] = centre[k] + (int)(random_bits() % (size * 2)) - size - view->t[k];
            }

            /* back from the camera's axes */
            v->vertex.x = (view->m[0][0] * p[0] + view->m[1][0] * p[1] + view->m[2][0] * p[2]) >> 12;
            v->vertex.y = (view->m[0][1] * p[0] + view->m[1][1] * p[1] + view->m[2][1] * p[2]) >> 12;
            v->vertex.z = (view->m[0][2] * p[0] + view->m[1][2] * p[1] + view->m[2][2] * p[2]) >> 12;
            *(unsigned int *)&v->r0 = random_bits();
        }

        faces[i].face.v0 = i * 3;
        faces[i].face.v1 = i * 3 + 1;
        faces[i].face.v2 = i * 3 + 2;
        faces[i].attr = (random_bits() & 0xF3) | ((random_bits() & 0x300) ? 0 : 0x8) | ((random_bits() & 0xF00) ? 0 : 0x4);
        faces[i].sortPush = (random_bits() & 0xF00) ? (int)(random_bits() % 41) - 20 : random_bits();
        faces[i].textoff = (random_bits() & 15) * sizeof(TextureFT3);
    }

    for (i = 0; i < LEAVES; i++)
    {
        const Vertex *v = &vertices[i * TERRAIN_FACES * 3].vertex;

        leaves[i].sphere.position.x = v->x;
        leaves[i].sphere.position.y = v->y;
        leaves[i].sphere.position.z = v->z;
        leaves[i].sphere.radius = (random_bits() & 0xF00) ? random_bits() % 4000 : random_bits();
        leaves[i].faceList = &faces[i * TERRAIN_FACES];
        leaves[i].numFaces = random_bits() % (TERRAIN_FACES + 1);
        leaves[i].flags = random_bits() | ((random_bits() & 0x700) ? 2 : 0);
    }
}

static void test_terrain(void)
{
    static TerrainOutput result;
    static TVertex vertices[LEAVES * TERRAIN_FACES * 3];
    static TFace faces[LEAVES * TERRAIN_FACES];
    static BSPLeaf leaves[LEAVES];
    static TextureFT3 textures[16];
    static PolytopeList list;
    static Camera camera;
    static Instance instance;
    TerrainOutput *out = (TerrainOutput *)OUTPUT;
    PrimPool *pool = (PrimPool *)(PORT_PSX_RAM + 0x20000);
    LightInstance *light = &gameTrackerX.gameData.asmData.lightInstances[0];
    Terrain terrain;
    int polygons = 0;
    int i;
    int j;

    scenario = "DRAW_DisplayPolytopeList_S";
    memset(&terrain, 0, sizeof(terrain));
    terrain.vertexList = vertices;
    terrain.StartTextureList = textures;

    for (i = 0; i < ROUNDS / 6; i++)
    {
        MATRIX view, lightMatrix;
        SVECTOR turn;
        Position offset;
        GTERegisters before, after;
        unsigned long *end, *assemblyEnd;
        unsigned int sum;
        int isLit = random_bits() & 0x100;
        int isReaver = isLit && (random_bits() & 0x300) == 0;
        int nearest = random_bits() % (LEAVES * TERRAIN_FACES * 3);
        const Vertex *near = &vertices[nearest].vertex;

        turn.vx = random_bits() & 0xFFF;
        turn.vy = random_bits() & 0xFFF;
        turn.vz = random_bits() & 0xFFF;
        RotMatrix(&turn, &view);
        view.t[0] = random_bits() % 4001 - 2000;
        view.t[1] = random_bits() % 4001 - 2000;
        view.t[2] = random_bits() % 4001 - 2000;
        camera.core.wcTransform = (void *)&view;
        random_terrain(vertices, faces, leaves, &view);
        list.numPolytopes = random_bits() % (LEAVES + 1);

        for (j = 0; j < LEAVES; j++)
        {
            list.polytope[j] = &leaves[j];
        }

        for (j = 0; j < (int)(sizeof(textures) / 4); j++)
        {
            ((unsigned int *)textures)[j] = random_bits();
        }

        for (j = 0; j < 16; j++)
        {
            textures[j].attr = (random_bits() & 0x100) ? 0x100 : random_bits();
        }

        /* the light is near a vertex */
        offset.x = random_bits() % 4001 - 2000;
        offset.y = random_bits() % 4001 - 2000;
        offset.z = random_bits() % 4001 - 2000;
        lightMatrix.t[0] = offset.x + near->x + (int)(random_bits() % 2001) - 1000;
        lightMatrix.t[1] = offset.y + near->y + (int)(random_bits() % 2001) - 1000;
        lightMatrix.t[2] = offset.z + near->z + (int)(random_bits() % 2001) - 1000;
        instance.matrix = (random_bits() & 0xF00) ? &lightMatrix : NULL;
        light->lightInstance = isLit ? &instance : NULL;
        light->r = (int)(random_bits() % 5001) - 1000;
        light->g = (int)(random_bits() % 5001) - 1000;
        light->b = (int)(random_bits() % 5001) - 1000;
        light->radius = random_bits() % 4000;
        reaverLight.lightInstance = NULL;

        if (isReaver)
        {
            /* the game has no light. The assembly gets this one as its own. */
            instance.matrix = &lightMatrix;
            reaverLight = *light;
            reaverPosition = *(Vector *)lightMatrix.t;
            light->lightInstance = NULL;
        }

        /* a leaf needs room for its polygons */
        pool->nextPrim = (unsigned long *)out->prims;
        pool->lastPrim = pool->nextPrim + ((random_bits() & 0x700) ? 8000 : 0xC00 / 4 - 2 + random_bits() % 200);
        depthQFogStart = random_bits() % 8000;
        depthQBlendStart = depthQFogStart + random_bits() % 3000;
        depthQFogFar = depthQBlendStart + random_bits() % 6000;
        depthQBackColor = random_bits() & 0xFFFFFF;
        SpecialFogClut = random_bits();
        random_gte();
        CTC2((random_bits() & 0x300) ? 320 : 100, 26);

        /* exact ties: vertices where the fog starts or ends, a face that its sortPush brings
         * to the front, and a leaf that the light just reaches or not */
        if (random_bits() & 0x100)
        {
            int depth = ((view.m[2][0] * near->x + view.m[2][1] * near->y + view.m[2][2] * near->z) >> 12) + view.t[2];

            switch (random_bits() >> 30)
            {
            case 0:  depthQFogFar = depth; break;
            case 1:  depthQFogStart = depth & ~3; break;
            case 2:  depthQBlendStart = depth & ~3; depthQFogStart = depthQBlendStart - 100; break;
            default: faces[nearest / 3].sortPush = -(depth / 16); break;
            }
        }

        if ((random_bits() & 0x700) == 0)
        {
            const Position *centre = &leaves[0].sphere.position;
            long x = labs(lightMatrix.t[0] - offset.x - centre->x);
            long y = labs(lightMatrix.t[1] - offset.y - centre->y);
            long z = labs(lightMatrix.t[2] - offset.z - centre->z);
            long distance = (x > y) ? x : y;

            distance = (distance > z) ? distance : z;
            leaves[0].sphere.radius = 0;
            light->radius = distance + random_bits() % 2;
            reaverLight.radius = light->radius;
        }

        before = gteRegs;
        memset(out, 0, sizeof(*out));
        clipSum = 0;

        end = DRAW_DisplayPolytopeList_S(&list, &terrain, &camera, pool, (unsigned long **)out->ot, &offset);
        after = gteRegs;
        result = *out;
        sum = clipSum;

        if (isReaver)
        {
            light->lightInstance = &instance;
        }

        memset(out, 0, sizeof(*out));
        clipSum = 0;
        gteRegs = before;
        assemblyEnd = asm_DRAW_DisplayPolytopeList_S(&list, &terrain, &camera, pool, out->ot, &offset);
        CHECK(end == assemblyEnd);
        CHECK(sum == clipSum);
        CHECK(memcmp(result.ot, out->ot, sizeof(out->ot)) == 0);

        /* Both leave parts of polygons after the end */
        CHECK(memcmp(result.prims, out->prims, (char *)end - (char *)out->prims) == 0);

        for (j = 0; j < 31; j++)
        {
            unsigned int unused = ((j == 4) || (j == 12)) ? 0xFFFF0000 : 0;

            CHECK((after.CP2C.r[j] | unused) == (gteRegs.CP2C.r[j] | unused));
        }

        polygons += end != (unsigned long *)out->prims;
    }

    CHECK(polygons > ROUNDS / 20 && clipped > 1000 && reaverLights > 1000);
}

#define SPLIT_FACES 25

/*
 * Two differences between the C and the assembly. The third texture word of a polygon
 * has u and v only: the assembly leaves the other half of its last use of the scratchpad
 * there, which the GPU does not read. And it does not write the corners of an untextured
 * Gouraud polygon in fog. Returns how many of those there are.
 */
static int clear_differences(unsigned int *prim, unsigned int *assemblyPrim, const unsigned int *end)
{
    int missing = 0;

    while (assemblyPrim < end)
    {
        int size = assemblyPrim[0] >> 24;

        if (size == 9 || (size == 7 && (prim[1] >> 24) != 0xE1))
        {
            prim[size] &= 0xFFFF;
            assemblyPrim[size] &= 0xFFFF;
        }

        if (size == 6 && (assemblyPrim[2] | assemblyPrim[4] | assemblyPrim[6]) == 0)
        {
            CHECK((prim[2] | prim[4] | prim[6]) != 0);
            prim[2] = prim[4] = prim[6] = 0;
            missing++;
        }

        prim += size + 1;
        assemblyPrim += size + 1;
    }

    return missing;
}

static void test_split_model(void)
{
    static TerrainOutput result;
    ModelMemory *memory = MODEL;
    TerrainOutput *out = (TerrainOutput *)OUTPUT;
    PrimPool *pool = (PrimPool *)(PORT_PSX_RAM + 0x20000);
    VertexPool *vertices = (VertexPool *)(PORT_PSX_RAM + 0x30000);
    int missing = 0;
    int cases[8] = { 0 };       /* drawn faces, by the corners over the plane */
    int i;
    int j;

    scenario = "DRAW_SplitModel_S";

    for (i = 0; i < ROUNDS / 6; i++)
    {
        MATRIX view;
        SVECTOR turn;
        GTERegisters before, after;
        unsigned long *end;
        int size = (random_bits() & 0x300) ? 300 : 2000;

        for (j = 0; j < (int)(sizeof(*memory) / 4); j++)
        {
            ((unsigned int *)memory)[j] = random_bits();
        }

        turn.vx = random_bits() & 0xFFF;
        turn.vy = random_bits() & 0xFFF;
        turn.vz = random_bits() & 0xFFF;
        RotMatrix(&turn, &view);
        view.t[0] = random_bits() % 1001 - 500;
        view.t[1] = random_bits() % 1001 - 500;
        view.t[2] = random_bits() % ((random_bits() & 0x300) ? ((random_bits() & 0x700) ? 4000 : 14000) : 1000);
        memory->model.numFaces = random_bits() % (SPLIT_FACES + 1);
        memory->model.faceList = memory->faces;
        memory->model.vertexList = memory->vertices;

        for (j = 0; j < MODEL_VERTICES; j++)
        {
            PVertex *v = &vertices->vertex[j];

            memory->vertices[j].normal = random_bits() % 244;
            *(unsigned int *)&vertices->color[j] = random_bits();
            v->x = random_bits() % (size * 2) - size;
            v->y = random_bits() % (size * 2) - size;
            v->otz = random_bits();
            *(short *)&v->otz = (random_bits() & 0x700) ? (int)(random_bits() % (size * 2)) - size : (int)(random_bits() % 5) - 2;
        }

        for (j = 0; j < 16; j++)
        {
            memory->textures[j].sortPush = (random_bits() & 0x300) ? (int)(random_bits() % 41) - 20 : random_bits();
            memory->textures[j].color &= 0x3FFFFFFF;    /* a code of 0xE1 is a drawing mode */
        }

        for (j = 0; j < SPLIT_FACES; j++)
        {
            MFace *face = &memory->faces[j];

            face->face.v0 = random_bits() % MODEL_VERTICES;
            face->face.v1 = random_bits() % MODEL_VERTICES;
            face->face.v2 = random_bits() % MODEL_VERTICES;
            face->normal = random_bits() % 244;
            face->flags = (random_bits() & 0xF) | ((random_bits() & 0x700) ? 0 : 0x10);
            face->color = (face->flags & 0x2) ? (long)&memory->textures[random_bits() & 15] : (long)random_bits();
        }

        pool->nextPrim = (unsigned long *)out->prims;
        pool->lastPrim = pool->nextPrim + ((random_bits() & 0x700) ? 8000 : random_bits() % 200);
        modelFadeValue = (random_bits() & 0x100) ? 0 : 1 + random_bits() % 4093;
        draw_belowSplit = random_bits() >> 31;
        gameTrackerX.gameData.asmData.dispPage = random_bits() >> 31;
        depthQBackColor = random_bits() & 0xFFFFFF;
        random_gte();

        /* no fog in half of them */
        if (random_bits() & 0x100)
        {
            CTC2(0, 27);
            CTC2(0, 28);
        }

        before = gteRegs;
        memset(out, 0, sizeof(*out));
        end = DRAW_SplitModel_S(&memory->model, NULL, vertices, &view, pool, (unsigned long **)out->ot);
        after = gteRegs;
        result = *out;
        memset(out, 0, sizeof(*out));
        gteRegs = before;
        CHECK(end == asm_DRAW_SplitModel_S(&memory->model, NULL, vertices, &view, pool, out->ot));
        CHECK(memcmp(result.ot, out->ot, sizeof(out->ot)) == 0);
        missing += clear_differences(result.prims, out->prims, (unsigned int *)end);
        CHECK(memcmp(result.prims, out->prims, (char *)end - (char *)out->prims) == 0);

        for (j = 0; j < 31; j++)
        {
            unsigned int unused = ((j == 4) || (j == 12)) ? 0xFFFF0000 : 0;

            CHECK((after.CP2C.r[j] | unused) == (gteRegs.CP2C.r[j] | unused));
        }

        if ((memory->model.numFaces == 1) && (end != (unsigned long *)out->prims))
        {
            const Face *face = &memory->faces[0].face;

            cases[((short)vertices->vertex[face->v0].otz > 0) | ((short)vertices->vertex[face->v1].otz > 0) << 1 |
                ((short)vertices->vertex[face->v2].otz > 0) << 2]++;
        }
    }

    for (i = 0; i < 8; i++)
    {
        CHECK(cases[i] > 10);
    }

    CHECK(missing > 1000);
}

/* the PSX's memory, where the assembly and the textures need it */
static void map_memory(void *address, size_t size)
{
    scenario = "memory";
#ifdef _WIN32
    CHECK(VirtualAlloc(address, size, 0x3000 /* reserve, commit */, 4 /* read, write */) == address);
#else
    CHECK(mmap(address, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0) == address);
#endif
}

int main(void)
{
    map_memory((void *)PORT_PSX_SCRATCHPAD, 0x1000);
    map_memory((void *)PORT_PSX_RAM, 0x100000);
    test_tables();
    test_matrices();
    test_quaternions();
    test_collision();
    test_null();
    test_visibility();
    test_vertex_objects();
    test_transform();
    test_draw_model();
    test_terrain();
    test_split_model();

    return 0;
}
