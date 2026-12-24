/*
 * -uncut: Raziel shoves the Undercity's blocks up a ramp, over its top and down
 * again. All other blocks move as in the retail game.
 *
 * The prototypes up to May 1999 have it (PHYSOBS_CheckForValidMove and
 * ExecuteSlopeSlideToStop). The retail game refuses each of these moves. A ramp
 * has a slope of 1:2. The block moves one tile (640) for each shove, and a clip
 * tilts it. To walk with the block, to pull it or to flip it on a ramp stays refused.
 * Without the clips (uncut_ramp_clips.c) the ramps stay refused too.
 *
 * Called from PushPhysOb, FlipPhysOb and ProcessPhysicalObject (PHYSOBS.c), and from
 * UpdateEngagementList (SENSES.c) (fixups).
 */
#include "Game/G2/ANMCTRLR.h"
#include "Game/G2/INSTNCG2.h"
#include "Game/GAMELOOP.h"
#include "Game/PHYSICS.h"
#include "Game/PHYSOBS.h"
#include "Game/STATE.h"
#include "Game/STREAM.h"
#include "uncut_ramp.h"

int port_has_flag(const char *name);  /* pc_main.c */

/* PHYSOBS.c, not in its header */
int CheckSlope(int Znormal, int Slope, int Slop);
void PHYSOBS_SetNewAnim(Instance *instance, PhysObData *Data, unsigned long modeBits, int path, int resetflg);

#define SHOVE           6       /* PhysObData.PathNumber: a push of one tile, with no hold */
#define ONTO_RAMP       8       /* and the block's clips on a ramp */
#define UP_RAMP         9
#define OVER_TOP        10
#define FROM_TOP        11
#define DOWN_RAMP       12
#define OFF_RAMP        13
#define STUB_KEYS       2       /* the most that a retail clip of these has */

#define MODE_READY      0x1     /* PhysObData.Mode */
#define MODE_FLIPS      0x8
#define MODE_RAMP       0x100
#define MODE_TILTED     0x200
#define MODE_RESTS      0x1000  /* no gravity */
#define MODE_CLIP_DONE  0x100000

#define TILE            640
#define FLAT            4096    /* the z of a floor's normal */
#define RAMP            3663
#define SLOP            16      /* A corner of undrct12's ramp is 4 units off. */
#define TILT            301     /* the angle of a ramp, as in ResetOrientation */
#define TILT_OFFSET     110     /* A tilted block is so far down the ramp from the middle of a tile, */
#define TILT_HEIGHT     36      /* and so high over the floor there. */
#define BELOW           304     /* Half a tile. Less 16, as a clip ends up to 14 units beside its place. */

enum { TERRAIN = 1, ANYTHING = 63 };      /* PCollideInfo.collideType */
enum { NO_FLOOR, LEVEL_FLOOR, RISING, FALLING, ACROSS };

/* the answers of port_uncut_ramp_move (uncut_ramp.h), beside a clip */
#define STAYS           0
#define NO_RAMP         7

/* What the line hits (PCollideInfo.type), or 0. `to` becomes the place of the hit.
 *
 * In the material realm a line ends at the first leaf of the terrain that it hits.
 * undrct12's ramp is over stairs, and there that is often a step. In the other realm
 * a line ends at the nearest face (COLLIDE_PointAndTerrainFunc). */
static int line_hits(Instance *block, int what, SVECTOR *from, SVECTOR *to, SVECTOR *normal)
{
    GameTrackerASMData *realm = &gameTrackerX.gameData.asmData;
    int type = realm->MorphType;
    PCollideInfo hit;

    hit.oldPoint = from;
    hit.newPoint = to;
    hit.collideType = (short)what;
    realm->MorphType = 1;
    gameTrackerX.block_collide_override = 1;    /* walls for blocks only, as in PHYSOBS_CheckForValidMove */
    PHYSICS_CheckLineInWorldMask(block, &hit);
    gameTrackerX.block_collide_override = 0;
    realm->MorphType = type;
    *normal = hit.wNormal;

    return hit.type;
}

/* The floor of the tile `ahead` units in front of the block, for its way. A ramp
 * counts at one of three places: undrct12's stairs under it have their edges in the
 * middle of a tile, 2 units higher. `at` gets the place. */
static int floor_kind(Instance *block, const PhysObData *Data, int ahead, SVECTOR *at)
{
    static const int place[] = { 0, -80, 80 };
    SVECTOR normal;
    int i, rise;

    for (i = 0; i < 3; i++)
    {
        int along = ahead + place[i];
        SVECTOR from = { .vx = block->position.x + Data->xForce * along, .vy = block->position.y + Data->yForce * along, .vz = block->position.z + TILE };

        *at = from;
        at->vz -= 2 * TILE;

        if (line_hits(block, TERRAIN, &from, at, &normal) != 3)
        {
            return NO_FLOOR;
        }

        if (CheckSlope(normal.vz, RAMP, SLOP))
        {
            rise = normal.vx * Data->xForce + normal.vy * Data->yForce;

            return (rise < -SLOP) ? RISING : (rise > SLOP) ? FALLING : ACROSS;
        }
    }

    return CheckSlope(normal.vz, FLAT, SLOP) ? LEVEL_FLOOR : NO_FLOOR;
}

/* a line from the block's middle to that of the next place, and on to its far side */
static int is_free(Instance *block, const PhysObData *Data, const SVECTOR *next)
{
    SVECTOR from = { .vx = block->position.x, .vy = block->position.y, .vz = block->position.z + TILE / 2 }, normal;
    SVECTOR to = { .vx = from.vx + Data->xForce * TILE * 3 / 2, .vy = from.vy + Data->yForce * TILE * 3 / 2, .vz = from.vz + (next->vz - block->position.z) * 3 / 2 };

    return line_hits(block, ANYTHING, &from, &to, &normal) == 0;
}

/* the clip for a shove of this block, STAYS or NO_RAMP */
static int ramp_clip(Instance *block, const PhysObData *Data)
{
    /* the six cases of the May prototype, from this floor to the next one */
    static const unsigned char clips[ACROSS + 1][ACROSS + 1] =
    {
        [LEVEL_FLOOR] = { [NO_FLOOR] = NO_RAMP, [LEVEL_FLOOR] = NO_RAMP, [RISING] = ONTO_RAMP, [FALLING] = FROM_TOP },
        [RISING] = { [LEVEL_FLOOR] = OVER_TOP, [RISING] = UP_RAMP },
        [FALLING] = { [LEVEL_FLOOR] = OFF_RAMP, [FALLING] = DOWN_RAMP }
    };
    SVECTOR here, next;
    int from = (Data->Mode & MODE_TILTED) ? floor_kind(block, Data, 0, &here) : LEVEL_FLOOR;
    int clip = clips[from][floor_kind(block, Data, TILE, &next)];

    return ((clip < ONTO_RAMP) || is_free(block, Data, &next)) ? clip : STAYS;
}

/* a block of the Undercity, with April's clips. No room of the retail game has such a name. */
static int has_ramps(const Instance *block)
{
    const Level *level = STREAM_GetLevelWithID(block->currentStreamUnitID);

    return port_has_flag("-uncut") && (level != NULL) && (level->worldName != NULL) && (_strnicmp(level->worldName, "undrct", 6) == 0) &&
        (block->object->numAnims > OFF_RAMP) && (block->object->animList[UP_RAMP]->keyCount > STUB_KEYS);
}

int port_uncut_ramp_move(Instance *block)
{
    PhysObData *Data = (PhysObData *)block->extraData;
    int clip = (has_ramps(block) && (Data->Mode & MODE_READY)) ? ramp_clip(block, Data) : NO_RAMP;

    if (clip == NO_RAMP)
    {
        return NO_RAMP;
    }

    if ((clip == STAYS) || (Data->PathNumber != SHOVE) || (PHYSOBS_IsAPushBlockAttached(block) != NULL))
    {
        Data->Mode &= ~MODE_FLIPS;      /* set by FlipPhysOb. The game's check clears it too */
        return STAYS;
    }

    PHYSOBS_SetNewAnim(block, Data, MODE_RAMP, clip, 1);

    return 3;
}

int port_uncut_ramp_reach(Instance *block)
{
    /* behind a block on undrct12's ramp he stands on the edge of a stair (80) */
    return (((PhysObData *)block->extraData)->Mode & MODE_TILTED) ? 256 + 80 : 256;
}

/* A save does not have the clip, so a loaded block can be anywhere on its way. It goes
 * to the normal place below on the ramp, whole tiles from the block's intro. Where the
 * ramp ends there, it is on a level floor. `up` is 1 or -1, as the ramp goes up or down in
 * front of the block. Returns the kind of the floor there. */
static int put_on_ramp(Instance *block, PhysObData *Data, int up, SVECTOR *floor)
{
    int x = up * Data->xForce, y = up * Data->yForce, kind;

    Data->px = (short)(block->intro->position.x - x * TILT_OFFSET);
    Data->py = (short)(block->intro->position.y - y * TILT_OFFSET);
    Data->pz = block->position.z;
    block->position.x -= x * BELOW;
    block->position.y -= y * BELOW;
    ResetOrientation(block);
    kind = floor_kind(block, Data, 0, floor);
    block->position.z = floor->vz + TILT_HEIGHT;        /* on a level floor the grid takes this away */

    return kind;
}

void port_uncut_ramp_slide(Instance *block)
{
    PhysObData *Data = (PhysObData *)block->extraData;
    int loaded = block->anim.section[0].keylistID < ONTO_RAMP;      /* it starts with clip 0 */
    int kind, up;
    SVECTOR floor;
    Position grid;

    if (!(Data->Mode & MODE_RAMP))
    {
        return;
    }

    if (!(Data->Mode & MODE_CLIP_DONE))
    {
        G2EmulationInstancePlayAnimation(block);
        return;
    }

    kind = floor_kind(block, Data, 0, &floor);
    up = (kind == RISING) - (kind == FALLING);

    if (loaded && (up != 0))
    {
        kind = put_on_ramp(block, Data, up, &floor);
    }

    Data->Mode = (Data->Mode & ~(MODE_CLIP_DONE | MODE_RAMP | MODE_TILTED)) | MODE_READY;
    grid = block->position;

    if (kind > LEVEL_FLOOR)
    {
        Data->Mode |= MODE_TILTED;
    }
    else
    {
        Data->Mode &= ~MODE_RESTS;
        grid = block->intro->position;
        grid.z = floor.vz;
        up = 0;
    }

    Data->px = grid.x;
    Data->py = grid.y;
    Data->pz = grid.z;
    ResetOrientation(block);

    if (loaded)
    {
        G2SVector3 tilt = { .x = (short)(up * Data->yForce * TILT), .y = (short)(-up * Data->xForce * TILT) };

        G2Anim_SetController_Vector(&block->anim, 2, G2ANIM_CTRLRTYPE_ADD_LOCALROT, &tilt);
        G2Instance_RebuildTransforms(block);
    }

    Data->Force = NULL;
    block->initialPos = block->position;
}
