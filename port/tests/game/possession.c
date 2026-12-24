/* uncut_possession.c and uncut_possession_bolt.c: Raziel's shot, a possessed
 * monster at a switch, Raziel's body and the camera. The bolt and the lever are
 * the game's (PHYSOBS.c), and the test reads the lever as a level script does
 * (EVENT.c, EVENT_GetInstanceValue). A frame has the game's order: the pad, the
 * scripts, the objects, then their matrices. */
#include "common.h"
#include "Game/CAMERA.h"
#include "Game/EVENT.h"
#include "Game/EXTRA.h"
#include "Game/FX.h"
#include "Game/GAMELOOP.h"
#include "Game/INSTANCE.h"
#include "Game/MONSTER/MONSTER.h"
#include "Game/PHYSOBS.h"
#include "Game/RAZIEL/ATTACK.h"
#include "Game/RAZIEL/RAZIEL.h"
#include "Game/STATE.h"
#include "Game/STREAM.h"
#include "../common/check.h"

#include <math.h>
#include <string.h>

enum { UP = 0x1, THROW = 0x10, ATTACK = 0x20, FEED = 0x40, AIM = 0xC00 };     /* the pad's commands */
enum { ON = 0x1, ENABLED = 0x2, TURNING_ON = 0x4 };             /* a switch's status */
enum { ON_ANIM = 0, OFF_ANIM = 1, FAILED_ANIM = 2, ANIMS };
enum { PULL = 14, LEVER_ID = 912 };                             /* frames of an animation */
enum { TURNING = 0x10000000, ANIM_RUNS = 0x4000000 };           /* mv->auxFlags and mvFlags */
enum { CLIP = 19, TURN = 200, STEP = 25, ARM = 390 };           /* frames of the monster's clip, its turn and its walk in a frame, and its reach */

enum { STAND = 0, COIL = 110, CAST = 109, STASIS = 94, CAST_FRAMES = 8, FLY_FRAMES = 30 };     /* Raziel's clips */

GameTracker gameTrackerX;
MainTracker mainTrackerX;
Camera theCamera;

void port_uncut_frame(GameTracker *gameTracker);
void port_uncut_cutscene(int on);
void port_uncut_raziel_body(Player *player, RazielData *data);

static Instance raziel, monster, other, lever;
static MonsterAttributes attributes = { .magicnum = 0xACE00065 };
static MonsterVars vars;
static PhysObSwitchProperties properties;
static PhysObData leverData;
static Object object;
static InstanceList list;
static int frame, playing, left, played[ANIMS], swings, seen, halts;
static short direction;                                         /* what the monster was sent with */
static int message, controlled, stepSize = STEP, clips, clipLeft, idles, walks, stuck;                      /* of the monster */
static char roles[MONSTER_ANIM_FLIPSWITCH + 1];
static MonsterSubAttributes subAttributes = { .animList = roles };

/* Raziel, and what he shoots */
ObjectAccess objectAccess[20];
static MATRIX hips[5][50];                                      /* of raziel, monster, other and the bolt */
static ThrowItem force = { .coilAnim = COIL, .throwAnim = CAST, .throwFrameToLaunch = CAST_FRAMES, .velocity = 344 };
static ThrowItem *throws[6] = { [4] = &force };
static RazielData razielData = { .throwList = throws };
static Player player;
static Instance bolt, spear, *held;
static PhysObData boltData;
static Segment boltSegments[3];
static Model boltModel = { .numSegments = 3, .segmentList = boltSegments }, *boltModels[1] = { &boltModel };
static PhysObProjData looks[3] = { [2] = { .startAnim = -1, .loopAnim = -1, .endAnim = -1 } };
static PhysObProjectileProperties boltProperties = { .Properties = { .ID = 0xB00B, .family = 7, .Type = 0x1 }, .data = looks };
static Object boltObject = { .modelList = boltModels, .data = &boltProperties };
static FXForceFieldEffect ring, shield;
static FXParticle glow;
static int touches;              /* the bolt can hit things */
static int births, shields, shielded, dust, holdsAgain, clip, clipMode, stands, page = 1, uncut = 1, wall = 32767, ledge = -1;     /* the height of a wall between them, over the hips */

/* two other states of his */
static void in_the_water(void) { CHECK(!"called"); }
static void is_hit(void) { CHECK(!"called"); }
static void moves(void) { CHECK(!"called"); }

static int status(void)
{
    return (int)PhysicalObjectQuery(&lever, queryPhysicalStatus);
}

/* what a controlled monster does in its idle state (MON_Idle) */
static void monster_frame(void)
{
    if (vars.auxFlags & TURNING)
    {
        AngleMoveToward(&monster.rotation.z, vars.destination.z, TURN);
        vars.auxFlags &= (monster.rotation.z == vars.destination.z) ? ~TURNING : -1;
    }

    if ((clipLeft > 0) && (--clipLeft == 0))
    {
        vars.mvFlags &= ~ANIM_RUNS;
    }
}

static void set_matrix(Instance *instance, int index)
{
    int i;

    instance->oldMatrix = instance->matrix;
    instance->matrix = hips[index];

    for (i = 0; i < 50; i++)
    {
        hips[index][i].t[0] = instance->position.x;
        hips[index][i].t[1] = instance->position.y;
        hips[index][i].t[2] = instance->position.z + ((instance == &bolt) ? 0 : 300);
    }
}

static int bolt_lives(void)
{
    return (INSTANCE_Find(bolt.introUniqueID) == &bolt) && (bolt.extraData != NULL);
}

static void objects_frame(void)
{
    if (bolt_lives())
    {
        ProcessPhysicalObject(&bolt, &gameTrackerX);

        if (bolt.LinkParent != NULL)
        {
            bolt.position = raziel.position;
            bolt.position.z += 400;
        }

        set_matrix(&bolt, 3);

        if (bolt.flags & 0x20)          /* the game removes it at the end of the frame */
        {
            list.first = bolt.next;
            bolt.extraData = NULL;
        }
    }

    port_uncut_raziel_body(&player, &razielData);
}

static void step(long held)
{
    InstanceObject lookedAt = { &lever, ATTR_SWITCHON };

    gameTrackerX.controlCommand[0][0] = held;
    port_uncut_frame(&gameTrackerX);

    if ((gameTrackerX.gameMode != 6) && !(gameTrackerX.streamFlags & 0x100000))
    {
        seen += (EVENT_GetInstanceValue(&lookedAt) != 0);
        ProcessPhysicalObject(&lever, &gameTrackerX);
        monster_frame();
        objects_frame();
    }

    frame++;
}

static void steps(int count, long held)
{
    while (count-- > 0)
    {
        step(held);
    }
}

static int possesses(void)
{
    return (theCamera.focusInstance == &monster) || (theCamera.focusInstance == &other);
}

/* he aims, and holds Feed for so many frames */
static void shoot(int frames)
{
    step(AIM);
    steps(frames, AIM | FEED);
}

/* from the frame in which Feed is let go of. Returns how long it takes */
static int until_possessed(long held)
{
    int i;

    for (i = 0; (i < 300) && !possesses(); i++)
    {
        step(held);
    }

    return i;
}

/* Raziel and a monster in front of him, by a switch of the class, which has these states */
static void stand(const char *name, int class, int state)
{
    static MonsterVars otherVars;

    scenario = name;

    if (list.first != NULL)
    {
        step(possesses() ? FEED : 0);
        page = 0;
        step(0);
        page = 1;
        steps(PULL * 4, 0);     /* what the scenario before leaves comes to its end */
    }

    memset(&gameTrackerX, 0, sizeof(gameTrackerX));
    memset(&raziel, 0, sizeof(raziel));
    memset(&monster, 0, sizeof(monster));
    memset(&lever, 0, sizeof(lever));
    memset(&vars, 0, sizeof(vars));
    memset(&other, 0, sizeof(other));
    memset(&theCamera, 0, sizeof(theCamera));
    memset(&leverData, 0, sizeof(leverData));
    memset(played, 0, sizeof(played));
    memset(roles, -1, sizeof(roles));
    memset(&player, 0, sizeof(player));
    memset(&bolt, 0, sizeof(bolt));
    births = dust = holdsAgain = clip = stands = 0;
    shields = shielded = 0;
    ledge = -1;
    held = NULL;
    objectAccess[19].object = &boltObject;
    player.State.SectionList[0].Process = StateHandlerIdle;
    clips = clipLeft = idles = walks = stuck = 0;

    vars.subAttr = &subAttributes;
    monster.currentMainState = MONSTER_STATE_IDLE;
    monster.data = &attributes;
    monster.object = &boltObject;       /* for its model with segments */
    monster.extraData = &vars;
    monster.introUniqueID = 914;
    monster.position.y = 1000;
    monster.next = &lever;
    other = monster;            /* it joins the list in test_aim */
    other.extraData = &otherVars;
    other.introUniqueID = 915;
    lever.object = &object;
    lever.data = &properties;
    lever.extraData = &leverData;
    lever.introUniqueID = LEVER_ID;
    lever.position.y = 1200;
    raziel.position.y = 500;
    raziel.next = &monster;
    raziel.data = &razielData;
    list.first = &raziel;
    set_matrix(&raziel, 0);
    set_matrix(&monster, 1);
    set_matrix(&other, 2);
    theCamera.focusInstance = &raziel;

    properties = (PhysObSwitchProperties){ .Properties = { .family = 2, .ID = 0xB00B, .Type = 0x40 }, .Class = class, .onAnim = ON_ANIM,
        .offAnim = OFF_ANIM, .failedOnAnim = FAILED_ANIM, .enableAnim = 0xFF, .shutAnim = 0xFF, .engageXYDistance = 500, .engageZMinDelta = -8, .engageZMaxDelta = 8 };
    leverData.xForce = state;

    gameTrackerX.playerInstance = &raziel;
    gameTrackerX.instanceList = &list;
    gameTrackerX.timeMult = 4096;
    gameTrackerX.gameData.asmData.MorphTime = 1000;     /* no change of the realm: thrown things move */
    mainTrackerX.mainState = 1;
    playing = -1;
    seen = 0;
}

/* and he possesses it */
static void start(const char *name, int class, int state)
{
    stand(name, class, state);
    shoot(1);
    until_possessed(AIM);
    CHECK((theCamera.focusInstance == &monster) && (raziel.flags & 0x100) && (shields == 1));
    step(0);
    seen = halts = idles = 0;
    message = -1;
}

/* the lever is up again: a script saw one pull, and both ways were played one time */
static void check_one_pull(void)
{
    CHECK(seen > 0);
    CHECK((status() & (ON | TURNING_ON)) == 0);
    CHECK((played[ON_ANIM] == 1) && (played[OFF_ANIM] == 1) && (swings == 0));
}

static void test_lever(void)
{
    start("a tap works the lever", 6, ENABLED);
    step(ATTACK);
    CHECK(status() & TURNING_ON);
    steps(PULL, 0);
    CHECK((played[OFF_ANIM] == 0) && (status() & ON));
    steps(PULL * 2, 0);
    check_one_pull();

    start("a held lever stays down", 6, ENABLED);
    steps(PULL * 5, ATTACK);
    CHECK((status() & ON) && (played[OFF_ANIM] == 0) && (seen > PULL));
    step(0);
    CHECK(!(status() & ON));
    steps(PULL, 0);
    check_one_pull();

    start("Attack again during the pull", 6, ENABLED);
    step(ATTACK);
    steps(3, 0);
    steps(2, ATTACK);
    steps(PULL * 3, 0);
    check_one_pull();
    step(ATTACK);
    CHECK((played[ON_ANIM] == 2) && (status() & TURNING_ON));

    start("the glyph menu opens at the end of the pull", 6, ENABLED);
    step(ATTACK);
    steps(PULL, 0);
    CHECK((seen == 0) && !(status() & TURNING_ON));
    gameTrackerX.streamFlags |= 0x100000;
    steps(5, 0);
    gameTrackerX.streamFlags &= ~0x100000;
    steps(PULL * 2, 0);
    check_one_pull();
}

static void test_leaving(void)
{
    static const char *const name[] = { "Feed during the pull", "the monster dies during the pull", "a cutscene during the pull" };
    int i;

    for (i = 0; i < 3; i++)
    {
        start(name[i], 6, ENABLED);
        steps(3, ATTACK);

        if (i == 1)
        {
            monster.currentMainState = MONSTER_STATE_DEAD;
        }
        else if (i == 2)
        {
            port_uncut_cutscene(1);
        }

        steps(PULL * 3, ATTACK | ((i == 0) ? FEED : 0));        /* Raziel's Attack does not hold it */
        CHECK(!(raziel.flags & 0x100) && (shields == 0) && (controlled == (i == 1)));     /* a dead one hears nothing */
        check_one_pull();
        port_uncut_cutscene(0);
    }

    start("the lever's room goes", 6, ENABLED);
    step(ATTACK);
    monster.next = NULL;
    leverData.xForce = ON | ENABLED;
    steps(PULL, 0);
    CHECK(leverData.xForce == (ON | ENABLED));
}

/* the monster has a clip for a switch, and looks away from it */
static void start_hands(const char *name, int state)
{
    start(name, 6, state);
    roles[MONSTER_ANIM_FLIPSWITCH] = 40;
    monster.rotation.z = 1000;
    lever.position.y = monster.position.y + ARM;
}

static int faces_lever(void)
{
    return monster.rotation.z == (MATH3D_AngleFromPosToPos(&monster.position, &lever.position) & 0xFFF);
}

/* he goes to the lever and turns, until his clip starts */
static void until_clip(long held)
{
    int i;

    for (i = 0; (i < 40) && (clips == 0); i++)
    {
        CHECK((played[ON_ANIM] == 0) && (played[OFF_ANIM] == 0));
        step(held);
    }
}

static void test_hands(void)
{
    int i;

    start_hands("he turns, then his hands move with the lever", ENABLED);
    CHECK(!faces_lever());
    step(ATTACK);
    until_clip(UP);
    CHECK((clips == 1) && faces_lever() && (played[ON_ANIM] == 1) && (status() & TURNING_ON));
    step(ATTACK);
    steps(CLIP - 2, UP);
    CHECK((walks == 0) && (idles == 0));        /* he hears nothing until the end */
    steps(3, UP);
    CHECK((idles == 1) && (walks > 0));
    steps(PULL * 2, 0);
    CHECK(clips == 1);
    check_one_pull();

    start_hands("a lever that is on goes off, and stays", ON | ENABLED);
    step(ATTACK);
    until_clip(0);
    steps(3, 0);
    step(ATTACK);                               /* the lever is let go of, and he still pulls */
    steps(60, 0);
    CHECK((clips == 1) && (idles == 1) && !(status() & ON) && (played[OFF_ANIM] == 1) && (played[ON_ANIM] == 0) && (swings == 0));

    for (i = 0; i < 2; i++)
    {
        static const short place[2][2] = { { 60, 40 }, { -300, 780 } };

        start_hands((i == 0) ? "he is on top of the lever, and walks away from it" : "he is too far, and walks to it", ENABLED);
        lever.position.x = place[i][0];
        lever.position.y = monster.position.y + place[i][1];
        step(ATTACK);
        step(0);
        CHECK((played[ON_ANIM] == 0) && (walks == 1));
        steps(120, 0);
        CHECK((clips == 1) && (idles == 1) && faces_lever());
        CHECK(abs(MATH3D_LengthXYZ(monster.position.x - lever.position.x, monster.position.y - lever.position.y, 0) - ARM) <= STEP);
        check_one_pull();
    }

    start_hands("a wall is in his way", ENABLED);
    lever.position.y = monster.position.y + 800;
    stuck = 1;
    step(ATTACK);
    steps(200, 0);
    CHECK((clips == 1) && (idles == 1));
    check_one_pull();

    start_hands("he runs, and stands first", ENABLED);
    monster.currentMainState = MONSTER_STATE_PURSUE;
    step(ATTACK);
    steps(5, 0);
    CHECK(!(vars.auxFlags & TURNING) && (clips == 0));
    monster.currentMainState = MONSTER_STATE_IDLE;
    steps(60, 0);
    CHECK((clips == 1) && (idles == 1));
    check_one_pull();

    start_hands("Feed while he turns", ENABLED);
    steps(4, ATTACK);
    CHECK(vars.auxFlags & TURNING);
    step(FEED);
    CHECK(!(raziel.flags & 0x100) && !(vars.auxFlags & TURNING));
    steps(60, 0);
    CHECK((clips == 0) && (played[ON_ANIM] == 0) && (idles == 0));

    start_hands("the lever's room goes while he turns", ENABLED);
    steps(4, ATTACK);
    monster.next = NULL;
    steps(2, UP);
    CHECK((walks > 0) && (clips == 0) && !(vars.auxFlags & TURNING));

    start_hands("a hit while he turns", ENABLED);
    steps(4, ATTACK);
    CHECK(vars.auxFlags & TURNING);
    monster.currentMainState = MONSTER_STATE_HIT;
    step(0);
    CHECK(!(vars.auxFlags & TURNING));

    start_hands("a long way at 60 frames in a second", ENABLED);
    gameTrackerX.timeMult = 2048;
    lever.position.y = monster.position.y + ARM + 500;
    stepSize = STEP / 8;
    step(ATTACK);
    steps(400, 0);
    CHECK((clips == 1) && (abs(lever.position.y - monster.position.y - ARM) <= 40));
    stepSize = STEP;

    start_hands("he is out of the game, and not dead", ENABLED);
    monster.flags |= 0x800;
    steps(2, 0);
    CHECK(!(raziel.flags & 0x100) && !(monster.flags2 & 0x80));
}

static void test_other_switches(void)
{
    start("a wall switch stays", 1, ENABLED);
    step(ATTACK);
    steps(PULL * 3, 0);
    CHECK((status() & ON) && (played[ON_ANIM] == 1) && (played[OFF_ANIM] == 0));
    step(ATTACK);
    steps(PULL * 3, 0);
    CHECK(!(status() & ON) && (played[OFF_ANIM] == 1) && (swings == 0));

    start("no switch in reach", 6, ENABLED);
    lever.position.y = 9000;
    step(ATTACK);
    steps(PULL, 0);
    CHECK((swings == 1) && (played[ON_ANIM] == 0));
    swings = 0;
}

/* The game tells Raziel that nothing is pushed only while he has his controls.
 * StateHandlerMove takes a count of 4 for an answer while a key is held. */
static void test_body(void)
{
    start("Raziel's body stands still", 6, ENABLED);
    halts = 0;
    steps(10, 0);
    CHECK(halts == 10);
    step(FEED);
    halts = 0;
    steps(10, 0);
    CHECK(halts == 0);
}

/* GAMELOOP_ModeStartRunning gives him his controls */
static void test_pause(void)
{
    start("the game goes on after a pause", 6, ENABLED);
    raziel.flags &= ~0x100;
    step(UP);
    CHECK(raziel.flags & 0x100);

    stand("a pause while the bolt flies", 6, ENABLED);
    shoot(1);
    steps(CAST_FRAMES + 10, 0);
    raziel.flags &= ~0x100;
    step(UP);
    CHECK((bolt.LinkParent == NULL) && (raziel.flags & 0x100));
}

/* A loaded game can have a monster of the same number, which nobody controls */
static void test_other_game(void)
{
    start("the monster of a loaded game", 6, ENABLED);
    vars.mvFlags = 0;
    step(UP);
    CHECK(!possesses() && !(raziel.flags & 0x100) && (walks == 0));
}

/* The distance to the camera puts an instance to sleep (INSTANCE_DeactivateFarInstances),
 * and a script's camera can be far from the monster. */
static void test_awake(void)
{
    start("he stays awake while he is possessed", 6, ENABLED);
    CHECK(monster.flags2 & 0x80);
    monster.flags2 &= ~0x80;        /* a state of his ends (MONLIB.c) */
    step(0);
    CHECK(monster.flags2 & 0x80);
    step(FEED);
    steps(2, 0);
    CHECK(!(monster.flags2 & 0x80));
}

/* CAMERA_RestoreMode gives the camera to Raziel when a script's camera (mode 5) ends */
static void test_camera(void)
{
    start("a script's camera comes back to the monster", 6, ENABLED);
    CHECK(theCamera.focusInstance == &monster);
    theCamera.mode = 5;
    theCamera.focusInstance = &raziel;
    step(0);
    CHECK(theCamera.focusInstance == &raziel);
    theCamera.mode = 13;
    step(0);
    CHECK(theCamera.focusInstance == &monster);
    step(FEED);
    steps(2, 0);
    CHECK(theCamera.focusInstance == &raziel);
}

/* The stick, or the pad's four keys, and what the monster gets: his way in the
 * world, from the camera's. Raziel gets nothing. */
static void test_directions(void)
{
    enum { DOWN = 0x2, LEFT = 0x4, RIGHT = 0x8, SLOW = 0x200, KEEP = 0xC000 };
    static const struct { const char *name; long keys; short x, y, yaw; } way[] =
    {
        { "up", UP, 0, -128, 2048 }, { "up and right", UP | RIGHT, 128, -128, 1536 }, { "right", RIGHT, 128, 0, 1024 },
        { "down and right", DOWN | RIGHT, 128, 128, 512 }, { "down", DOWN, 0, 128, 0 }, { "down and left", DOWN | LEFT, -128, 128, 3584 },
        { "left", LEFT, -128, 0, 3072 }, { "up and left", UP | LEFT, -128, -128, 2560 }
    };
    long *command = gameTrackerX.controlCommand[0];
    int i, k;

    for (i = 0; i < COUNT(way) * 2; i++)
    {
        int stick = i & 1, yaw = (way[i / 2].yaw + 300) & 0xFFF;
        long held = (stick ? 0 : way[i / 2].keys) | ((i & 2) ? SLOW : 0);

        start(way[i / 2].name, 6, ENABLED);
        monster.position.z = 70;
        theCamera.lagZ = 300;
        command[1] = command[2] = 0xFFFF;
        command[3] = stick ? way[i / 2].x : 0;
        command[4] = stick ? way[i / 2].y : 0;
        stuck = 1;
        step(held);
        CHECK((walks == 1) && (direction == yaw) && (message == (0x10000000 | ((i & 2) ? 0x1000 : 0))));
        CHECK(abs(vars.destination.x - monster.position.x - (int)lround(sin(yaw * 3.14159265 / 2048) * 1500)) <= 1);
        CHECK(abs(vars.destination.y - monster.position.y + (int)lround(cos(yaw * 3.14159265 / 2048) * 1500)) <= 1);
        CHECK(vars.destination.z == 70);
        CHECK((command[0] == held) && (command[1] == KEEP) && (command[2] == KEEP) && (command[3] == 0) && (command[4] == 0));

        for (k = 0; k < 3; k++)         /* he hears one time that nothing is pushed */
        {
            message = -1;
            step(0);
            CHECK((walks == 1) && (message == ((k == 0) ? 0 : -1)));
        }
    }
}

/* A scene that the monster sets off is written for Raziel. He is where he stood when it ends, also if its script moves him after that. */
static void test_cutscene(void)
{
    static const Position stood = { 10, 520, 30 };
    int i;

    start("a cutscene starts", 6, ENABLED);
    raziel.position = stood;
    raziel.rotation.z = 700;
    port_uncut_cutscene(1);
    CHECK(!(raziel.flags & 0x100) && (theCamera.focusInstance == &raziel));
    raziel.position.x = 5000;
    raziel.rotation.z = 0;
    shoot(1);
    CHECK(!(raziel.flags & 0x100) && (raziel.position.x == 5000));      /* nobody can be possessed in it */

    scenario = "a cutscene ends";
    port_uncut_cutscene(0);

    for (i = 0; i < 4; i++)
    {
        CHECK((raziel.position.x == ((i < 3) ? stood.x : 5000)) && (raziel.rotation.z == ((i < 3) ? 700 : 0)));
        CHECK((i == 3) || ((raziel.position.y == stood.y) && (raziel.position.z == stood.z) && (raziel.oldPos.x == stood.x)));
        raziel.position.x = 5000;
        raziel.rotation.z = 0;
        step(0);
    }

    scenario = "a cutscene that Raziel sets off himself";
    port_uncut_cutscene(1);
    port_uncut_cutscene(0);
    step(0);
    CHECK(raziel.position.x == 5000);
}

/* Which monster he takes: the camera is at (0, 0), and he is 500 in front of it.
 * MATH3D_LengthXYZ gives 6% less than the distance along an axis. */
static void test_aim(void)
{
    static const struct { const char *name; short at[2][2]; long held; int state, flags, flags2, takes; } aim[] =
    {
        { "a monster in range", { { 0, 8900 } }, AIM, MONSTER_STATE_IDLE, 0, 0, 1 },
        { "a monster too far away", { { 0, 9100 } }, AIM, MONSTER_STATE_IDLE, 0, 0, 0 },
        { "55 degrees off the middle", { { 1638, 1147 } }, AIM, MONSTER_STATE_IDLE, 0, 0, 1 },
        { "58 degrees off the middle", { { -1696, 1060 } }, AIM, MONSTER_STATE_IDLE, 0, 0, 0 },
        { "he does not aim", { { 0, 1000 } }, 0x400, MONSTER_STATE_IDLE, 0, 0, 0 },
        { "a dead one", { { 0, 1000 } }, AIM, MONSTER_STATE_GENERALDEATH, 0, 0, 0 },
        { "an impaled one", { { 0, 1000 } }, AIM, MONSTER_STATE_IMPALEDEATH, 0, 0, 0 },
        { "one on a spike", { { 0, 1000 } }, AIM, MONSTER_STATE_TERRAINIMPALEDEATH, 0, 0, 0 },
        { "a hidden one", { { 0, 1000 } }, AIM, MONSTER_STATE_IDLE, 0x800, 0, 0 },
        { "one of the other realm", { { 0, 1000 } }, AIM, MONSTER_STATE_IDLE, 0, 0x4000000, 0 },
        { "the one nearer to the middle", { { 700, 1500 }, { 50, 2000 } }, AIM, MONSTER_STATE_IDLE, 0, 0, 2 },
        { "the nearer one", { { 0, 1500 }, { 0, 2000 } }, AIM, MONSTER_STATE_IDLE, 0, 0, 1 }
    };
    int i;

    for (i = 0; i < COUNT(aim); i++)
    {
        stand(aim[i].name, 6, ENABLED);
        monster.position.x = aim[i].at[0][0];
        monster.position.y = aim[i].at[0][1];
        monster.currentMainState = aim[i].state;
        monster.flags = aim[i].flags;
        monster.flags2 = aim[i].flags2;

        if (aim[i].at[1][1] != 0)
        {
            other.position.x = aim[i].at[1][0];
            other.position.y = aim[i].at[1][1];
            other.next = &lever;
            monster.next = &other;
        }

        step(aim[i].held);
        gameTrackerX.controlCommand[0][1] = FEED;
        step(aim[i].held | FEED);
        CHECK(gameTrackerX.controlCommand[0][1] == ((aim[i].held == AIM) ? 0 : FEED));      /* the press is not Raziel's */
        steps(100, aim[i].held);
        CHECK(((raziel.flags & 0x100) != 0) == (aim[i].takes != 0));
        CHECK(theCamera.focusInstance == ((aim[i].takes == 0) ? &raziel : (aim[i].takes == 1) ? &monster : &other));
        monster.flags = monster.flags2 = 0;
        monster.currentMainState = MONSTER_STATE_IDLE;
    }
}

static void test_without_uncut(void)
{
    long *command = gameTrackerX.controlCommand[0];
    long pad[5] = { 0, FEED | ATTACK, 0x1234, 50, -60 };
    int i;

    stand("without -uncut the pad is Raziel's", 6, ENABLED);
    uncut = 0;

    for (i = 0; i < 100; i++)
    {
        pad[0] = AIM | (((i > 2) && (i < 20)) ? FEED : 0);
        memcpy(command, pad, sizeof(pad));
        step(pad[0]);
        CHECK(memcmp(command, pad, sizeof(pad)) == 0);
    }

    CHECK((births == 0) && !possesses() && (raziel.flags == 0) && (player.invincibleTimer == 0) && (clip == STAND) && (shielded == 0));
    uncut = 1;
}

/* The bolt from his hand into the monster */
static void test_shot(void)
{
    static const int rate[] = { 4096, 2048 };
    long *command = gameTrackerX.controlCommand[0];
    int i, frames;

    for (i = 0; i < COUNT(rate); i++)
    {
        int each = 4096 / rate[i];

        stand((i == 0) ? "he holds the bolt, and throws it" : "the same at 60 frames in a second", 6, ENABLED);
        monster.position.x = 700;
        monster.position.y = 4000;
        set_matrix(&monster, 1);
        gameTrackerX.timeMult = rate[i];
        steps(3, AIM);
        steps(40, AIM | FEED);
        CHECK((births == 1) && (bolt.LinkParent == &raziel) && (bolt.ParentLinkNode == 49) && !(raziel.flags & 0x100) && !possesses());
        CHECK((clip == COIL) && (clipMode == 2) && !touches);
        CHECK((ring.instance == &bolt) && (ring.color == 0x802020) && (ring.type == 1) && (glow.instance == &bolt) && (glow.startColor == 0x2FF4040));

        command[1] = THROW | ATTACK | 0x8000;
        command[3] = 50;
        step(AIM | FEED);
        CHECK((command[1] == 0x8000) && (command[3] == 50));        /* he turns, and the game throws nothing */

        glow.startColor = 0;
        halts = 0;
        command[3] = 50;
        step(AIM);
        CHECK((raziel.flags & 0x100) && (command[3] == 0) && (halts == 1));
        CHECK((clip == CAST) && (clipMode == 1));
        steps((CAST_FRAMES * each) - 1, 0);
        CHECK(bolt.LinkParent == &raziel);
        step(0);
        CHECK((bolt.LinkParent == NULL) && (glow.startColor == 0x2FF4040) && (ring.instance == NULL));
        clip = STAND;                   /* the end of the throw (StateHandlerIdle) */
        steps((FLY_FRAMES * each) / 2, 0);
        CHECK(clip == STAND);
        CHECK((abs(bolt.position.x - 350) < 40) && (abs(bolt.position.y - 2250) < 130) && (abs(bolt.scale.x - 2048) < 150));

        frames = until_possessed(0);
        CHECK(abs(frames - ((FLY_FRAMES * each) / 2)) <= 2);
        CHECK((abs(bolt.position.x - 700) < 40) && (abs(bolt.position.y - 4000) < 240) && (bolt.scale.x < 300));
        CHECK((theCamera.focusInstance == &monster) && (clip == STASIS) && (clipMode == 2));
        CHECK((shields == 1) && (shield.instance == &raziel) && (shield.color == 0x802020));
        steps(2, 0);
        CHECK(!bolt_lives() && (births == 1) && (raziel.flags & 0x100));

        step(FEED);
        CHECK(!(raziel.flags & 0x100) && (stands == 3) && (shields == 0));
    }

    stand("a tap of Feed, and he lets go of all", 6, ENABLED);
    shoot(1);
    frames = until_possessed(0);
    CHECK((theCamera.focusInstance == &monster) && (births == 1) && (frames >= CAST_FRAMES + FLY_FRAMES - 1) && (frames <= CAST_FRAMES + FLY_FRAMES + 2));

    /* StateHandlerLookAround ends a frame after the aim, and his idle clip starts */
    stand("the end of the aim does not end the throw", 6, ENABLED);
    player.State.SectionList[0].Process = StateHandlerLookAround;
    player.returnState = StateHandlerIdle;
    shoot(3);
    step(0);
    player.State.SectionList[0].Process = StateHandlerIdle;
    clip = STAND;
    step(0);
    CHECK(clip == CAST);

    stand("he throws the force already", 6, ENABLED);
    player.State.SectionList[1].Process = StateHandlerThrow2;
    shoot(3);
    CHECK(births == 0);
    player.State.SectionList[1].Process = StateHandlerIdle;
    shoot(1);
    CHECK(births == 1);

    stand("he stops the aim with the bolt in his hand", 6, ENABLED);
    shoot(10);
    steps(2, FEED);
    CHECK(!bolt_lives() && !(raziel.flags & 0x100) && (stands == 3));
    CHECK((until_possessed(0) == 300) && (births == 1));

    stand("nobody is there", 6, ENABLED);
    monster.position.y = -1000;
    shoot(5);
    steps(CAST_FRAMES + 2, AIM);
    CHECK(bolt_lives() && (bolt.LinkParent == NULL) && !(raziel.flags & 0x100));    /* he can go on */
    CHECK((abs(bolt.xVel) < 5) && (bolt.yVel > 300) && (bolt.zVel == 0));
    player.State.SectionList[0].Process = moves;            /* a step, and he stands again */
    step(0);
    player.State.SectionList[0].Process = StateHandlerIdle;
    clip = STAND;
    step(0);
    CHECK(bolt_lives() && (clip == STAND));
    steps(40, 0);
    CHECK(!bolt_lives() && !possesses());
    monster.position.y = 1000;
    shoot(1);
    until_possessed(AIM);
    CHECK((theCamera.focusInstance == &monster) && (births == 2));

    stand("nobody is there, and a wall is near", 6, ENABLED);
    monster.position.y = -1000;
    wall = 2500;
    shoot(1);
    steps(CAST_FRAMES + 2, 0);
    CHECK(bolt_lives());

    for (i = 0; bolt_lives() && (i < 100); i++)
    {
        step(0);
    }

    CHECK((bolt.position.y > wall - 344) && (bolt.position.y < wall + (344 * 3)));     /* the wall hides its last steps */
    wall = 32767;

    stand("a wall is between them", 6, ENABLED);
    ledge = 1000;
    shoot(1);
    CHECK(until_possessed(AIM) == 300);
    scenario = "he sees over a ledge";
    ledge = 250;
    shoot(1);
    CHECK(until_possessed(AIM) < 300);

    stand("a loaded game gives the bolt's number to another thing", 6, ENABLED);
    shoot(3);
    bolt.parent = &lever;
    steps(2, AIM | FEED);
    CHECK(!(bolt.flags & 0x20) && bolt_lives() && (stands == 3));
    list.first = &raziel;
    bolt.extraData = NULL;

    stand("the game has no bolt", 6, ENABLED);
    objectAccess[19].object = NULL;
    shoot(1);
    CHECK((until_possessed(AIM) == 300) && !(raziel.flags & 0x100) && (clip == STAND));
}

/* What can happen while the bolt flies, and while he throws it */
static void test_shot_ends(void)
{
    static const char *const name[] = { "the monster dies", "the monster leaves", "the monster is not drawn", "a cutscene starts", "possession is turned off", "the bolt's room goes",
        "the realm changes" };
    int i;

    for (i = 0; i < COUNT(name) * 2; i++)
    {
        int early = i & 1;

        stand(name[i / 2], 6, ENABLED);
        shoot(1);
        steps(early ? 3 : CAST_FRAMES + 10, AIM);
        CHECK((raziel.flags & 0x100) && (monster.flags2 & 0x80) && ((bolt.LinkParent != NULL) == early));

        switch (i / 2)
        {
        case 0: monster.currentMainState = MONSTER_STATE_GENERALDEATH; break;
        case 1: raziel.next = &lever; break;
        case 2: monster.matrix = NULL; break;
        case 3: port_uncut_cutscene(1); break;
        case 4: page = 0; break;
        case 5: list.first = &raziel; bolt.extraData = NULL; break;
        case 6: monster.flags2 |= 0x4000000; break;
        }

        steps(120, 0);
        CHECK(!bolt_lives() && !possesses() && !(raziel.flags & 0x100) && (shielded == 0) && (births == 1));
        CHECK((i / 2 == 1) || !(monster.flags2 & 0x80));
        port_uncut_cutscene(0);
        page = 1;
        monster.flags2 = 0;
        monster.currentMainState = MONSTER_STATE_IDLE;
    }
}

/* INSTANCE_Deactivate: a monster far from the camera sleeps */
static void test_sleeper(void)
{
    stand("a sleeping monster", 6, ENABLED);
    monster.flags2 = 0x20000001;
    shoot(1);
    step(AIM);
    CHECK(monster.flags2 & 0x80);
    until_possessed(AIM);
    CHECK(theCamera.focusInstance == &monster);

    stand("one that sleeps and is hidden", 6, ENABLED);
    monster.flags2 = 0x20000001;
    monster.flags = 0x40000;
    shoot(1);
    CHECK(until_possessed(AIM) == 300);
    monster.flags = monster.flags2 = 0;
}

/* For the game the bolt is what he holds. Then it is the spear again. */
static void test_held(void)
{
    stand("he has a spear", 6, ENABLED);
    held = &spear;
    shoot(3);
    CHECK(holdsAgain == 0);
    until_possessed(AIM);
    CHECK(holdsAgain == 1);

    stand("he has a spear, and stops the aim", 6, ENABLED);
    held = &spear;
    shoot(3);
    step(FEED);
    CHECK(holdsAgain == 1);
}

/* His own states have clips. Nothing hurts him while he is away. */
static void test_poses(void)
{
    enum { BORED = 24, SAFE = 8192 };       /* the longest frame that the game counts */

    start("he does not get bored", 6, ENABLED);
    clip = BORED;
    step(0);
    CHECK((clip == STASIS) && (player.invincibleTimer > SAFE));
    player.invincibleTimer = 99999;
    step(0);
    CHECK(player.invincibleTimer == 99999);
    player.invincibleTimer = 0;
    step(FEED);
    step(0);
    CHECK((player.invincibleTimer == 0) && (stands == 3));
    step(0);
    CHECK(stands == 3);

    start("something else moves him", 6, ENABLED);
    player.State.SectionList[0].Process = is_hit;
    clip = BORED;
    step(0);
    CHECK((clip == BORED) && (player.invincibleTimer > SAFE));
    step(FEED);
    player.State.SectionList[0].Process = StateHandlerIdle;
    step(0);
    CHECK((stands == 0) && (clip == BORED));

    start("he still aims", 6, ENABLED);
    player.State.SectionList[0].Process = StateHandlerLookAround;
    player.returnState = StateHandlerIdle;
    clip = STAND;
    step(0);
    CHECK(clip == STASIS);
    scenario = "he aims in the water";
    player.returnState = in_the_water;
    clip = STAND;
    step(0);
    CHECK(clip == STAND);
}

/* MATH3D_LengthXYZ gives 6% less than these distances */
static void test_link(void)
{
    static const struct { const char *name; short far; int warns, breaks; } link[] =
    {
        { "near enough", 10550, 0, 0 }, { "the link gets weak", 10750, 1, 0 }, { "as far as he can go", 12650, 1, 0 }, { "the link breaks", 12900, 0, 1 }
    };
    int i;

    for (i = 0; i < COUNT(link); i++)
    {
        start(link[i].name, 6, ENABLED);
        monster.position.y = raziel.position.y + link[i].far;
        gameTrackerX.gameFramePassed = 0;
        step(0);
        CHECK(dust == 0);               /* one in 1/30 s, also at 60 frames in a second */
        gameTrackerX.gameFramePassed = 1;
        steps(3, 0);
        CHECK((dust == (link[i].warns ? 3 : 0)) && (possesses() == !link[i].breaks) && (shields == !link[i].breaks));
    }
}

int main(void)
{
    test_directions();
    test_cutscene();
    test_aim();
    test_without_uncut();
    test_shot();
    test_shot_ends();
    test_sleeper();
    test_held();
    test_poses();
    test_link();
    test_lever();
    test_leaving();
    test_hands();
    test_other_switches();
    test_awake();
    test_camera();
    test_body();
    test_pause();
    test_other_game();
    puts("PASS possession");

    return 0;
}

/* --- the rest of the game --- */

int port_has_flag(const char *name)
{
    return uncut && (strcmp(name, "-uncut") == 0);
}

void port_cut_content_frame(void)
{
}

int port_cut_possession_on(void)
{
    return page;
}

/* a wall between them, up to this height over their hips */
int port_uncut_turel_line(Level *level, Position *from, Position *to, int type)
{
    (void)level;
    CHECK(type == 1);

    return (from->z < raziel.position.z + 300 + ledge) || (to->z < monster.position.z + 300 + ledge);
}

Level *STREAM_GetLevelWithID(long id)
{
    (void)id;

    return NULL;
}

Instance *INSTANCE_BirthObject(Instance *parent, Object *born, int modelNum)
{
    CHECK((parent == &raziel) && (born == &boltObject) && (modelNum == 0));
    memset(&bolt, 0, sizeof(bolt));
    memset(&boltData, 0, sizeof(boltData));
    bolt.object = born;
    bolt.data = &boltProperties;
    bolt.extraData = &boltData;
    bolt.introUniqueID = 8000 + births++;
    bolt.scale.x = bolt.scale.y = bolt.scale.z = 4096;
    bolt.parent = parent;
    touches = 1;
    bolt.next = list.first;
    list.first = &bolt;

    return &bolt;
}

void INSTANCE_LinkToParent(Instance *instance, Instance *parent, int node)
{
    instance->LinkParent = parent;
    instance->ParentLinkNode = node;
}

void INSTANCE_UnlinkFromParent(Instance *instance)
{
    instance->LinkParent = NULL;
}

void INSTANCE_KillInstance(Instance *instance)
{
    CHECK(instance == &bolt);
    instance->flags |= 0x20;
}

void G2EulerAngles_FromMatrix(G2EulerAngles *euler, G2Matrix *source, long orderEnum)
{
    (void)source;
    (void)orderEnum;
    memset(euler, 0, sizeof(*euler));
}

Instance *razGetHeldItem(void)
{
    return held;
}

void PHYSICS_CheckLineInWorld(Instance *instance, PCollideInfo *line)
{
    CHECK((instance == &raziel) && (line->newPoint->vy > line->oldPoint->vy));
    line->newPoint->vy = (line->newPoint->vy > wall) ? wall : line->newPoint->vy;
}

void COLLIDE_SegmentCollisionOff(Instance *instance, int segment)
{
    CHECK((instance == &bolt) && (segment < boltModel.numSegments));
    touches &= (segment != 0);      /* its one sphere */
}

void PhysicsMove(Instance *instance, Position *position, long time)
{
    position->x += (instance->xVel * time) / 4096;
    position->y += (instance->yVel * time) / 4096;
    position->z += (instance->zVel * time) / 4096;
}

void PhysicsSetVelFromZRot(Instance *instance, short angle, long magnitude)
{
    instance->xVel = (rsin(angle) * magnitude) / 4096;
    instance->yVel = -(rcos(angle) * magnitude) / 4096;
}

FXForceFieldEffect *FX_StartFField(Instance *instance, int size, Position *offset, int size_diff, int size_change, int deg_change, long color)
{
    FXForceFieldEffect *field = (instance == &raziel) ? &shield : &ring;

    (void)offset;
    (void)size_change;
    (void)deg_change;
    CHECK(size > size_diff);
    shields += (instance == &raziel);
    shielded += (instance == &raziel);
    field->instance = instance;
    field->color = color;
    field->type = 0;

    return field;
}

void FX_EndFField(Instance *instance)
{
    shields -= (instance == &raziel);
}

void FX_EndInstanceEffects(Instance *instance)
{
    CHECK(instance == &bolt);
    ring.instance = NULL;
    glow.instance = NULL;
}

FXParticle *FX_StartGenericParticle(Instance *instance, int num, int segOverride, int lifeOverride, int InitFlag)
{
    CHECK((num == 0) && (segOverride == 0) && (lifeOverride == 0) && (InitFlag == 0));
    glow.instance = instance;
    glow.startColor = 0x2505050;

    return &glow;
}

void FX_MakeSoulDust(Instance *instance, short segment)
{
    CHECK((instance == &monster) && (segment == 1));
    dust++;
}

/* his states are names here */
void StateHandlerIdle(CharacterState *In, int CurrentSection, intptr_t Data) { (void)In; (void)CurrentSection; (void)Data; CHECK(!"called"); }
void StateHandlerLookAround(CharacterState *In, int CurrentSection, intptr_t Data) { (void)In; (void)CurrentSection; (void)Data; CHECK(!"called"); }

void StateHandlerThrow2(CharacterState *In, int CurrentSection, intptr_t Data) { (void)In; (void)CurrentSection; (void)Data; CHECK(!"called"); }

void StateInitIdle(CharacterState *In, int CurrentSection, intptr_t Ptr)
{
    CHECK((In == &player.State) && (CurrentSection == stands % 3) && (Ptr == 0));
    stands++;
    clip = STAND;
}

int G2EmulationQueryAnimation(CharacterState *In, int CurrentSection)
{
    CHECK((In == &player.State) && (CurrentSection == 0));

    return clip;
}

void G2EmulationSwitchAnimationCharacter(CharacterState *In, int NewAnim, int NewFrame, int Frames, int Mode)
{
    (void)Frames;
    CHECK((In == &player.State) && (NewFrame == 0));
    clip = NewAnim;
    clipMode = Mode;
}

intptr_t SetObjectThrowData(void *target, SVector *angularVel, unsigned short type, unsigned short spinType, unsigned short speed, short gravity, short zVel, short initialXRot)
{
    static evObjectThrowData data;

    CHECK((angularVel == NULL) && (spinType == THROW_SPIN_TYPE_NONE) && (gravity == 0));
    data.type = type;
    data.spinType = spinType;
    data.speed = speed;
    data.zVel = zVel;
    data.initialXRot = initialXRot;

    if (type == THROW_TYPE_TARGET)
    {
        data.data.target = target;
    }
    else
    {
        data.data.position = *(Position *)target;
    }

    return (intptr_t)&data;
}

intptr_t SetObjectBirthProjectileData(Instance *instance, int joint, int type)
{
    static evObjectBirthProjectileData data;

    CHECK((instance == &raziel) && (joint == 49) && (type == 2));

    return (intptr_t)&data;
}

void port_qol_reaver_projectile_light(Instance *instance)
{
    (void)instance;
}

unsigned long INSTANCE_Query(Instance *instance, int query)
{
    return (instance == &lever) ? PhysicalObjectQuery(instance, query) : 0;
}

void INSTANCE_Post(Instance *instance, int id, intptr_t data)
{
    if ((instance == &lever) || (instance == &bolt))
    {
        PhysicalObjectPost(instance, id, data);
    }

    holdsAgain += (instance == &raziel) && (id == 0x100012) && (data == (intptr_t)&spear);

    halts += (instance == &raziel) && (id == 0) && (data >= 4);
    swings += (instance == &monster) && (id == (int)0x80000000);

    message = (instance == &monster) ? id : message;

    if (id == 0x4000E)
    {
        MonsterVars *mv = instance->extraData;

        controlled = (instance == &monster) ? data : controlled;
        mv->mvFlags = (data != 0) ? (mv->mvFlags | 0x4) : (mv->mvFlags & ~0x4);
    }

    if ((instance == &monster) && ((id & 0x10000000) != 0))
    {
        walks++;
        direction = (short)data;

        if (!stuck)
        {
            monster.position.x += (short)lround(sin(data * 3.14159265 / 2048) * stepSize);
            monster.position.y -= (short)lround(cos(data * 3.14159265 / 2048) * stepSize);
        }
    }
}

void MON_PlayAnim(Instance *instance, enum MonsterAnim animtype, int mode)
{
    CHECK((instance == &monster) && (animtype == MONSTER_ANIM_FLIPSWITCH) && (mode == 1));
    clips++;
    clipLeft = CLIP;
    vars.mvFlags |= ANIM_RUNS;
}

void MON_SwitchState(Instance *instance, enum MonsterState state)
{
    CHECK((instance == &monster) && (state == MONSTER_STATE_IDLE));
    idles++;
}

Instance *INSTANCE_Find(long introUniqueID)
{
    Instance *i;

    for (i = list.first; (i != NULL) && (i->introUniqueID != introUniqueID); i = i->next)
    {
    }

    return i;
}

void CAMERA_SetInstanceFocus(Camera *camera, Instance *instance)
{
    camera->focusInstance = instance;
}

short MON_FacingOffset(Instance *instance, Instance *target)
{
    (void)instance;
    (void)target;

    return 0;
}

void STREAM_SetInstancePosition(Instance *instance, evPositionData *data)
{
    instance->position.x = data->x;
    instance->position.y = data->y;
    instance->position.z = data->z;
}

int STREAM_IsMorphInProgress(void)
{
    return 0;
}

void G2EmulationInstanceSetAnimation(Instance *instance, int section, int id, int from, int frames)
{
    (void)instance;
    (void)section;
    (void)from;
    (void)frames;
    CHECK(id < ANIMS);
    playing = id;
    left = PULL;
    played[id]++;
}

void G2EmulationInstanceSetMode(Instance *instance, int section, int mode)
{
    (void)instance;
    (void)section;
    CHECK(mode == 1);
}

void G2EmulationInstancePlayAnimation(Instance *instance)
{
    if ((playing >= 0) && (--left == 0))
    {
        playing = -1;
        PhysobAnimCallback(&instance->anim, 0, G2ANIM_MSG_DONE, 0, 0, instance);
    }
}

void G2AnimSection_SetPaused(G2AnimSection *section)
{
    (void)section;
}
