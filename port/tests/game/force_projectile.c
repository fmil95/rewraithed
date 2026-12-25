/*
 * -uncut: the plain and the amplified force (port/src/uncut_force.c).
 *
 * The hit, the enemies' answer, the marks on the terrain, the script's read
 * and the ripples are the game's code. A case runs without -uncut and with it,
 * each time without the ability and with it. Without -uncut the ability must
 * change nothing: a save from -uncut can have it.
 */
#include <string.h>

#include "Game/COLLIDE.h"
#include "Game/EVENT.h"
#include "Game/FX.h"
#include "Game/INSTANCE.h"
#include "Game/MONSTER/MONMSG.h"
#include "Game/OBTABLE.h"
#include "Game/PHYSOBS.h"
#include "Game/REAVER.h"
#include "Game/STATE.h"
#include "Overlays/roninbss/roninbss.h"
#include "uncut_turel.h"

#include "../common/check.h"

enum { RETAIL_RULES, RETAIL_ABILITY, PLAIN, AMPLIFIED, RULES };
enum { FORCE = 0, RETAIL_AMPLIFIED = 1, MATERIAL = 4, WATER = 6, FIRE = 8, TURELIM = 11 };       /* evObjectBirthProjectileData.joint */
enum { HIT = 0x1000000, REAVER_HIT = 0x1000021, THROW = 0x80001 };

/* EVENT.c, with no prototype in EVENT.h */
long EVENT_GetTGroupValue(TGroupObject *terrainGroup);

GameTracker gameTrackerX;

static int uncut;
static unsigned long abilities;
static Instance raziel, enemy, shot;
static PhysObData shotData;
static MATRIX matrices[2];
static HSphere weaponSphere = {.id = 9}, bodySphere = {.id = 8};
static CollideInfo contact;
static PhysObWeaponAttributes weapon = {.Damage = 4096, .knockBackDistance = 200, .knockBackFrames = 4};
static PhysObProjData looks[12];
static PhysObProjectileProperties properties = {.Properties = {.ID = 0xB00B, .family = 7}, .data = looks};
static Model model;
static Model *models[2] = {&model, &model};
static Object force = {.data = &properties, .modelList = models};
static BSPTree trees[3];
static Normal normals[1];
static Terrain terrain = {.BSPTreeArray = trees, .numBSPTrees = 3, .normalList = normals};
static Level level = {.terrain = &terrain};
static GenericBlastringParams ring;
static GenericFXObject effects = {.BlastList = &ring};
static Object particle = {.data = &effects};
static int rings;
static int ticks;          /* of 1/30 s in a frame */
static PrimPool pool;

/* what the enemy gets */
static struct
{
    int hits, power, push, frames;
    int reaverHits, reaverPower;
    int throwSpeed;
} got;

ObjectAccess objectAccess[27];

int port_has_flag(const char *name)
{
    return uncut && (strcmp(name, "-uncut") == 0);
}

uintptr_t INSTANCE_Query(Instance *instance, int query)
{
    CHECK((instance == &raziel) || (query != queryRazielAbilities));

    return (instance != &raziel) ? 0 : (query == queryRazielAbilities) ? abilities : 1;
}

void INSTANCE_Post(Instance *instance, int message, intptr_t data)
{
    if (instance != &enemy)
    {
        return;
    }

    if (message == HIT)
    {
        got.hits++;
        got.power = ((evMonsterHitData *)data)->power;
        got.push = ((evMonsterHitData *)data)->knockBackDistance;
        got.frames = ((evMonsterHitData *)data)->knockBackDuration;
    }
    else if (message == REAVER_HIT)
    {
        got.reaverHits++;
        got.reaverPower = ((evMonsterHitData *)data)->power;
    }
    else if (message == THROW)
    {
        /* 0 is the Force Glyph's message, which throws too */
        CHECK((data != 0) && (got.throwSpeed == 0));
        got.throwSpeed = data;
    }
}

Level *STREAM_GetLevelWithID(long id)
{
    (void)id;
    return &level;
}

/* no Reaver here holds Turel's projectile */
int port_uncut_turel_reaver(Instance *instance)
{
    (void)instance;
    return 0;
}

char *MEMPACK_Malloc(unsigned long allocSize, unsigned char memType)
{
    static long memory[256];

    (void)memType;
    CHECK(allocSize <= sizeof(memory));
    rings++;
    return (char *)memory;
}

#define NOTHING(name, ...) void name(__VA_ARGS__) { }
NOTHING(INSTANCE_KillInstance, Instance *instance)
NOTHING(COLLIDE_SegmentCollisionOff, Instance *instance, int segment)
NOTHING(COLLIDE_SegmentCollisionOn, Instance *instance, int segment)
NOTHING(COLLIDE_UpdateAllTransforms, Instance *instance, SVECTOR *offset)
long COLLIDE_GetNormal(short nNum, short *nrmlArray, SVector *nrml) { return 0; }

/* COLLIDE.c */
void COLLIDE_SetBSPTreeFlag(CollideInfo *collideInfo, short flag)
{
    ((Level *)collideInfo->level)->terrain->BSPTreeArray[collideInfo->bspID].flags |= flag;
}

static void set_rules(int rules)
{
    static const char *const names[] = {"without -uncut", "without -uncut, with the ability", "plain", "amplified"};

    scenario = names[rules];
    uncut = (rules == PLAIN) || (rules == AMPLIFIED);
    abilities = 0x4 | (((rules == RETAIL_ABILITY) || (rules == AMPLIFIED)) ? 0x100 : 0);
}

/* `look` flies from `from` and touches the enemy, or the terrain's group 1 */
static void hit(Instance *from, int look, int terrainToo)
{
    int i;

    memset(&got, 0, sizeof(got));
    memset(&shotData, 0, sizeof(shotData));
    memset(&enemy, 0, sizeof(enemy));
    memset(trees, 0, sizeof(trees));

    for (i = 0; i < COUNT(looks); i++)
    {
        looks[i] = (PhysObProjData){.model = 1, .startAnim = -1, .loopAnim = -1, .endAnim = -1, .weapon = &weapon};
    }

    shot = (Instance){.object = &force, .data = &properties, .extraData = &shotData, .parent = from, .xVel = 300, .matrix = matrices, .oldMatrix = matrices, .collideInfo = &contact};
    shotData.Mode = 0x10;
    shotData.throwingInstance = from;
    ((evObjectBirthProjectileData *)&shotData)->joint = look;
    contact = (CollideInfo){.type0 = 1, .prim0 = &weaponSphere, .inst0 = &shot, .level = &level, .bspID = 1};

    if (terrainToo)
    {
        static TFace face = {.textoff = 0xFFFF};

        contact.type1 = 3;
        contact.prim1 = &face;
        contact.inst1 = &trees[1];
    }
    else
    {
        contact.type1 = 1;
        contact.prim1 = &bodySphere;
        contact.inst1 = &enemy;
    }
}

static long read_group(long attribute)
{
    StreamUnit unit = {0};
    TGroupObject object = {.bspTree = &trees[1], .streamUnit = &unit, .attribute = attribute};

    return EVENT_GetTGroupValue(&object);
}

/* what the script reads of the enemy, which can be an obelisk as well */
static long read_object(long attribute)
{
    StackType object = {.data.instanceObject.instance = &enemy};

    CHECK(EVENT_TransformInstanceAttribute(NULL, &object, attribute, NULL) == 1);

    return object.data.Number.currentNumber;
}

static void test_hit(int rules)
{
    static const struct { int power, push, frames, throwSpeed; } expected[RULES] = {{4096, 200, 4, 100}, {4096, 200, 4, 100}, {0, 200, 4, 0}, {4096, 600, 6, 300}};

    set_rules(rules);
    hit(&raziel, FORCE, 0);
    CollidePhysicalObject(&shot, &gameTrackerX);

    CHECK((got.hits == 1) && (got.power == expected[rules].power));
    CHECK((got.push == expected[rules].push) && (got.frames == expected[rules].frames));
    CHECK(got.throwSpeed == expected[rules].throwSpeed);

    /* each of them opens what .FORCED opens, one time */
    CHECK(read_object(ATTR_FORCED) == 1);
    CHECK((read_object(ATTR_FORCED) == 0) && (enemy.flags == 0));
}

/* The retail game's own amplified projectile has no data: it marks the enemy
 * and does nothing else. */
static void test_retail_amplified(void)
{
    set_rules(RETAIL_ABILITY);
    hit(&raziel, RETAIL_AMPLIFIED, 0);
    looks[RETAIL_AMPLIFIED].weapon = NULL;
    CollidePhysicalObject(&shot, &gameTrackerX);

    CHECK((got.hits == 0) && (got.throwSpeed == 0));
    CHECK((enemy.flags == 0) && (enemy.flags2 == 0x10000));
}

static void test_reaver(int rules)
{
    set_rules(rules);
    hit(&raziel, MATERIAL, 0);
    CollideReaverProjectile(&shot, &gameTrackerX);

    CHECK(got.reaverHits == (rules != PLAIN));
    CHECK((got.hits == 1) && (got.power == ((rules == PLAIN) ? 0 : 4096)) && (got.push == ((rules == AMPLIFIED) ? 600 : 200)));
    CHECK((got.throwSpeed != 0) == (rules != PLAIN));

    /* fire still burns */
    hit(&raziel, FIRE, 0);
    CollideReaverProjectile(&shot, &gameTrackerX);
    CHECK((got.reaverHits == 1) && (got.reaverPower == 0x20));

    /* the disc has no record for the Water Reaver's, which is only in -uncut */
    hit(&raziel, WATER, 0);
    looks[WATER].weapon = NULL;
    CollideReaverProjectile(&shot, &gameTrackerX);
    CHECK((got.reaverHits == uncut) && (got.reaverPower == (uncut ? 0x10 : 0)) && (got.hits == 0));
}

static void test_enemies_shot(int rules)
{
    static Instance turelim;

    set_rules(rules);
    hit(&turelim, TURELIM, 0);
    CollidePhysicalObject(&shot, &gameTrackerX);

    CHECK((got.hits == 1) && (got.power == 4096) && (got.push == 200) && (got.throwSpeed == 0));
    CHECK((weapon.Damage == 4096) && (weapon.knockBackDistance == 200) && (weapon.knockBackFrames == 4));
}

static void test_door(int rules)
{
    set_rules(rules);
    hit(&raziel, FORCE, 1);
    CollidePhysicalObject(&shot, &gameTrackerX);

    CHECK((trees[0].flags == 0) && (trees[2].flags == 0));
    CHECK(read_group(ATTR_AMPLIFIEDFORCED) == (rules == AMPLIFIED));
    CHECK(read_group(ATTR_AMPLIFIEDFORCED) == 0);
    CHECK(read_group(ATTR_FORCED) == 1);
    CHECK((read_group(ATTR_FORCED) == 0) && (trees[1].flags == 0));
}

static void test_ripples(int rules)
{
    ObjectEffect effect = {.effectNumber = 15};

    set_rules(rules);
    objectAccess[10].object = &particle;

    hit(&raziel, FORCE, 0);
    rings = 0;
    FX_StartInstanceEffect(&shot, &effect, 0);
    CHECK(rings == (rules != PLAIN));

    /* the Reaver's burst, a Turelim's shot, and an object that is no projectile */
    hit(&raziel, MATERIAL, 0);
    FX_StartInstanceEffect(&shot, &effect, 0);
    hit(&enemy, FORCE, 0);
    FX_StartInstanceEffect(&shot, &effect, 0);
    enemy.parent = &raziel;
    FX_StartInstanceEffect(&enemy, &effect, 0);
    CHECK(rings == ((rules != PLAIN) + 3));
}

static int thrown;

void MON_LaunchMonster(Instance *instance, int zDirection, int power, int loft)
{
    (void)zDirection;
    CHECK((instance == &enemy) && (loft == 70));
    thrown = power;
}

/* the message of the Force Glyph has no data */
static void test_throw(void)
{
    static MonsterVars vars;
    Message message = {.ID = THROW};

    scenario = "throw";
    memset(&enemy, 0, sizeof(enemy));
    enemy.extraData = &vars;
    MON_DefaultMessageHandler(&enemy, &message);
    CHECK(thrown == 100);
    message.Data = 300;
    MON_DefaultMessageHandler(&enemy, &message);
    CHECK(thrown == 300);
}

static int dumahPower;

void MonsterMessage(Instance *instance, unsigned long message, unsigned long data)
{
    CHECK((instance == &enemy) && (message == HIT));
    dumahPower = ((evMonsterHitData *)data)->power;
}

unsigned long MON_GetTime(Instance *instance)
{
    (void)instance;
    return 10000;
}

/* Dumah takes 4096 from each hit, but nothing from the plain projectile */
static void test_dumah(int rules)
{
    RoninbssVars extra = {0};
    MonsterVars vars = {.extraVars = &extra};
    evMonsterHitData push = {.power = 0}, claw = {.power = 1};

    set_rules(rules);
    memset(&enemy, 0, sizeof(enemy));
    enemy.extraData = &vars;
    dumahPower = 0;
    RONINBSS_Message(&enemy, HIT, (unsigned long)&push);
    CHECK((dumahPower == ((rules == PLAIN) ? 0 : 4096)) && ((extra.hit_timer != 0) == (rules != PLAIN)));

    extra.hit_timer = dumahPower = 0;
    RONINBSS_Message(&enemy, HIT, (unsigned long)&claw);
    CHECK((dumahPower == 4096) && (extra.hit_timer > 10000));
}

/* The ring of a projectile and Raziel's shield: 4096 / 128 steps to fade in, whatever
 * the frame rate. Without -uncut each frame is a step. The pool is full, so
 * nothing is drawn. */
static void test_field(void)
{
    static const int in_frame[] = {1, 0, 1, 2};
    int i;

    for (uncut = 0; uncut < 2; uncut++)
    {
        FXForceFieldEffect field = {.instance = &shot, .size = 100, .deg_change = 64, .start_fade = 4096, .color = 0x802020};
        int all = 0;

        scenario = uncut ? "the pulse and the fade of a force field" : "a force field without -uncut";

        for (i = 0; i < COUNT(in_frame); i++)
        {
            ticks = in_frame[i];
            all += uncut ? ticks : 1;
            FX_DrawFField(&matrices[0], &field);
            CHECK((field.deg == (all * 64)) && (field.start_fade == 4096 - (all * 128)));
        }

        field.start_fade = 0;
        field.end_fade = 4096;

        for (i = 0; i < 2; i++)
        {
            ticks = i * 2;
            FX_DrawFField(&matrices[0], &field);
            CHECK(field.end_fade == 4096 - (512 * (uncut ? ticks : i + 1)));
        }
    }
}

int main(void)
{
    int rules;

    gameTrackerX.playerInstance = &raziel;
    gameTrackerX.primPool = &pool;
    gameTrackerX.gameData.asmData.MorphTime = 1000;
    ring.lifeTime = 10;

    for (rules = 0; rules < RULES; rules++)
    {
        test_hit(rules);
        test_reaver(rules);
        test_enemies_shot(rules);
        test_door(rules);
        test_ripples(rules);
        test_dumah(rules);
    }

    test_retail_amplified();
    test_throw();
    test_field();

    return 0;
}

int port_hud_ticks(void)
{
    return ticks;
}

/* how the ring is turned, coloured and how large it is does not matter here */
int rcos(int a)
{
    (void)a;
    return 0;
}

MATRIX *RotMatrixX(long r, MATRIX *m)
{
    (void)r;
    return m;
}

MATRIX *RotMatrixZ(long r, MATRIX *m)
{
    (void)r;
    return m;
}

void LoadAverageCol(unsigned char *v0, unsigned char *v1, long p0, long p1, unsigned char *v2)
{
    (void)v0;
    (void)v1;
    (void)p0;
    (void)p1;
    (void)v2;
}
