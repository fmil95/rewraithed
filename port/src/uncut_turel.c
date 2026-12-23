/*
 * -uncut: Turel's fight in the Lost Levels' Smokestack (mrlock6).
 *
 * Turel strikes, fires a projectile, screams, evades and laughs. No hit hurts
 * him. A Soul Reaver that charges when his projectile arrives takes it in. For
 * one use it can then throw him or break a pillar, and a thrown Turel breaks
 * the pillar that he hits. The fourth broken pillar starts the flood that
 * drowns him (uncut_turel_scene.c).
 *
 * The retail game has no code for his object, morboss. His states are those of
 * the February 4, 1999 prototype's module, with deadlines in place of its frame
 * counts. The rest repairs his data, which is not finished there.
 *
 * Called from MonsterTranslateAnim (MONAPI.c), and from SoulReaverCollide and
 * CollideReaverProjectile (REAVER.c) (fixups).
 */
#include "uncut_turel.h"
#include "Game/CAMERA.h"
#include "Game/COLLIDE.h"
#include "Game/FX.h"
#include "Game/GAMEPAD.h"
#include "Game/INSTANCE.h"
#include "Game/LIST.h"
#include "Game/LOAD3D.h"
#include "Game/MATH3D.h"
#include "Game/MEMPACK.h"
#include "Game/MONSTER/MISSILE.h"
#include "Game/MONSTER/MONAPI.h"
#include "Game/MONSTER/MONLIB.h"
#include "Game/MONSTER/MONMSG.h"
#include "Game/MONSTER/MONSTER.h"
#include "Game/PHYSICS.h"
#include "Game/PHYSOBS.h"
#include "Game/RAZIEL/RAZIEL.h"
#include "Game/RAZIEL/RAZLIB.h"
#include "Game/REAVER.h"
#include "Game/SAVEINFO.h"
#include "Game/SOUND.h"
#include "Game/STATE.h"
#include "Game/STREAM.h"
#include "Game/VOICEXA.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern GameTracker gameTrackerX;
extern FXTracker *gFXT;

/* FX.c, with no prototype in FX.h */
FX_MATRIX *FX_GetMatrix(FXTracker *fxTracker);
void FX_ShatterProcess(FX_PRIM *fxPrim, FXTracker *fxTracker);

int port_has_flag(const char *name);  /* pc_main.c */
int port_game_ticks(long *accumulator);     /* gpu_hooks.c */

#define TUREL_TYPE          0x10402     /* MonsterAttributes.whatAmI */
#define REAVER_CHARGED      9           /* ReaverData.CurrentReaver with Turel's projectile */
#define REAVER_MATERIAL     2
#define PILLAR              0x200       /* BSPTree.flags */
#define STRIKE_HEIGHT       300         /* morlock's attackHeight for its attack of range 700 */
#define STRIKE_RANGE        500         /* his weapon sphere reaches 550 to 640 ahead */
#define STRIKE_NEAR         275         /* roninbss's attackRange. A strike can start 150 nearer or farther */
/* 1 is 1,250 of Raziel's health, and one health unit is 100,000 */
#define STRIKE_DAMAGE       60          /* his data: 5 */
#define STRIKE_NEAR_DAMAGE  45          /* nearer than STRIKE_FAR */
#define STRIKE_FAR          350
#define SHOT_DAMAGE         30          /* the data: 16 */
#define SCREAM_DAMAGE       8           /* nothing evades it (his data: about 5) */
#define PULL_TIME           (10 * 2048) /* 10 frames at 60 a second, in GameTracker.timeMult */
#define PUSH                260         /* the root motion of Raziel's clip 125, the light hit */
#define PUSH_MS             300         /* the length of his clip 56, the heavy hit */
#define PUSH_ROOM           200         /* his body and one step of the push */
#define STRIKE_TURN         8           /* frames: the sphere opens at frame 10 */
#define EVADE_RANGE         750         /* morlock's enemyAttackRange (his: 500) */
#define EVADE_SPEED         8192        /* the side jump at two times its speed */
#define EVADE_SLIDE         88          /* units a frame at EVADE_START: with the clip's, 900 in an evade */
#define EVADE_START         3           /* the keys of the side jumps: their rows' first, */
#define EVADE_END           24          /* and their end */
#define EVADE_ROOM          350         /* his body (236) and a slide at 30 frames a second */
#define CHEST               300         /* the height of a line to a wall: a step is higher */
#define THROW_RISE          40          /* a hop of about 500 units (his data: 100, 1,250 units) */
#define HIT_INTERVAL        4950        /* ms between two reactions, as RONINBSS_Message */
#define FALL_DISTANCE       300         /* less than a step of the arena (320) */
#define DOWN_ON_GROUND      150
#define DOWN_A_STEP         300         /* and the shared 100: more than a step */
#define MARKER_RANGE        300         /* he is at a marker */
#define FIRE_CHANCE         50          /* morlock's fireChance */
#define AIR_HEIGHT          300         /* over the floor: more than this is in the air */
#define ROUTE_MS            200         /* between two looks for his way */
#define ROUTE_TURN          512         /* 45 degrees: more, and he turns on the spot */

/* his voice lines on the disc */
#define VOICE_CRY           131
#define VOICE_SCREAM        198
#define VOICE_LAUGH         231
#define VOICE_DEATH         212

/* a pillar's shards */
#define SHARD_SPEED         60
#define SHARD_SPREAD        30
#define SHARD_RISE          40
#define SHARD_GRAVITY       -6
#define SHARD_LIFE          60          /* frames, or 6 after the floor */

/* keylist indices of the clips that have no MonsterAnim row */
#define CLIP_FALL_FLAT      10
#define CLIP_GET_UP         11
#define CLIP_DEATH          12
#define CLIP_BLEND          3           /* frames, as his strike's row */

/* The keys of CLIP_DEATH. From TURN_POSE to TURN_END he stands with his arms
 * spread. From SWIM_POSE to SWIM_END he hangs upright and moves his arms. */
#define TURN_POSE           40
#define TURN_END            65
#define FALL_START          75          /* he is flat at key 84 */
#define FALL_END            91
#define SWIM_START          105
#define SWIM_POSE           115
#define SWIM_END            138

#define SWIM_DEPTH          1000        /* the water's height over his feet: up to his shoulders */
#define FALL_BLEND          8
#define FALL_SPEED          2048
#define FALL_RISE           650         /* his hips are so much lower when he is flat */
#define FALL_WAIT           530         /* ms: the blend holds FALL_START */
#define FALL_MS             600         /* from the blend's end to key 84, then he sinks */
#define SINK_SPEED          425         /* units in a second */
#define CORPSE_HEIGHT       80          /* his hand and a foot hang under his flat body */
#define DEATH_SFX           35          /* MON_GeneralDeathEntry's sound for water */
#define BURN_MS             12000       /* MON_GeneralDeathEntry's time for the smoke */
#define CHARRED             0x101010    /* MON_Dead's colour for a burnt body */

/* mv->auxFlags */
#define TUREL_SCREAM        1           /* the projectile state is a scream */
#define TUREL_THROWN        2           /* the Reaver threw him: a pillar can break */
#define TUREL_BLIND         4           /* the next stun is the Sunlight Glyph's */
#define TUREL_RECOVER       8           /* from a throw to the end of his roar: no flinch */
#define TUREL_DEAD          16          /* the last part of his death */
#define TUREL_CRIED         32          /* his death cry played */

/* The pictures of the arena's falling water (terrain group CHUTE) and of its
 * surface, at the top of video memory. Each repeats after FLOW_ROWS rows. The
 * scratch place is the one that no unit and no part of Turel uses. */
#define CHUTE               9
#define FLOW_WIDTH          16
#define FLOW_ROWS           63
#define FLOW_SCRATCH_X      544
#define FLOW_SCRATCH_Y      189

static const struct
{
    short x;
    short speed;        /* rows in a second */
} flow[] = { { 528, 60 }, { 544, 60 }, { 512, 15 } };

/* one frame of the tuning data on the monster's clock */
#define FRAME_MS            33

typedef struct TurelVars_
{
    Position lastSeen;
    unsigned long screamTime;
    unsigned long fireTime;
    unsigned long stunEnd;
    unsigned long hitTime;
    unsigned long routeTime;
    int way;
    Position next;
    unsigned long sinkTime;
    int sinkFrom;
    int sinkFloor;
    int flowTime;
    long burnTicks;
    unsigned long pushTime;
    int pushLeft;
    Normal push;
} TurelVars;

typedef struct TurelTune_
{
    short laughOdds;
    short levelHeight;
    short shotRadius;
    short shotFromHeight;
    short shotToHeight;
    short laughFrames;
    short blindFrames;
    short screamSpeed;
    short screamFrames;
    short screamPower;
    short screamFrame;
    short throwSpeed;
    short throwRise;
    short fireFrames;
} TurelTune;

static TurelTune *turel_tune(Instance *instance)
{
    return (TurelTune *)((MonsterAttributes *)instance->data)->tunData;
}

static TurelVars *turel_vars(Instance *instance)
{
    return (TurelVars *)((MonsterVars *)instance->extraData)->extraVars;
}

static void stop(Instance *instance)
{
    instance->xVel = 0;
    instance->yVel = 0;
    instance->zVel = 0;
}

/* The tree's faces fly out from its middle as shards. The form of
 * _FX_BuildNonSegmentedSplinters, which takes a model's faces only. */
static void burst_pillar(Terrain *terrain, BSPTree *bsp)
{
    FX_MATRIX *fxMatrix[4];
    Sphere_noSq *sphere;
    SVector centre;
    BSPLeaf *leaf;
    int i;
    int count;

    sphere = &bsp->bspRoot->sphere;

    ADD_SVEC(SVector, &centre, Position, &sphere->position, Position, &bsp->globalOffset);

    FX_DoBlastRing(NULL, &centre, NULL, -1, sphere->radius / 4, sphere->radius * 2, sphere->radius, 640, 832, 0x100000, 0, 0, 0, 0, 0x808080, 0, 20, 30, 0);

    SOUND_Play3dSound((Position *)&centre, 48, 0, 127, 20000);

    CAMERA_SetShake(&theCamera, 20, 4096);

    GAMEPAD_Shock(1, 15 << 12, 200, 20 << 12);

    /* the shards of a group turn with its matrix (FX_ShatterProcess) */
    for (i = 0; i < 4; i++)
    {
        fxMatrix[i] = FX_GetMatrix(gFXT);

        if (fxMatrix[i] == NULL)
        {
            if (i == 0)
            {
                return;
            }

            fxMatrix[i] = fxMatrix[0];
        }
        else
        {
            MATH3D_SetUnityMatrix((MATRIX *)&fxMatrix[i]->lwTransform);
        }
    }

    count = 0;

    for (leaf = bsp->startLeaves; leaf < bsp->endLeaves; leaf++)
    {
        for (i = 0; i < leaf->numFaces; i++, count++)
        {
            TFace *face;
            TVertex *vertex[3];
            FX_PRIM *fxPrim;
            Position middle;
            long length;

            face = &leaf->faceList[i];

            fxPrim = FX_GetPrim(gFXT);

            if (fxPrim == NULL)
            {
                return;
            }

            vertex[0] = &terrain->vertexList[face->face.v0];
            vertex[1] = &terrain->vertexList[face->face.v1];
            vertex[2] = &terrain->vertexList[face->face.v2];

            middle.x = (vertex[0]->vertex.x + vertex[1]->vertex.x + vertex[2]->vertex.x) / 3;
            middle.y = (vertex[0]->vertex.y + vertex[1]->vertex.y + vertex[2]->vertex.y) / 3;
            middle.z = (vertex[0]->vertex.z + vertex[1]->vertex.z + vertex[2]->vertex.z) / 3;

            SUB_SVEC(Position, &fxPrim->v0, Vertex, &vertex[0]->vertex, Position, &middle);
            SUB_SVEC(Position, &fxPrim->v1, Vertex, &vertex[1]->vertex, Position, &middle);
            SUB_SVEC(Position, &fxPrim->v2, Vertex, &vertex[2]->vertex, Position, &middle);

            ADD_SVEC(Position, &fxPrim->position, Position, &middle, Position, &bsp->globalOffset);

            fxPrim->matrix = fxMatrix[count & 3];

            fxPrim->color = (vertex[0]->b0 << 16) | (vertex[0]->g0 << 8) | vertex[0]->r0;

            if (face->textoff != 0xFFFF)
            {
                /* the draw reads the UVs, the CLUT and the page, which a
                 * terrain texture has at a model texture's offsets */
                fxPrim->flags |= 0x1;

                fxPrim->texture = (TextureMT3 *)((char *)terrain->StartTextureList + face->textoff);

                fxPrim->color |= 0x24000000;
            }
            else
            {
                fxPrim->color |= 0x20000000;
            }

            fxPrim->process = FX_ShatterProcess;

            length = MATH3D_LengthXY(fxPrim->position.x - centre.x, fxPrim->position.y - centre.y);

            if (length == 0)
            {
                length = 1;
            }

            fxPrim->duo.phys.xVel = (((fxPrim->position.x - centre.x) * SHARD_SPEED) / length) + (rand() % SHARD_SPREAD) - (SHARD_SPREAD / 2);
            fxPrim->duo.phys.yVel = (((fxPrim->position.y - centre.y) * SHARD_SPEED) / length) + (rand() % SHARD_SPREAD) - (SHARD_SPREAD / 2);
            fxPrim->duo.phys.zVel = rand() % SHARD_RISE;

            fxPrim->duo.phys.xAccl = 0;
            fxPrim->duo.phys.yAccl = 0;
            fxPrim->duo.phys.zAccl = SHARD_GRAVITY;

            fxPrim->work0 = centre.z - sphere->radius;
            fxPrim->work1 = 4096;
            fxPrim->work3 = (rand() % 8) - 4;

            fxPrim->timeToLive = SHARD_LIFE;

            LIST_InsertFunc(&gFXT->usedPrimList, (NodeType *)fxPrim);
        }
    }
}

static int break_pillar(Level *level, int bspID)
{
    BSPTree *bsp;
    int i;

    bsp = level->terrain->BSPTreeArray;

    for (i = 0; i < level->terrain->numBSPTrees; i++, bsp++)
    {
        if ((bsp->ID == bspID) && ((bsp->flags & PILLAR)))
        {
            if ((bsp->flags & 0x3) == 0x3)
            {
                return 0;
            }

            bsp->flags |= 0x3;

            /* a save keeps the trees of a unit with this flag only */
            level->terrain->UnitChangeFlags |= 0x2;

            burst_pillar(level->terrain, bsp);

            return 1;
        }
    }

    return 0;
}

/* not when it bursts, and not in the pull of the Reaver */
static int in_flight(Instance *instance)
{
    return (((PhysObData *)instance->extraData)->Mode & 0x10) != 0;
}

/* The Reaver draws it in, as AbsorbPhysOb */
static void absorb_missile(Instance *instance, Instance *Force)
{
    PhysObData *Data;
    PhysObWeaponAttributes *weapon;

    if (in_flight(instance) == 0)
    {
        return;
    }

    weapon = PhysObGetWeapon(instance);

    COLLIDE_SegmentCollisionOff(instance, weapon->LeftHandSphere);
    COLLIDE_SegmentCollisionOff(instance, weapon->RightHandSphere);
    COLLIDE_SegmentCollisionOff(instance, weapon->ThrowSphere);

    Data = (PhysObData *)instance->extraData;

    /* ExecuteGravitate draws it to Force and scales it down to nothing. Its
     * own speed would take it off that line. */
    Data->Mode = (Data->Mode & ~0x10) | 0x24000;

    stop(instance);

    Data->Force = Force;

    Data->LinkNode = 0;

    /* one step a frame */
    Data->Steps = PULL_TIME / gameTrackerX.timeMult;
    Data->Step = 0;
}

/* SoulReaverPost gives a bolt the look of its Reaver's type and 2 more */
static int is_charged_bolt(Instance *bolt)
{
    return ((evObjectBirthProjectileData *)bolt->extraData)->joint == (REAVER_CHARGED + 2);
}

/* A weapon's sphere is on Raziel's body, as in RONINBSS_Collide */
static int on_raziel(CollideInfo *collideInfo)
{
    return (((HSphere *)collideInfo->prim0)->id == 9) && (collideInfo->type1 == 1) && (collideInfo->inst1 == gameTrackerX.playerInstance) &&
           (((HSphere *)collideInfo->prim1)->id == 8);
}

/* Raziel goes away from Turel. A Raziel who was just hit takes no hit and no
 * push. */
static void start_push(Instance *instance, CollideInfo *collideInfo)
{
    TurelVars *vars;
    Instance *raziel;

    vars = turel_vars(instance);

    raziel = gameTrackerX.playerInstance;

    if ((on_raziel(collideInfo) != 0) && (INSTANCE_Query(raziel, queryInvincible) == 0))
    {
        vars->push.x = raziel->position.x - instance->position.x;
        vars->push.y = raziel->position.y - instance->position.y;
        vars->push.z = 0;

        MATH3D_Normalize(&vars->push);

        vars->pushTime = MON_GetTime(instance);
        vars->pushLeft = PUSH;
    }
}

static void missile_process(Instance *instance, GameTracker *gameTracker)
{
    PhysObData *Data;
    Instance *Force;
    int last;

    Data = (PhysObData *)instance->extraData;

    /* read before the step: the last one removes the missile */
    Force = Data->Force;

    last = (Data->Step + 1) == Data->Steps;

    ProcessPhysicalObject(instance, gameTracker);

    if ((last != 0) && (INSTANCE_Query(Force, 1) == 0x20000))
    {
        INSTANCE_Post(Force, 0x800103, REAVER_CHARGED);
    }
}

/* Takes back `part` of 256 of its way in this frame. It keeps one unit or more,
 * so two that do not touch never stand still. */
static void fly_back(Instance *instance, int part)
{
    instance->position.x -= ((instance->position.x - instance->oldPos.x) * part) / 256;
    instance->position.y -= ((instance->position.y - instance->oldPos.y) * part) / 256;
    instance->position.z -= ((instance->position.z - instance->oldPos.z) * part) / 256;
}

/* His projectile and Raziel's bolt can pass each other in one frame at 30
 * frames a second. The collision sees only the end of the frame, so both go
 * back to where they were nearest, and the collision finds them there. */
static void meet_bolt(void)
{
    Instance *instance;
    Instance *missile;
    Instance *bolt;
    Position gap;
    Position step;
    int length;
    int passed;

    missile = NULL;
    bolt = NULL;

    for (instance = gameTrackerX.instanceList->first; instance != NULL; instance = instance->next)
    {
        if ((instance->processFunc == missile_process) && (in_flight(instance) != 0))
        {
            missile = instance;
        }
        else if ((instance->collideFunc == CollideReaverProjectile) && (in_flight(instance) != 0))
        {
            bolt = instance;
        }
    }

    if ((missile == NULL) || (bolt == NULL))
    {
        return;
    }

    SUB_SVEC(Position, &gap, Position, &bolt->oldPos, Position, &missile->oldPos);

    SUB_SVEC(Position, &step, Position, &bolt->position, Position, &missile->position);
    SUB_SVEC(Position, &step, Position, &step, Position, &gap);

    length = (step.x * step.x) + (step.y * step.y) + (step.z * step.z);

    passed = -((gap.x * step.x) + (gap.y * step.y) + (gap.z * step.z));

    if ((passed > 0) && (passed < length))
    {
        fly_back(missile, ((length - passed) * 256) / length);
        fly_back(bolt, ((length - passed) * 256) / length);
    }
}

int port_uncut_turel_reaver(Instance *instance)
{
    CollideInfo *collideInfo;
    ReaverData *reaverData;
    int blade;

    collideInfo = (CollideInfo *)instance->collideInfo;

    blade = INSTANCE_Query(instance, 1) == 0x20000;

    reaverData = (ReaverData *)instance->extraData;

    if (collideInfo->type0 != 1)
    {
        return 0;
    }

    if (blade != 0)
    {
        if (reaverData->CurrentReaver != REAVER_CHARGED)
        {
            return 0;
        }
    }
    else if (is_charged_bolt(instance) == 0)
    {
        return 0;
    }

    if (collideInfo->type1 == 3)
    {
        if ((break_pillar(STREAM_GetLevelWithID(instance->currentStreamUnitID), collideInfo->bspID) != 0) && (blade != 0))
        {
            COLLIDE_SegmentCollisionOff(instance, 0);

            reaverData->CurrentReaver = REAVER_MATERIAL;
        }

        return 0;
    }

    if (collideInfo->type1 != 1)
    {
        return 0;
    }

    if (blade == 0)
    {
        INSTANCE_Post((Instance *)collideInfo->inst1, 0x100001E, (intptr_t)instance);

        return 1;
    }

    if ((((HSphere *)collideInfo->prim0)->id == 9) && (((HSphere *)collideInfo->prim1)->id == 8))
    {
        COLLIDE_SegmentCollisionOff(instance, 0);

        INSTANCE_Post((Instance *)collideInfo->inst1, 0x100001D, (intptr_t)instance);

        reaverData->CurrentReaver = REAVER_MATERIAL;
    }

    return 1;
}

static int can_fire(Instance *instance)
{
    return turel_vars(instance)->fireTime <= MON_GetTime(instance);
}

static int on_his_level(Instance *instance)
{
    MonsterVars *mv;

    mv = (MonsterVars *)instance->extraData;

    if (mv->enemy == NULL)
    {
        return 1;
    }

    return abs(mv->enemy->instance->position.z - instance->position.z) <= turel_tune(instance)->levelHeight;
}

static int enemy_keeps_moving(Instance *instance)
{
    MonsterVars *mv;
    TurelVars *vars;
    TurelTune *tune;
    Instance *enemy;
    long dist;

    mv = (MonsterVars *)instance->extraData;

    vars = turel_vars(instance);

    tune = turel_tune(instance);

    if (mv->enemy == NULL)
    {
        return 0;
    }

    enemy = mv->enemy->instance;

    dist = MATH3D_LengthXY(enemy->position.x - vars->lastSeen.x, enemy->position.y - vars->lastSeen.y);

    vars->lastSeen = enemy->position;

    if ((dist << 12) <= (tune->screamSpeed * gameTrackerX.timeMult))
    {
        vars->screamTime = MON_GetTime(instance) + (tune->screamFrames * FRAME_MS);
    }

    return vars->screamTime <= MON_GetTime(instance);
}

static void scream_hit(Instance *instance)
{
    MonsterVars *mv;

    mv = (MonsterVars *)instance->extraData;

    if (mv->enemy != NULL)
    {
        INSTANCE_Post(mv->enemy->instance, 0x1000000, SetMonsterHitData(instance, NULL, SCREAM_DAMAGE * 256, 0, 0));
    }
}

/* A gliding or jumping Raziel, over the floor under him */
static int enemy_in_air(Instance *instance)
{
    MonsterVars *mv;
    Position from;
    Position to;

    mv = (MonsterVars *)instance->extraData;

    if (mv->enemy == NULL)
    {
        return 0;
    }

    from = mv->enemy->instance->position;
    to = from;

    from.z += AIR_HEIGHT;
    to.z -= AIR_HEIGHT;

    return port_uncut_turel_line(STREAM_GetLevelWithID(instance->currentStreamUnitID), &from, &to, 1) == 0;
}

static int shot_is_clear(Instance *instance)
{
    MonsterVars *mv;
    TurelTune *tune;
    Level *level;
    Instance *enemy;
    Position from;
    Position to;

    mv = (MonsterVars *)instance->extraData;

    tune = turel_tune(instance);

    level = STREAM_GetLevelWithID(instance->currentStreamUnitID);

    if (mv->enemy == NULL)
    {
        return 0;
    }

    enemy = mv->enemy->instance;

    from = instance->position;
    to = enemy->position;

    from.z += tune->shotRadius + tune->shotFromHeight;
    to.z += tune->shotRadius + tune->shotToHeight;

    if (port_uncut_turel_line(level, &from, &to, 3) != 0)
    {
        return 0;
    }

    from.z -= tune->shotRadius * 2;
    to.z -= tune->shotRadius * 2;

    return port_uncut_turel_line(level, &from, &to, 3) == 0;
}

/* the way from `from` to `to`, on the floor */
static void throw_along(Instance *instance, Position *from, Position *to)
{
    TurelTune *tune;
    Normal dir;

    tune = turel_tune(instance);

    dir.x = to->x - from->x;
    dir.y = to->y - from->y;
    dir.z = 0;

    MATH3D_Normalize(&dir);

    instance->xVel = (dir.x * tune->throwSpeed) / 4096;
    instance->yVel = (dir.y * tune->throwSpeed) / 4096;
    instance->zVel = THROW_RISE;
}

/* MON_PlayAnimID for a clip with no row, one time from `key`. Speed 0 holds
 * that key. A blend does not advance at speed 0, so `blend` is 0 then. */
static void play_clip(Instance *instance, int clip, int key, int blend, int speed)
{
    MonsterVars *mv;
    int i;

    mv = (MonsterVars *)instance->extraData;

    for (i = 0; i < mv->subAttr->numSections; i++)
    {
        G2EmulationInstanceSwitchAnimationAlpha(instance, i, clip, key, blend, 1, 0);
        G2EmulationInstanceSetAnimSpeed(instance, i, speed);
    }

    mv->anim = NULL;

    mv->mvFlags |= 0x4000000;

    instance->anim.section[0].callback = MON_AnimCallback;
    instance->anim.section[0].callbackData = instance;
}

/* A voice line stops the one that plays, so it waits for none */
static void say(int voice)
{
    if (VOICEXA_IsPlaying() == 0)
    {
        LOAD_PlayXA(voice);
    }
}

/* The water falls while it shows, as the disc's waterfalls: 2 rows in a
 * frame. The disc moves such a picture with copies of it in video memory
 * (PIPE3D_AnimateTerrainTextures), and Turel's textures leave no place for
 * those here. So the picture turns in its own place. */
static void flow_water(Instance *instance, TurelVars *vars)
{
    Terrain *terrain;
    RECT rect;
    int now;
    int rows;
    int i;

    terrain = STREAM_GetLevelWithID(instance->currentStreamUnitID)->terrain;

    now = MON_GetTime(instance);

    for (i = 0; (i < terrain->numBSPTrees) && (terrain->BSPTreeArray[i].ID != CHUTE); i++)
    {
    }

    if ((i < terrain->numBSPTrees) && (!(terrain->BSPTreeArray[i].flags & 0x1)))
    {
        for (i = 0; i < (int)(sizeof(flow) / sizeof(flow[0])); i++)
        {
            rows = (((now * flow[i].speed) / 1000) - ((vars->flowTime * flow[i].speed) / 1000)) % FLOW_ROWS;

            if (rows > 0)
            {
                setRECT(&rect, flow[i].x, 0, FLOW_WIDTH, FLOW_ROWS);
                MoveImage(&rect, FLOW_SCRATCH_X, FLOW_SCRATCH_Y);

                setRECT(&rect, FLOW_SCRATCH_X, FLOW_SCRATCH_Y + rows, FLOW_WIDTH, FLOW_ROWS - rows);
                MoveImage(&rect, flow[i].x, 0);

                setRECT(&rect, FLOW_SCRATCH_X, FLOW_SCRATCH_Y, FLOW_WIDTH, rows);
                MoveImage(&rect, flow[i].x, FLOW_ROWS - rows);
            }
        }
    }

    vars->flowTime = now;
}

/* A push that is fast at first and then slower, as MON_SetUpKnockBack gives a
 * monster. Not into a wall. */
static void push_raziel(Instance *instance, TurelVars *vars)
{
    Instance *raziel;
    Position from;
    Position to;
    int time;
    int step;

    raziel = gameTrackerX.playerInstance;

    time = PUSH_MS - (MON_GetTime(instance) - vars->pushTime);

    if (time < 0)
    {
        time = 0;
    }

    step = vars->pushLeft;

    vars->pushLeft = (PUSH * time * time) / (PUSH_MS * PUSH_MS);

    step -= vars->pushLeft;

    from = raziel->position;
    from.z += CHEST;

    to = from;
    to.x += (vars->push.x * PUSH_ROOM) / 4096;
    to.y += (vars->push.y * PUSH_ROOM) / 4096;

    if (port_uncut_turel_line(STREAM_GetLevelWithID(raziel->currentStreamUnitID), &from, &to, 1) != 0)
    {
        vars->pushLeft = 0;
        return;
    }

    raziel->position.x += (vars->push.x * step) / 4096;
    raziel->position.y += (vars->push.y * step) / 4096;
}

static void MORBOSS_Process(Instance *instance, GameTracker *gameTracker)
{
    MonsterVars *mv;
    TurelVars *vars;

    /* both are newer than Turel, so they moved before him in this frame */
    meet_bolt();

    MonsterProcess(instance, gameTracker);

    mv = (MonsterVars *)instance->extraData;

    vars = turel_vars(instance);

    flow_water(instance, vars);

    if (vars->pushLeft != 0)
    {
        push_raziel(instance, vars);
    }

    /* the script's first part, in the state that it holds him in */
    if ((!(mv->mvFlags & 0x200000)) && (G2EmulationInstanceQueryAnimation(instance, 0) == CLIP_DEATH) && (G2EmulationInstanceQueryFrame(instance, 0) >= TURN_END))
    {
        play_clip(instance, CLIP_DEATH, TURN_POSE, CLIP_BLEND, 4096);
    }
}

static void missile_collide(Instance *instance, GameTracker *gameTracker)
{
    CollideInfo *collideInfo;
    Instance *turel;
    Instance *reaver;
    PhysObWeaponAttributes *weapon;
    long damage;

    collideInfo = (CollideInfo *)instance->collideInfo;

    reaver = razGetHeldWeapon();

    /* It touches the two spheres of his body in one frame. The second time it
     * is in the pull, and GetPhysObCollisionType would still do the damage. */
    if ((on_raziel(collideInfo) != 0) && (reaver != NULL) && (INSTANCE_Query(reaver, 1) == 0x20000) &&
        (((ReaverData *)reaver->extraData)->ReaverChargeTime != 0))
    {
        absorb_missile(instance, reaver);
        return;
    }

    /* Raziel's bolt bursts in its own collide function. Only one with Turel's
     * projectile in it stops this one. */
    if ((collideInfo->type1 == 1) && (CheckPhysObFamily((Instance *)collideInfo->inst1, 7) != 0) && (is_charged_bolt((Instance *)collideInfo->inst1) == 0))
    {
        return;
    }

    turel = instance->parent;

    /* the game does not clear `parent` when it removes him */
    if ((turel != NULL) && (turel->instanceID != 0) && (turel->processFunc == MORBOSS_Process))
    {
        start_push(turel, collideInfo);
    }

    weapon = PhysObGetWeapon(instance);

    /* the Turelim's have the same record */
    damage = weapon->Damage;

    weapon->Damage = SHOT_DAMAGE * 256;

    CollidePhysicalObject(instance, gameTracker);

    weapon->Damage = damage;
}

static void MORBOSS_Collide(Instance *instance, GameTracker *gameTracker)
{
    MonsterVars *mv;
    CollideInfo *collideInfo;

    mv = (MonsterVars *)instance->extraData;

    collideInfo = (CollideInfo *)instance->collideInfo;

    start_push(instance, collideInfo);

    if ((collideInfo->type1 == 3) && ((mv->auxFlags & TUREL_THROWN)))
    {
        if (break_pillar(STREAM_GetLevelWithID(instance->currentStreamUnitID), collideInfo->bspID) != 0)
        {
            mv->auxFlags &= ~TUREL_THROWN;
        }
    }

    /* His flat pose is in the floor, and the game's answer to that lifts
     * him over it. Without this he stands up in the air and falls again. */
    if ((collideInfo->type1 == 3) && (instance->currentMainState == MONSTER_STATE_LANDONFEET))
    {
        return;
    }

    MonsterCollide(instance, gameTracker);
}

static void MORBOSS_Init(Instance *instance)
{
    MonsterVars *mv;
    TurelVars *vars;
    TurelTune *tune;

    MON_DefaultInit(instance);

    mv = (MonsterVars *)instance->extraData;

    tune = turel_tune(instance);

    instance->collideFunc = MORBOSS_Collide;
    instance->processFunc = MORBOSS_Process;

    vars = (TurelVars *)MEMPACK_Malloc(sizeof(TurelVars), MEMORY_TYPE_MORBOSSDATA);

    mv->extraVars = vars;

    memset(vars, 0, sizeof(*vars));

    vars->screamTime = MON_GetTime(instance) + (tune->screamFrames * FRAME_MS);
    vars->fireTime = MON_GetTime(instance) + (tune->fireFrames * FRAME_MS);

    mv->guardRange = 0;

    mv->age = 3;

    /* the reward scene's soul is his only one */
    mv->soulJuice = 0;

    RAZIEL_SetInteractiveMusic(SOUND_MODIFIER_BOSS_LOADED, 1);
}

static void MORBOSS_CleanUp(Instance *instance)
{
    MEMPACK_Free((char *)turel_vars(instance));

    RAZIEL_SetInteractiveMusic(SOUND_MODIFIER_BOSS_LOADED, 0);

    MON_CleanUp(instance);
}

/* The retail bosses' answer to a hit that does no damage. MonsterProcess
 * calls it with no hit in each frame. In the water that makes the smoke and
 * darkens his skin, at the pace of the PSX's frames. */
static void MORBOSS_DamageEffect(Instance *instance, evFXHitData *data)
{
    SVector location;
    int ticks;

    if (data != NULL)
    {
        location = data->location;

        FX_MakeHitFX(&location);

        SOUND_Play3dSound(&instance->position, 21, 650, 80, 15500);
    }
    else if (((MonsterVars *)instance->extraData)->causeOfDeath == MONSTER_CAUSEOFDEATH_WATER)
    {
        for (ticks = port_game_ticks(&turel_vars(instance)->burnTicks); ticks > 0; ticks--)
        {
            MON_DamageEffect(instance, NULL);
        }
    }
}

/* Raziel can lock on to him while he lives, and never finds him stunned or
 * grabbable */
static unsigned long MORBOSS_Query(Instance *instance, unsigned long query)
{
    MonsterVars *mv;
    unsigned long ret;

    mv = (MonsterVars *)instance->extraData;

    ret = MonsterQuery(instance, query);

    if ((query == queryHitState) && (ret != 0x40000000) && (!(mv->mvFlags & 0x200000)))
    {
        ret = 0x1000000;
    }

    return ret;
}

static void MORBOSS_Message(Instance *instance, unsigned long message, unsigned long data)
{
    MonsterVars *mv;
    TurelVars *vars;
    Instance *source;
    int laughs;

    mv = (MonsterVars *)instance->extraData;

    vars = turel_vars(instance);

    /* nothing takes him out of his death, but he swims before he dies */
    if (((mv->mvFlags & 0x200000)) && ((message != 0x1000017) || (data != 0) || ((mv->auxFlags & TUREL_DEAD))))
    {
        MonsterMessage(instance, message, data);
        return;
    }

    switch (message)
    {
    case 0x1000019:
        return;
    case 0x1000002:
    case 0x100000A:
        /* with data it is the grab or the impale itself */
        if (data != 0)
        {
            return;
        }

        break;
    case 0x1000023:
        if (data != 0x1000)
        {
            return;
        }

    case 0x1000000:
    case 0x100001F:
    case 0x1000021:
        /* his health is gone in one hit of the Reaver or of a constrict */
        laughs = (message != 0x1000000) || (((evMonsterHitData *)data)->power >= mv->maxHitPoints);

        if (laughs != 0)
        {
            instance->constrictAngle = 0;
        }

        if (((mv->auxFlags & TUREL_RECOVER)) || (MON_GetTime(instance) < vars->hitTime))
        {
            return;
        }

        vars->hitTime = MON_GetTime(instance) + HIT_INTERVAL;

        if (laughs != 0)
        {
            /* not blind, and no scream in place of his next shot */
            mv->auxFlags &= ~(TUREL_BLIND | TUREL_SCREAM);

            MON_SwitchStateDoEntry(instance, MONSTER_STATE_STUNNED);
            return;
        }

        /* no damage: the flinch only */
        ((evMonsterHitData *)data)->power = 0;
        break;
    case 0x40009:
    case 0x80001:
    case 0x80002:
    case 0x80003:
    case 0x80004:
    case 0x80005:
        return;
    case 0x80006:
        MON_MonsterGlow(instance, 0xFFFFFF, 70, 10, 20);

        mv->auxFlags |= TUREL_BLIND;

        MON_SwitchStateDoEntry(instance, MONSTER_STATE_STUNNED);
        return;
    case 0x1000017:
        if (data == 1)
        {
            play_clip(instance, CLIP_DEATH, 0, CLIP_BLEND, 4096);
            return;
        }

        if ((data == 2) || ((mv->mvFlags & 0x200000)))
        {
            mv->damageType = 0x10;

            mv->auxFlags &= ~(TUREL_THROWN | TUREL_RECOVER | TUREL_SCREAM);

            if (data == 0)
            {
                mv->auxFlags |= TUREL_DEAD;
            }

            MON_SwitchStateDoEntry(instance, MONSTER_STATE_GENERALDEATH);
        }

        break;
    case 0x100001D:
    case 0x100001E:
        source = (Instance *)data;

        if (message == 0x100001E)
        {
            throw_along(instance, &source->oldPos, &source->position);
        }
        else if (source->LinkParent != NULL)
        {
            /* away from the one who holds the Reaver */
            throw_along(instance, &source->LinkParent->position, &instance->position);
        }

        mv->auxFlags |= TUREL_THROWN | TUREL_RECOVER;

        MON_SwitchStateDoEntry(instance, MONSTER_STATE_THROWN);
        return;
    }

    MonsterMessage(instance, message, data);
}

static void MORBOSS_Idle(Instance *instance)
{
    MonsterVars *mv;
    int timeToFire;
    int movesTooMuch;

    mv = (MonsterVars *)instance->extraData;

    /* A script holds him (STOPCONTROL) until its camera ends and Raziel has
     * control. The fight's last scene stops him one frame before its camera. */
    if (((mv->mvFlags & 0x4)) && (theCamera.mode != 5) && (!(gameTrackerX.gameFlags & 0x10)))
    {
        mv->mvFlags &= ~0x4;
    }

    if ((mv->mvFlags & 0x4))
    {
        MON_Idle(instance);
        return;
    }

    timeToFire = can_fire(instance);

    movesTooMuch = enemy_keeps_moving(instance);

    if (((mv->behaviorState == 7) && ((mv->guardRange + 100) < MATH3D_LengthXYZ(instance->position.x - instance->intro->position.x, instance->position.y - instance->intro->position.y, instance->position.z - instance->intro->position.z))) || (on_his_level(instance) != 0) || (shot_is_clear(instance) != 0))
    {
        mv->behaviorState = 0;

        MON_SwitchState(instance, MONSTER_STATE_PURSUE);
    }
    else if ((movesTooMuch != 0) && (timeToFire != 0) && (enemy_in_air(instance) == 0))
    {
        mv->auxFlags |= TUREL_SCREAM;

        MON_SwitchState(instance, MONSTER_STATE_PROJECTILE);
    }
    else
    {
        MON_Idle(instance);
        return;
    }

    MON_DefaultQueueHandler(instance);
}

/* MON_Pursue with his own way in place of the shared planner's. Returns 0
 * when he has none. */
static int chase(Instance *instance)
{
    MonsterVars *mv;
    TurelVars *vars;
    Position *target;
    long range;

    mv = (MonsterVars *)instance->extraData;

    vars = turel_vars(instance);

    if (mv->enemy == NULL)
    {
        return 0;
    }

    if (vars->routeTime <= MON_GetTime(instance))
    {
        vars->routeTime = MON_GetTime(instance) + ROUTE_MS;

        vars->way = port_uncut_turel_route(instance, mv->enemy->instance, &vars->next);
    }

    mv->subAttr->downOnGroundOffset = DOWN_ON_GROUND;

    if (vars->way == TUREL_NO_WAY)
    {
        return 0;
    }

    if (MON_ShouldIFireAtTarget(instance, mv->enemy) != 0)
    {
        MON_SwitchState(instance, MONSTER_STATE_PROJECTILE);

        MON_DefaultQueueHandler(instance);
        return 1;
    }

    /* It tells of a step in front of him, also when the ramp goes up there.
     * His way has none, and fallDistance keeps him from walking off one. */
    MON_GroundMoveQueueHandler(instance);

    /* a message changed his state */
    if ((mv->mvFlags & 0x1))
    {
        return 1;
    }

    target = &mv->enemy->instance->position;

    mv->lookAtPos = target;

    range = mv->subAttr->combatAttributes->combatRange - 200;

    if (mv->enemy->distance < range)
    {
        MON_SwitchState(instance, MONSTER_STATE_COMBAT);
    }
    else if ((MATH3D_LengthXY(target->x - instance->position.x, target->y - instance->position.y) < range) ||
             ((vars->way == TUREL_WAY_NEAR) && (MATH3D_LengthXY(vars->next.x - instance->position.x, vars->next.y - instance->position.y) < MARKER_RANGE)))
    {
        /* Raziel is over him, or where he can't go */
        MON_PlayCombatIdle(instance, 2);

        MON_TurnToPosition(instance, target, mv->subAttr->speedPivotTurn);
    }
    else if (abs(AngleDiff(instance->rotation.z, MATH3D_AngleFromPosToPos(&instance->position, &vars->next))) > ROUTE_TURN)
    {
        MON_PlayCombatIdle(instance, 2);

        MON_TurnToPosition(instance, &vars->next, mv->subAttr->speedPivotTurn);
    }
    else
    {
        if (vars->way == TUREL_WAY_DOWN)
        {
            mv->subAttr->downOnGroundOffset = DOWN_A_STEP;
        }

        MON_PlayAnimIfNotPlaying(instance, MONSTER_ANIM_RUN, 2);

        MON_MoveToPosition(instance, &vars->next, mv->subAttr->speedRunTurn);
    }

    return 1;
}

static void MORBOSS_Pursue(Instance *instance)
{
    MonsterVars *mv;
    TurelVars *vars;
    int movesTooMuch;
    int inAir;

    mv = (MonsterVars *)instance->extraData;

    vars = turel_vars(instance);

    if (!(mv->mvFlags & 0x4))
    {
        movesTooMuch = enemy_keeps_moving(instance);

        inAir = enemy_in_air(instance);

        mv->behaviorState = 0;

        mv->mvFlags &= ~0x20;

        if ((can_fire(instance) != 0) && ((inAir != 0) || (vars->way == TUREL_WAY_NEAR) || (on_his_level(instance) == 0)))
        {
            if ((movesTooMuch != 0) && (inAir == 0))
            {
                mv->auxFlags |= TUREL_SCREAM;

                MON_SwitchState(instance, MONSTER_STATE_PROJECTILE);

                MON_DefaultQueueHandler(instance);
                return;
            }

            /* MON_ShouldIFireAtTarget reads this */
            mv->mvFlags |= 0x20;
        }

        if (chase(instance) != 0)
        {
            return;
        }
    }

    MON_Pursue(instance);
}

static MonsterMissile *turel_missile(Instance *instance)
{
    MonsterVars *mv;

    mv = (MonsterVars *)instance->extraData;

    return &((MonsterAttributes *)instance->data)->missileList[(int)mv->subAttr->combatAttributes->missileAttack];
}

static void MORBOSS_ProjectileEntry(Instance *instance)
{
    MonsterVars *mv;
    TurelVars *vars;
    TurelTune *tune;

    mv = (MonsterVars *)instance->extraData;

    vars = turel_vars(instance);

    tune = turel_tune(instance);

    vars->fireTime = MON_GetTime(instance) + (tune->fireFrames * FRAME_MS);

    if (!(mv->auxFlags & TUREL_SCREAM))
    {
        MON_ProjectileEntry(instance);
    }
    else
    {
        MON_PlayAnimFromList(instance, turel_missile(instance)->animList, 0, 1);

        say(VOICE_SCREAM);

        vars->screamTime = MON_GetTime(instance) + (tune->screamFrames * FRAME_MS);
    }
}

static void MORBOSS_Projectile(Instance *instance)
{
    MonsterVars *mv;
    TurelTune *tune;
    MonsterMissile *missileDef;
    Instance *missile;

    mv = (MonsterVars *)instance->extraData;

    tune = turel_tune(instance);

    if ((mv->auxFlags & TUREL_SCREAM))
    {
        if ((instance->flags2 & 0x10))
        {
            mv->auxFlags &= ~TUREL_SCREAM;

            MON_SwitchState(instance, MONSTER_STATE_COMBAT);
        }
        else if ((!(mv->auxFlags & TUREL_RECOVER)) && (G2EmulationInstanceQueryPassedFrame(instance, 0, tune->screamFrame) != 0))
        {
            scream_hit(instance);

            /* 7680: the 30 frames at 256 units that the ring lives. With a
             * smaller end radius FX_ContinueBlastRing removes it earlier. */
            FX_DoBlastRing(NULL, (SVector *)&instance->position, instance->matrix, -1, 1, 7680, 7196, 640, 832, 0x100000, 0, 0, 0, 0, 0xFFFFFF, 0, 20, 30, 0);
        }
    }
    else
    {
        missileDef = turel_missile(instance);

        if (mv->enemy == NULL)
        {
            MON_SwitchState(instance, MONSTER_STATE_COMBAT);
        }
        else if ((instance->flags2 & 0x10))
        {
            mv->attackState++;

            if (mv->attackState < missileDef->numAnims)
            {
                MON_PlayAnimFromList(instance, missileDef->animList, mv->attackState, 1);
            }
            else
            {
                MON_SwitchState(instance, MONSTER_STATE_COMBAT);
            }
        }
        else
        {
            if ((MON_AnimPlayingFromList(instance, missileDef->animList, missileDef->anim) != 0) && (G2EmulationInstanceQueryPassedFrame(instance, 0, missileDef->frame) != 0))
            {
                missile = MISSILE_FireAtInstance(instance, missileDef, mv->enemy->instance);

                if (missile != NULL)
                {
                    missile->processFunc = missile_process;
                    missile->collideFunc = missile_collide;
                }

                if (missileDef->reload != 0)
                {
                    mv->mvFlags &= ~0x20;
                }
            }

            MON_TurnToPosition(instance, &mv->enemy->instance->position, mv->subAttr->speedPivotTurn);
        }
    }

    MON_DefaultQueueHandler(instance);
}

static void MORBOSS_StunnedEntry(Instance *instance)
{
    MonsterVars *mv;
    TurelVars *vars;
    TurelTune *tune;
    MonsterAttributes *ma;

    mv = (MonsterVars *)instance->extraData;

    ma = (MonsterAttributes *)instance->data;

    vars = turel_vars(instance);

    tune = turel_tune(instance);

    if (!(mv->auxFlags & TUREL_BLIND))
    {
        vars->stunEnd = MON_GetTime(instance) + (tune->laughFrames * FRAME_MS);

        MON_PlayAnimFromList(instance, ma->auxAnimList, 1, 2);

        say(VOICE_LAUGH);
    }
    else
    {
        vars->stunEnd = MON_GetTime(instance) + (tune->blindFrames * FRAME_MS);

        MON_PlayAnimFromList(instance, ma->auxAnimList, 0, 1);

        mv->auxFlags &= ~TUREL_BLIND;
    }
}

static void MORBOSS_Stunned(Instance *instance)
{
    if (turel_vars(instance)->stunEnd <= MON_GetTime(instance))
    {
        MON_SwitchState(instance, MONSTER_STATE_COMBAT);
    }

    MON_DefaultQueueHandler(instance);
}

/* MON_HitEntry with no knock-back, as RONINBSS_HitEntry */
static void MORBOSS_HitEntry(Instance *instance)
{
    MonsterVars *mv;

    mv = (MonsterVars *)instance->extraData;

    if (mv->enemy != NULL)
    {
        mv->enemy->mirConditions |= 0x400;
    }

    mv->mvFlags |= 0x10000;

    MON_PlayAnim(instance, MONSTER_ANIM_HIT1, 1);

    mv->mode = 0x8000;
}

/* Until the hit animation ends nothing runs, not even the message queue */
static void MORBOSS_Hit(Instance *instance)
{
    if ((instance->flags2 & 0x10))
    {
        if (rand() < (0x7FFF / turel_tune(instance)->laughOdds))
        {
            MON_SwitchState(instance, MONSTER_STATE_STUNNED);
        }
        else
        {
            MON_SwitchState(instance, MONSTER_STATE_COMBAT);
        }

        MON_DefaultQueueHandler(instance);
    }
}

/* The side jump moves him 311 units in 0.77 s. His body is 236 wide from
 * its middle, so that evades nothing. It plays at two times its speed, and
 * he slides to the same side while it plays. The slide is fast at first and
 * then slower, as the Turelim's evade. An evade can start in the frame that
 * ends the one before, so each frame sets the speed, and the slide follows the
 * clip. There is no slide into a wall: it can carry him through a pillar. */
static void MORBOSS_Combat(Instance *instance)
{
    MonsterVars *mv;
    MonsterCombatAttributes *combat;
    MonsterAttackAttributes *strike;
    Position from;
    Position to;
    int slide;
    short range;
    short heading;
    int i;

    mv = (MonsterVars *)instance->extraData;

    combat = mv->subAttr->combatAttributes;

    mv->auxFlags &= ~TUREL_RECOVER;

    range = combat->combatRange;

    /* an evade takes him out of his range, and MON_Combat ends it there */
    if (((mv->mvFlags & 0x40000000)) && (!(instance->flags2 & 0x12)))
    {
        combat->combatRange = 0x7FFF;
    }

    if (mv->enemy != NULL)
    {
        strike = &((MonsterAttributes *)instance->data)->attackAttributesList[(int)combat->attackList[0]];

        strike->attackRange = STRIKE_RANGE;

        if (mv->enemy->distance < STRIKE_RANGE)
        {
            strike->attackRange = (mv->enemy->distance > STRIKE_NEAR) ? (short)mv->enemy->distance : STRIKE_NEAR;
        }

        strike->damage = (mv->enemy->distance < STRIKE_FAR) ? STRIKE_NEAR_DAMAGE : STRIKE_DAMAGE;
    }

    MON_Combat(instance);

    combat->combatRange = range;

    if (!(mv->mvFlags & 0x40000000))
    {
        return;
    }

    for (i = 0; i < mv->subAttr->numSections; i++)
    {
        G2EmulationInstanceSetAnimSpeed(instance, i, EVADE_SPEED);
    }

    slide = (EVADE_SLIDE * (EVADE_END - G2EmulationInstanceQueryFrame(instance, 0))) / (EVADE_END - EVADE_START);

    heading = instance->rotation.z;

    /* to his left or right, as MON_ChooseCombatMove turns for a jump */
    instance->rotation.z += (MON_AnimPlaying(instance, MONSTER_ANIM_EVADELEFT) != 0) ? 1024 : -1024;

    PhysicsSetVelFromRot(instance, &instance->rotation, EVADE_ROOM);

    from = instance->position;
    from.z += CHEST;

    to = from;
    to.x += instance->xVel;
    to.y += instance->yVel;

    if (port_uncut_turel_line(STREAM_GetLevelWithID(instance->currentStreamUnitID), &from, &to, 1) != 0)
    {
        slide = 0;
    }

    PhysicsSetVelFromRot(instance, &instance->rotation, slide);

    instance->rotation.z = heading;

    instance->xAccl = 0;
    instance->yAccl = 0;
    instance->zAccl = 0;

    PhysicsMove(instance, &instance->position, gameTrackerX.timeMult);

    stop(instance);
}

static void MORBOSS_ThrownEntry(Instance *instance)
{
    MON_ThrownEntry(instance);

    /* or the floor under his flight catches him: he flies less than 250 over it */
    ((MonsterVars *)instance->extraData)->subAttr->downOnGroundOffset = 0;

    play_clip(instance, CLIP_FALL_FLAT, 0, 0, 0);
}

static void MORBOSS_Thrown(Instance *instance)
{
    MonsterVars *mv;

    mv = (MonsterVars *)instance->extraData;

    /* MON_Thrown lands him when this says ground, also on his way up */
    if (instance->zVel > 0)
    {
        mv->mvFlags &= ~0x2;
    }

    MON_Thrown(instance);
}

/* MON_ImpactEntry with no damage: the pillars are the fight */
static void MORBOSS_ImpactEntry(Instance *instance)
{
    MonsterVars *mv;

    mv = (MonsterVars *)instance->extraData;

    MON_PlayAnim(instance, MONSTER_ANIM_IMPACT, 1);

    say(VOICE_CRY);

    stop(instance);

    mv->mode = 0x8000;

    instance->checkMask &= ~0x20;
}

static void MORBOSS_FallEntry(Instance *instance)
{
    MON_FallEntry(instance);

    play_clip(instance, CLIP_FALL_FLAT, 0, 0, 0);
}

/* MON_LandOnFeetEntry with no damage. He falls flat. */
static void MORBOSS_LandOnFeetEntry(Instance *instance)
{
    MonsterVars *mv;

    mv = (MonsterVars *)instance->extraData;

    mv->auxFlags &= ~TUREL_THROWN;

    mv->subAttr->downOnGroundOffset = DOWN_ON_GROUND;

    instance->xAccl = 0;
    instance->yAccl = 0;
    instance->zAccl = 0;

    stop(instance);

    instance->checkMask &= ~0x20;

    play_clip(instance, CLIP_FALL_FLAT, 0, CLIP_BLEND, 4096);
}

/* Flat, then the get-up, then the roar */
static void MORBOSS_LandOnFeet(Instance *instance)
{
    MonsterVars *mv;

    mv = (MonsterVars *)instance->extraData;

    if ((instance->flags2 & 0x10))
    {
        if (G2EmulationInstanceQueryAnimation(instance, 0) != CLIP_GET_UP)
        {
            play_clip(instance, CLIP_GET_UP, 0, CLIP_BLEND, 4096);
        }
        else
        {
            mv->auxFlags |= TUREL_SCREAM;

            MON_SwitchState(instance, MONSTER_STATE_PROJECTILE);
        }
    }

    MON_DefaultQueueHandler(instance);
}

/* MON_GeneralDeathEntry for the script's death, with his own clip in place
 * of the agony row. It runs two times: for the swim (SETPIECE 2), then for the
 * fall (SETPIECE 0). */
static void MORBOSS_GeneralDeathEntry(Instance *instance)
{
    MonsterVars *mv;
    TurelVars *vars;

    mv = (MonsterVars *)instance->extraData;

    vars = turel_vars(instance);

    if (mv->damageType != 0x10)
    {
        MON_GeneralDeathEntry(instance);
        return;
    }

    if ((mv->auxFlags & TUREL_DEAD))
    {
        play_clip(instance, CLIP_DEATH, FALL_START, FALL_BLEND, FALL_SPEED);

        vars->sinkTime = MON_GetTime(instance) + FALL_WAIT;
        vars->sinkFrom = instance->position.z;
        return;
    }

    instance->flags2 |= 0x80;

    mv->mvFlags |= 0x202000;
    mv->mvFlags &= ~0x10;

    mv->causeOfDeath = MONSTER_CAUSEOFDEATH_WATER;

    MON_TurnOffAllSpheres(instance);

    instance->xAccl = 0;
    instance->yAccl = 0;
    instance->zAccl = 0;

    stop(instance);

    /* of a throw that the script's death ends */
    instance->checkMask &= ~0x20;

    play_clip(instance, CLIP_DEATH, SWIM_START, CLIP_BLEND, 4096);

    /* the script puts him on the floor first */
    vars->sinkFloor = instance->position.z + CORPSE_HEIGHT;

    mv->effectTimer = MON_GetTime(instance) + BURN_MS;

    MON_DamageEffect(instance, (evFXHitData *)SetFXHitData(NULL, 0, 0, 0x10));

    say(VOICE_SCREAM);

    /* a loop: it ends when he is on the floor */
    mv->effect = (void *)SOUND_Play3dSound(&instance->position, DEATH_SFX, 600, 80, 10000);
}

/* On the floor: no smoke and no sound. The burn stops while he is out of view,
 * so his skin gets its last colour here. */
static void char_corpse(Instance *instance)
{
    MonsterVars *mv;
    int i;

    mv = (MonsterVars *)instance->extraData;

    mv->effectTimer = 0;

    if (mv->effect != NULL)
    {
        SndEndLoop((unsigned long)mv->effect);

        mv->effect = NULL;
    }

    if (instance->perVertexColor != NULL)
    {
        for (i = 0; i < instance->object->modelList[instance->currentModel]->numVertices; i++)
        {
            *(int *)&instance->perVertexColor[i] = CHARRED;
        }
    }
}

/* There is no DEAD state after the script's death: that state fades him and
 * leaves a soul, and the reward scene has its own. */
static void MORBOSS_GeneralDeath(Instance *instance)
{
    MonsterVars *mv;
    TurelVars *vars;
    int key;
    int time;
    int z;
    int i;

    mv = (MonsterVars *)instance->extraData;

    vars = turel_vars(instance);

    if (mv->damageType != 0x10)
    {
        MON_GeneralDeath(instance);
        return;
    }

    key = G2EmulationInstanceQueryFrame(instance, 0);

    if (!(mv->auxFlags & TUREL_DEAD))
    {
        if (key >= SWIM_END)
        {
            play_clip(instance, CLIP_DEATH, SWIM_POSE, CLIP_BLEND, 4096);
        }

        z = STREAM_GetWaterZLevel(STREAM_GetLevelWithID(instance->currentStreamUnitID), instance) - SWIM_DEPTH;

        if (instance->position.z < z)
        {
            instance->position.z = z;
        }
    }
    else
    {
        if (key >= FALL_END)
        {
            for (i = 0; i < mv->subAttr->numSections; i++)
            {
                G2EmulationInstanceSetAnimSpeed(instance, i, 0);
            }
        }

        time = MON_GetTime(instance) - vars->sinkTime;

        /* his origin goes up while his body goes down in the clip */
        if (time < 0)
        {
            z = vars->sinkFrom;
        }
        else if (time < FALL_MS)
        {
            z = vars->sinkFrom + ((FALL_RISE * time) / FALL_MS);
        }
        else
        {
            z = vars->sinkFrom + FALL_RISE - (((time - FALL_MS) * SINK_SPEED) / 1000);
        }

        if (z <= vars->sinkFloor)
        {
            z = vars->sinkFloor;

            char_corpse(instance);
        }

        instance->position.z = z;

        /* after a line that still plays */
        if ((!(mv->auxFlags & TUREL_CRIED)) && (VOICEXA_IsPlaying() == 0))
        {
            mv->auxFlags |= TUREL_CRIED;

            LOAD_PlayXA(VOICE_DEATH);
        }
    }

    while (DeMessageQueue(&mv->messageQueue) != NULL)
    {
    }
}

/* morlock's evadeProbability, by the bits of MonsterIR.mirConditions */
static const char turelim_evade[12] = {90, 0, 0, 0, 0, 100, 0, 0, 0, 0, 0, 100};

/* his combat data with no evade weight gets the Turelim's */
static void set_evade(MonsterCombatAttributes *combat)
{
    static const char none[sizeof(turelim_evade)];

    if ((combat != NULL) && (memcmp(combat->evadeProbability, none, sizeof(none)) == 0))
    {
        memcpy(combat->evadeProbability, turelim_evade, sizeof(turelim_evade));

        combat->enemyAttackRange = EVADE_RANGE;
    }
}

static MonsterStateChoice MORBOSS_StateChoiceTable[] =
{
    {MONSTER_STATE_IDLE, {MON_IdleEntry, MORBOSS_Idle}},
    {MONSTER_STATE_PURSUE, {MON_PursueEntry, MORBOSS_Pursue}},
    {MONSTER_STATE_COMBAT, {MON_CombatEntry, MORBOSS_Combat}},
    {MONSTER_STATE_PROJECTILE, {MORBOSS_ProjectileEntry, MORBOSS_Projectile}},
    {MONSTER_STATE_STUNNED, {MORBOSS_StunnedEntry, MORBOSS_Stunned}},
    {MONSTER_STATE_HIT, {MORBOSS_HitEntry, MORBOSS_Hit}},
    {MONSTER_STATE_MISSILEHIT, {MORBOSS_HitEntry, MORBOSS_Hit}},
    {MONSTER_STATE_THROWN, {MORBOSS_ThrownEntry, MORBOSS_Thrown}},
    {MONSTER_STATE_IMPACT, {MORBOSS_ImpactEntry, MON_Impact}},
    {MONSTER_STATE_FALL, {MORBOSS_FallEntry, MON_Fall}},
    {MONSTER_STATE_LANDONFEET, {MORBOSS_LandOnFeetEntry, MORBOSS_LandOnFeet}},
    {MONSTER_STATE_GENERALDEATH, {MORBOSS_GeneralDeathEntry, MORBOSS_GeneralDeath}},
    {-1, {NULL, NULL}}
};

static MonsterFunctionTable MORBOSS_FunctionTable =
{
    MORBOSS_Init,
    MORBOSS_CleanUp,
    MORBOSS_DamageEffect,
    MORBOSS_Query,
    MORBOSS_Message,
    MORBOSS_StateChoiceTable,
    monVersion,
    OVERLAY_BUILD_DATE
};

void port_uncut_turel_bind(Object *object)
{
    MonsterAttributes *attributes;
    int i;

    attributes = (MonsterAttributes *)object->data;

    if ((attributes == NULL) || (attributes->whatAmI != TUREL_TYPE) || (attributes->tunData == NULL) || (object->numAnims <= CLIP_DEATH) || (object->relocModule != NULL) || (!port_has_flag("-uncut")))
    {
        return;
    }

    /* The Lost Levels' object has the module flag and no module. With the
     * flag, MonsterTranslateAnim drops the object's data, and MEMPACK moves
     * the module pointer with the object. Without it the table is resident,
     * as those of functionChoiceTable are. */
    object->oflags &= ~0x8000000;

    object->relocModule = &MORBOSS_FunctionTable;

    /* the game then loads the sound bank of his object's name */
    object->oflags2 |= 0x800000;

    for (i = 0; i < attributes->numAttackAttributes; i++)
    {
        if (attributes->attackAttributesList[i].attackHeight == 0)
        {
            attributes->attackAttributesList[i].attackHeight = STRIKE_HEIGHT;
            attributes->attackAttributesList[i].attackRange = STRIKE_RANGE;
            attributes->attackAttributesList[i].turnFrames = STRIKE_TURN;
        }
    }

    for (i = 0; i < attributes->numMissiles; i++)
    {
        attributes->missileList[i].fireChance = FIRE_CHANCE;
    }

    for (i = 0; i < attributes->numSubAttributes; i++)
    {
        attributes->subAttributesList[i]->fallDistance = FALL_DISTANCE;
        attributes->subAttributesList[i]->downOnGroundOffset = DOWN_ON_GROUND;

        set_evade(attributes->subAttributesList[i]->combatAttributes);
    }

    printf("[rewraithed] -uncut: Turel (morboss) bound to C\n");
}
