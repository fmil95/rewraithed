/* -uncut: a block that is shoved over a ramp (port/src/uncut_ramp.c), through the
 * game's push, physics and collision code. The ramp of three tiles is over stairs,
 * as in undrct12, and the terrain's tree has the stairs first. A clip is one step
 * here. */
#include "Game/COLLIDE.h"
#include "Game/G2/ANMCTRLR.h"
#include "Game/G2/ANMG2ILF.h"
#include "Game/G2/INSTNCG2.h"
#include "Game/G2/QUATG2.h"
#include "Game/GAMELOOP.h"
#include "Game/INSTANCE.h"
#include "Game/PHYSOBS.h"
#include "Game/STATE.h"
#include "Game/STREAM.h"
#include "uncut_ramp.h"
#include "../common/check.h"

#include <string.h>

enum { FOOT = 320, RAMP_TILES = 3, HEAD = FOOT + RAMP_TILES * 640, TOP = RAMP_TILES * 320, WALL = HEAD + 1280, SIDE = 1600, STEP = 160 };
enum { DRAG = 3, SHOVE = 6, CLIPS = 15, UNIT = 12 };
enum { READY = 1, MOVES = 2, SLIDES = 0x100, TILTED = 0x200, CLIP_DONE = 0x100000 };
enum { MAX_FACES = 64 };

GameTracker gameTrackerX;
static TFace faces[MAX_FACES];
static TVertex vertices[MAX_FACES * 3];
static short normals[MAX_FACES * 3];
static int face_count, leaf_start;
static BSPLeaf leaves[3], *const near_wall = &leaves[2];
static BSPNode root, walls;
static BSPTree tree;
static Terrain terrain = { .vertexList = vertices, .faceList = faces, .normalList = (Normal *)normals, .BSPTreeArray = &tree, .numBSPTrees = 1 };
static Level level = { .terrain = &terrain, .streamUnitID = UNIT, .worldName = "undrct12" };
static StreamUnit room = { .level = &level, .StreamUnitID = UNIT, .used = 2 };
static InstanceList list;

static G2AnimKeylist clip[CLIPS], *clip_list[CLIPS];
static PhysObInteractProperties properties = { .Properties = { .ID = 0xB00B, .family = 1, .Type = 0xE } };
static Object object = { .oflags2 = 0x40000, .data = &properties, .animList = clip_list, .numAnims = CLIPS };
static MATRIX matrices[3];
static PhysObData data, rider_data;
static Instance block, rider;
static Intro intro = { .position = { 3 * 640, -640, -50 } };   /* the block's first place, three tiles from here */
static int uncut = 1;

/* How far each clip goes along and up, and its turn. The numbers are the test's own: a tile
 * for each shove, but for a few units. */
static short way[CLIPS][3] =
{
    [SHOVE] = { 640, 0, 0 }, [8] = { 536, 146, -300 }, { 634, 316, 0 }, { 738, 172, 300 }, { 741, -173, 300 }, { 643, -322, 0 }, { 531, -147, -300 }
};
static int lean;                /* the block's turn round y: 1024 is a quarter, and a ramp up to +x has -301 */
static int port_lines;          /* the line tests of the port */
static int enemy;               /* something stands in the way of each line that asks for objects */

/* --- the room --- */

/* a piece with these corners, anticlockwise from the side that is seen */
static void piece(const short at[4][3])
{
    double u[3], v[3], n[3], length;
    int i, k;

    for (k = 0; k < 3; k++)
    {
        u[k] = at[1][k] - at[0][k];
        v[k] = at[3][k] - at[0][k];
    }

    for (k = 0; k < 3; k++)
    {
        n[k] = u[(k + 1) % 3] * v[(k + 2) % 3] - u[(k + 2) % 3] * v[(k + 1) % 3];
    }

    length = __builtin_sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);

    for (i = 0; i < 2; i++, face_count++)
    {
        TFace *face = &faces[face_count];
        int index = face_count + 1, turned = n[0] < 0;      /* 13 bits: the x of a normal is not negative (COLLIDE_GetNormal) */

        CHECK(index < MAX_FACES);

        for (k = 0; k < 3; k++)
        {
            normals[index * 3 + k] = (short)(n[k] * 4096 / length * (turned ? -1 : 1));
        }

        face->face.v0 = (unsigned short)(face_count * 3);
        face->face.v1 = (unsigned short)(face_count * 3 + 1);
        face->face.v2 = (unsigned short)(face_count * 3 + 2);
        face->normal = (unsigned short)(turned ? -index : index);
        face->textoff = 0xFFFF;

        for (k = 0; k < 3; k++)
        {
            const short *corner = at[(k == 0) ? 0 : i + k];

            vertices[face_count * 3 + k].vertex = (Vertex){ corner[0], corner[1], corner[2] };
        }
    }
}

static void floor_piece(int x0, int x1, int y0, int y1, int z0, int z1)
{
    const short at[4][3] = { { (short)x0, (short)y0, (short)z0 }, { (short)x1, (short)y0, (short)z1 }, { (short)x1, (short)y1, (short)z1 }, { (short)x0, (short)y1, (short)z0 } };

    piece(at);
}

static void wall_piece(int x, int side, int z0, int z1)
{
    const short at[4][3] = { { (short)x, (short)side, (short)z0 }, { (short)x, (short)-side, (short)z0 }, { (short)x, (short)-side, (short)z1 }, { (short)x, (short)side, (short)z1 } };

    piece(at);
}

static void leaf(BSPLeaf *l)
{
    l->faceList = &faces[leaf_start];
    l->numFaces = (short)(face_count - leaf_start);
    l->flags = 2;
    l->box = (BoundingBox){ -4000, -SIDE, -1000, 8000, SIDE, 4000 };
    l->spectralBox = l->box;
    leaf_start = face_count;
}

/* the stairs' front edges are 2 units over the ramp, and 2 units in front of the middle of a tile */
static void build_room(void)
{
    int i;

    for (i = 0; i < RAMP_TILES * 640 / STEP; i++)
    {
        floor_piece(FOOT - 2 + i * STEP, FOOT - 2 + (i + 1) * STEP, -320, 320, i * STEP / 2 + 2, i * STEP / 2 + 2);
        wall_piece(FOOT - 2 + i * STEP, 320, i * STEP / 2 - 78, i * STEP / 2 + 2);
    }

    leaf(&leaves[0]);
    floor_piece(-3200, FOOT, -SIDE, SIDE, 0, 0);
    floor_piece(FOOT, HEAD, -320, 320, 0, TOP);
    floor_piece(FOOT, HEAD, 320, SIDE, 0, 0);
    floor_piece(HEAD, WALL, -SIDE, SIDE, TOP, TOP);
    wall_piece(WALL, SIDE, TOP, TOP + 1000);
    leaf(&leaves[1]);
    wall_piece(HEAD + 400, SIDE, TOP, TOP + 1000);
    leaf(near_wall);
    near_wall->numFaces = 0;

    /* a line's start and end are the same for these planes, so the back comes first */
    root.front = &walls;
    root.back = &leaves[0];
    walls.front = &leaves[1];
    walls.back = near_wall;
    tree.bspRoot = &root;
    tree.startLeaves = leaves;
    tree.endLeaves = leaves + 3;
}

/* --- the block --- */

static void set_matrices(Instance *instance)
{
    int i;

    for (i = 0; i < 3; i++)
    {
        instance->matrix[i].t[0] = instance->position.x;
        instance->matrix[i].t[1] = instance->position.y;
        instance->matrix[i].t[2] = instance->position.z + ((i > 0) ? 320 : 0);       /* the block's middle */
    }
}

static void put_block(int x, int y, int z, int mode)
{
    memset(&block, 0, sizeof(block));
    memset(&data, 0, sizeof(data));
    memset(&rider, 0, sizeof(rider));
    block.object = &object;
    block.data = &properties;
    block.extraData = &data;
    block.matrix = block.oldMatrix = matrices;
    block.currentStreamUnitID = UNIT;
    block.introUniqueID = 831;
    block.intro = &intro;
    block.position = block.oldPos = (Position){ (short)x, (short)y, (short)z };
    data.Mode = mode;
    data.px = (short)x;
    data.py = (short)y;
    data.pz = (short)z;
    list.first = &block;
    gameTrackerX.instanceList = &list;
    gameTrackerX.timeMult = 4096;
    gameTrackerX.gameData.asmData.MorphTime = 1000;
    gameTrackerX.gameData.asmData.MorphType = 0;
    lean = (mode & TILTED) ? -301 : 0;
    set_matrices(&block);
}

/* the clip that a push starts, or 0 */
static int push(int x, int y, int path)
{
    int moves = PushPhysOb(&block, (short)(x * 4096), (short)(y * 4096), (short)path, &rider) & 1;

    CHECK((gameTrackerX.gameData.asmData.MorphType == 0) && (gameTrackerX.block_collide_override == 0));
    CHECK(moves == ((data.Mode & READY) == 0));

    return moves ? data.PathNumber : 0;
}

/* the frames of the block's clip, or more, until it lies on its floor */
static void run_clip(int frames)
{
    int i;

    for (i = 0; (i < frames) || ((i < 9) && !(data.Mode & READY)); i++)
    {
        ProcessPhysicalObject(&block, &gameTrackerX);
        set_matrices(&block);
    }

    CHECK((data.Mode & READY) && !(data.Mode & (SLIDES | MOVES)));
}

/* --- the scenarios --- */

static const struct
{
    int way, clip, x, z, tilted;        /* where it is after that shove */
} trip[] =
{
    { 1, 8, 536, 146, 1 }, { 1, 9, 1170, 462, 1 }, { 1, 9, 1804, 778, 1 }, { 1, 10, 2560, TOP, 0 }, { 1, SHOVE, 3200, TOP, 0 },
    { -1, SHOVE, 2560, TOP, 0 }, { -1, 11, 1819, 787, 1 }, { -1, 12, 1176, 465, 1 }, { -1, 12, 533, 143, 1 }, { -1, 13, 0, 0, 0 },
    { -1, SHOVE, -640, 0, 0 }
};

static void check_trip(void)
{
    int i;

    scenario = "up the ramp, over its top and down again";
    put_block(0, 0, 0, READY);

    for (i = 0; i < COUNT(trip); i++)
    {
        CHECK(push(trip[i].way, 0, SHOVE) == trip[i].clip);
        run_clip(0);
        CHECK((block.position.x == trip[i].x) && (block.position.y == 0) && (abs(block.position.z - trip[i].z) <= 1));
        CHECK(lean == (trip[i].tilted ? -301 : 0));
        CHECK(((data.Mode & TILTED) != 0) == trip[i].tilted);
        CHECK(port_uncut_ramp_reach(&block) == (trip[i].tilted ? 336 : 256));
        CHECK((block.initialPos.x == block.position.x) && (data.Force == NULL));
    }
}

/* A save has the block's place and its Mode, but not the clip (InitPhysicalObject
 * starts clip 0). PathNumber has any value. */
static void check_save_in_clip(void)
{
    static const struct
    {
        const char *name;
        int way, x, z, lean;            /* in the save */
        int stopsX, stopsZ, tilted;
        int up, down;                   /* the clips of the next shove */
    } row[] =
    {
        { "a save where the block has a tilt, but not yet the ramp under it", 1, 211, 57, -186, 0, 0, 0, 8, SHOVE },
        { "a save at the end of the clip onto the ramp", 1, 431, 103, -301, 0, 0, 0, 8, SHOVE },
        { "a save in the middle of the ramp", 1, 847, 300, -301, 530, 141, 1, 9, 13 },
        { "a save on the way down", -1, 847, 300, -301, 530, 141, 1, 9, 13 },
        { "a save where the block goes over the top and is nearly level", 1, 2230, 890, -90, 1810, 781, 1, 10, 12 },
        { "a save where the block is over its floor", 1, 2420, 1060, -160, 2560, TOP, 0, SHOVE, 11 }
    };
    int i, dir;

    for (i = 0; i < COUNT(row); i++)
    {
        for (dir = -1; dir <= 1; dir += 2)
        {
            scenario = row[i].name;
            put_block(row[i].x, 0, row[i].z, SLIDES | 0x1000);
            data.xForce = (short)row[i].way;
            data.PathNumber = 13978;
            lean = row[i].lean;
            set_matrices(&block);
            run_clip(40);

            CHECK((block.position.x == row[i].stopsX) && (abs(block.position.z - row[i].stopsZ) <= 1) && (lean == (row[i].tilted ? -301 : 0)));
            CHECK(((data.Mode & TILTED) != 0) == row[i].tilted);
            CHECK(push(dir, 0, SHOVE) == ((dir > 0) ? row[i].up : row[i].down));
        }
    }
}

/* the ramp stops the block, and so does what stands in its way */
static void check_refusals(void)
{
    static const struct
    {
        const char *name;
        int x, y, z, tilted, wayX, wayY, path;
        int clip;
    } row[] =
    {
        { "he walks with the block to the ramp", 0, 0, 0, 0, 1, 0, 1, 0 },
        { "he pulls a block on the ramp", 1170, 0, 462, 1, 1, 0, DRAG, 0 },
        { "onto the side of the ramp", 640, 640, 0, 0, 0, -1, SHOVE, 0 },
        { "across the ramp", 1170, 0, 462, 1, 0, 1, SHOVE, 0 },
        { "beside the ramp", 0, 640, 0, 0, 1, 0, SHOVE, SHOVE },
        { "off the edge of a floor", -2880, 0, 0, 0, -1, 0, SHOVE, SHOVE },
        { "a wall behind the top", 1804, 0, 778, 1, 1, 0, SHOVE, 0 }
    };
    int i;

    for (i = 0; i < COUNT(row); i++)
    {
        scenario = row[i].name;
        put_block(row[i].x, row[i].y, row[i].z, READY | (row[i].tilted ? TILTED : 0));
        near_wall->numFaces = (i == COUNT(row) - 1) ? 2 : 0;
        CHECK(push(row[i].wayX, row[i].wayY, row[i].path) == row[i].clip);
    }

    near_wall->numFaces = 0;
    scenario = "a block on the block";
    put_block(0, 0, 0, READY);
    rider.object = &object;
    rider.data = &properties;
    rider.extraData = &rider_data;
    rider.matrix = matrices;
    rider.attachedID = (long)block.introUniqueID;
    block.next = &rider;
    CHECK(push(1, 0, SHOVE) == 0);

    scenario = "an enemy on the ramp below the top";
    put_block(2560, 0, TOP, READY);
    enemy = 1;
    CHECK(push(-1, 0, SHOVE) == 0);
    enemy = 0;

    scenario = "he takes hold of a block on the ramp, and lets go";
    put_block(1170, 0, 462, READY | TILTED | 0x1000);
    PhysicalObjectPost(&block, 0x800004, 0);
    CHECK((data.Mode == (READY | TILTED | 0x1000)) && (push(1, 0, SHOVE) == 9));

    scenario = "a block that falls";
    put_block(0, 0, 0, 0x4);
    data.xForce = 1;
    data.PathNumber = SHOVE;
    CHECK(port_uncut_ramp_move(&block) == 7);

    scenario = "the disc's clips";
    put_block(0, 0, 0, READY);
    clip[9].keyCount = 2;
    CHECK(push(1, 0, SHOVE) == 0);
    clip[9].keyCount = 9;
}

/* The same moves in a room of the retail game, and in this one without -uncut but with
 * April's clips from a mod. The port changes nothing, and the game decides. */
static void check_other_blocks(void)
{
    static const struct
    {
        const char *name;
        int x, y, z, way, path;
        int clip;
    } row[] =
    {
        { "retail: up the ramp", 0, 0, 0, 1, SHOVE, 0 },
        { "retail: off the top, as the game takes a stair for a level floor", 2560, 0, TOP, -1, SHOVE, SHOVE },
        { "retail: he pulls the block to the ramp", -640, 0, 0, 1, DRAG, DRAG }
    };
    int i, path, room_of_disc;

    for (room_of_disc = 0; room_of_disc <= 1; room_of_disc++)
    {
        level.worldName = room_of_disc ? "city12" : "undrct12";
        uncut = room_of_disc;

        for (i = 0; i < COUNT(row); i++)
        {
            scenario = row[i].name;

            for (path = 0; path < CLIPS; path++)
            {
                put_block(row[i].x, row[i].y, row[i].z, READY);
                data.xForce = (short)row[i].way;
                data.PathNumber = (short)path;
                gameTrackerX.block_collide_override = 5;
                port_lines = 0;
                CHECK((port_uncut_ramp_move(&block) == 7) && (port_lines == 0) && (data.Mode == READY) && (data.PathNumber == path));
                CHECK((gameTrackerX.block_collide_override == 5) && (gameTrackerX.gameData.asmData.MorphType == 0));
                port_uncut_ramp_slide(&block);
                CHECK((data.Mode == READY) && (port_uncut_ramp_reach(&block) == 256));
            }

            put_block(row[i].x, row[i].y, row[i].z, READY);
            CHECK(push(row[i].way, 0, row[i].path) == row[i].clip);
        }
    }

    level.worldName = "undrct12";
}

/* Off the top the game takes a stair for a level floor, and the block would lie flat in the ramp. */
static void check_flips(void)
{
    static const struct
    {
        const char *name;
        int x, z, tilted, way;
        int moves, moves_elsewhere;
    } row[] =
    {
        { "he flips the block on a level floor", 0, 0, 0, -1, 1, 1 },
        { "he flips the block onto the ramp", 0, 0, 0, 1, 0, 0 },
        { "he flips the block on the top", 2560, TOP, 0, 1, 1, 1 },
        { "he flips the block off the top", 2560, TOP, 0, -1, 0, 1 },
        { "he flips a block on the ramp", 1170, 462, 1, 1, 0, 0 }
    };
    int i, elsewhere, mode;

    for (i = 0; i < COUNT(row); i++)
    {
        for (elsewhere = 0; elsewhere <= 1; elsewhere++)
        {
            scenario = row[i].name;
            level.worldName = elsewhere ? "city12" : "undrct12";
            mode = READY | (row[i].tilted ? TILTED | 0x1000 : 0);
            put_block(row[i].x, 0, row[i].z, mode);
            CHECK((FlipPhysOb(&block, (short)(row[i].way * 4096), 0, &rider) & 1) == (elsewhere ? row[i].moves_elsewhere : row[i].moves));
            CHECK((data.Mode != mode) == (elsewhere ? row[i].moves_elsewhere : row[i].moves));
            CHECK((block.position.x == row[i].x) && (block.position.z == row[i].z));
        }
    }

    level.worldName = "undrct12";
}

int main(void)
{
    int i;

    for (i = 0; i < CLIPS; i++)
    {
        clip_list[i] = &clip[i];
        clip[i].keyCount = 9;
    }

    build_room();
    check_trip();
    check_save_in_clip();
    check_refusals();
    check_flips();
    check_other_blocks();
    puts("PASS ramp");

    return 0;
}

/* --- the rest of the game --- */

/* only the port calls it from another file */
void __real_PHYSICS_CheckLineInWorldMask(Instance *instance, PCollideInfo *info);
void __wrap_PHYSICS_CheckLineInWorldMask(Instance *instance, PCollideInfo *info)
{
    CHECK(gameTrackerX.block_collide_override == 1);
    port_lines++;
    __real_PHYSICS_CheckLineInWorldMask(instance, info);

    if (enemy && (info->collideType & 2))
    {
        info->type = 1;
    }
}

Level *STREAM_GetLevelWithID(long id)
{
    return (id == UNIT) ? &level : NULL;
}

StreamUnit *STREAM_GetStreamUnitWithID(long id)
{
    return (id == UNIT) ? &room : NULL;
}

int MEMPACK_MemoryValidFunc(char *address)
{
    return address == (char *)&level;
}

/* a clip from its first frame to its last. After a load it is clip 0, which moves nothing. */
void __wrap_G2EmulationInstancePlayAnimation(Instance *instance)
{
    int id = instance->anim.section[0].keylistID;

    data.Mode |= CLIP_DONE;
    lean += data.xForce * way[id][2];
    instance->position.x += data.xForce * way[id][0];
    instance->position.y += data.yForce * way[id][0];
    instance->position.z += way[id][1];
}

/* the model has the tilt only */
void G2Anim_DisableController(G2Anim *anim, int segNumber, int type) { (void)anim; (void)segNumber; (void)type; }
void G2Anim_EnableController(G2Anim *anim, int segNumber, int type) { (void)anim; (void)segNumber; (void)type; }
void G2Anim_SetController_Vector(G2Anim *anim, int segNumber, int type, G2SVector3 *vector) { (void)anim; (void)type; lean = (segNumber == 2) ? vector->y : lean; }
void G2Anim_SwitchToKeylist(G2Anim *anim, G2AnimKeylist *keylist, int keylistID) { CHECK(keylist == clip_list[keylistID]); anim->section[0].keylistID = (unsigned short)keylistID; }
void G2EulerAngles_FromMatrix(G2EulerAngles *euler, G2Matrix *matrix, long order) { (void)matrix; (void)order; memset(euler, 0, sizeof(*euler)); euler->y = (short)lean; }
void G2Instance_RebuildTransforms(Instance *instance) { set_matrices(instance); }
int port_has_flag(const char *name) { CHECK(strcmp(name, "-uncut") == 0); return uncut; }
void port_qol_reaver_projectile_light(Instance *instance) { (void)instance; }
