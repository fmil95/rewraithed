/*
 * -uncut: Raziel's possession ability, cut from the game.
 *
 *  - Raziel aims (L2 + R2, or the mouse's aim button), holds Feed, and lets go.
 *    The bolt (uncut_possession_bolt.c) possesses the monster nearest the
 *    middle of the view.
 *  - His body stands in a shield, and nothing hurts it.
 *  - The camera follows the monster, and the pad moves it and makes it fight.
 *    Of Raziel's own controls only Start and Select stay.
 *  - Attack by a switch (a valve, a lever) works it, as Raziel does. A monster
 *    that has the clip goes to arm's length of the switch and turns to it
 *    first. It hears nothing until the clip's end.
 *  - Feed again, or the monster's death, gives Raziel back his body. So does
 *    turning possession off on the debug menu's Cut Content page.
 *  - Far from his body soul energy leaves the monster, and then the link breaks.
 *  - A cutscene (Raziel puppeted by a level script) gives Raziel back his body
 *    before it starts. None can be possessed until it ends.
 *  - A cutscene that the possessed monster set off (the city9 valve's) was
 *    written for Raziel doing it. It leaves him where he would have stood, so
 *    he is put back where he was.
 *
 * The monster is "controlled", as level scripts make monsters (message 0x4000E),
 * and its AI stands aside. Each frame the pad becomes the messages of the
 * February 1999 prototype's MON_PossessedMessageHandler, posted to it. That
 * function (decompiled by AesirHod, 95% matching) is adapted here to the July
 * structures. It moves and fights with the monster's own speeds and attacks.
 *
 * Called from GAMEPAD_Process (GAMEPAD.c), RazielPost (RAZIEL.c),
 * MON_IdleMessageHandler (MONMSG.c), MON_Attack, MON_Projectile, MON_Surprised
 * and MON_Notice (MONSTER.c) (fixups).
 */
#include "uncut_possession.h"
#include "uncut_turel.h"
#include "common.h"
#include "Game/INSTANCE.h"
#include "Game/CAMERA.h"
#include "Game/FX.h"
#include "Game/MATH3D.h"
#include "Game/MONSTER/MONLIB.h"
#include "Game/PHYSOBS.h"
#include "Game/MONSTER/MISSILE.h"
#include "Game/STREAM.h"

#include <stdio.h>
#include <stdlib.h>

extern GameTracker gameTrackerX;
extern MainTracker mainTrackerX;

int port_has_flag(const char *name);  /* pc_main.c */
void port_cut_content_frame(void);    /* uncut_content.c */
int port_cut_possession_on(void);
int ratan2(int y, int x);
int rsin(int a);
int rcos(int a);

/* more game commands (uncut_possession.h) */
#define CMD_DIRECTIONS  0x000F
#define CMD_STEALTH     0x0200  /* R1 */
#define CMD_KEEP        0xC000  /* Start, Select: the pause and glyph menus */

#define MAGIC_MONSTER   0xACE00065

/* how far, and how far off the middle of the view, a monster can be */
#define POSSESS_RANGE   8000
#define POSSESS_ANGLE   640
#define HEAD            600     /* over the feet: a ledge between them hides no one */

/* how far from his body he can go, and from where on it shows */
#define LINK_RANGE      12000
#define LINK_WARNING    10000

/* a switch is worked from where Raziel would stand (its own engage
 * distance and height band, PhysObSwitchProperties), loosened for bodies
 * bigger than his; and in front of the monster */
#define SWITCH_EXTRA_XY 400
#define SWITCH_EXTRA_Z  256
#define SWITCH_ANGLE    1024

/* switch classes (PhysObSwitchProperties) */
#define SWITCH_HOLD     6   /* a lever held down while Attack is */
#define SWITCH_SIDED    9   /* worked from either side */

/* a switch's status (SwitchPhysOb, PHYSOBS.c) */
#define SWITCH_ON       0x1
#define SWITCH_PULLED   0x4 /* until the end of the pull */

enum { NOTHING, GOES, STOPS, TURNS, PULLS };

#define ARM             390     /* from the Turelim to a lever that his hands meet */
#define ARM_SLACK       60
#define WAY_TIME        (150 * 4096)    /* 5 s of timeMult: then something is in his way */

#define TURNING         0x10000000  /* mv->auxFlags: a controlled monster turns to destination.z (MON_Idle) */
#define CONTROLLED      0x4         /* mv->mvFlags (message 0x4000E) */
#define ANIM_RUNS       0x4000000   /* mv->mvFlags, until the end of a clip (MON_AnimCallback) */

static long possessed;      /* the monster's introUniqueID, or 0 */
static long heldSwitch;     /* the UniqueID of a lever that has to go back, or 0 */
static int pullSeen;        /* the scripts had a frame with its pull at the end */
static int handsAt;         /* what the monster does at a switch */
static long handsSwitch;    /* its UniqueID */
static int way;             /* 1: he walks to it, -1: away from it */
static long wayTime;
static int inCutscene;

/* where Raziel stood when a cutscene took over during possession, and for
 * how many more frames he is put back there once it ends */
static Position razielStood;
static Rotation razielFacing;
static int putBack;
static int putBackFrames;
static int wasMoving;

/* --- the February monster side --------------------------------------------- */

void MON_PossessedMessageHandler(Instance *instance, Message *message)
{
    /* MON_ChooseAttack reads the target's flags when an attack's height
     * does not match; a controlled monster has none: "height does not
     * matter" (mirFlags 8) */
    static MonsterIR noTarget;
    MonsterVars *mv;
    long id;
    int state;
    short target;
    int nochange;
    short speed;

    mv = (MonsterVars *)instance->extraData;
    id = message->ID;
    state = (int)instance->currentMainState;

    if (id == 0)
    {
        if ((state == MONSTER_STATE_WANDER) || (state == MONSTER_STATE_PURSUE))
        {
            MON_SwitchState(instance, MONSTER_STATE_IDLE);
        }

        return;
    }

    if (mv->mode == 0x80000)
    {
        return;
    }

    /* (February: 0x2000000 and 0x2000008 started MONSTER_STATE_DO, a state
     * the July build no longer has) */

    if (id < 0)
    {
        switch ((unsigned long)id)
        {
        case 0x80000000:
            noTarget.mirFlags = 0x8;
            mv->attackType = MON_ChooseAttack(instance, &noTarget);

            if (mv->attackType != NULL)
            {
                MON_SwitchState(instance, MONSTER_STATE_ATTACK);
            }

            break;
        case 0x80000020:
            if ((signed char)mv->subAttr->combatAttributes->missileAttack != -1)
            {
                MON_SwitchState(instance, MONSTER_STATE_PROJECTILE);
            }

            break;
        }
    }

    if (!(id & 0x10000000))
    {
        return;
    }

    target = (short)message->Data;
    nochange = 0;

    if (target != instance->rotation.z)
    {
        int diff = (target - instance->rotation.z) & 0xFFF;

        if (diff >= 0x801)
        {
            diff -= 0x1000;
        }

        speed = 0;

        switch (state)
        {
        case MONSTER_STATE_WANDER:
            speed = mv->subAttr->speedWalkTurn;
            break;
        case MONSTER_STATE_PURSUE:
            speed = mv->subAttr->speedRunTurn;
            break;
        case MONSTER_STATE_IDLE:
            speed = mv->subAttr->speedPivotTurn;

            /* a sharp turn pivots in place first */
            if (abs(diff) >= 0x201)
            {
                nochange = 1;
            }

            break;
        }

        /* (the February step was per frame at 30 FPS) */
        AngleMoveToward(&instance->rotation.z, target, (short)((speed * gameTrackerX.timeMult) / 4096));
    }

    if (nochange)
    {
        return;
    }

    if (id & 0x1000)
    {
        /* walking: from running or standing */
        if ((state == MONSTER_STATE_PURSUE) || (state == MONSTER_STATE_IDLE))
        {
            MON_SwitchState(instance, MONSTER_STATE_WANDER);
        }

        return;
    }

    /* running: from standing or walking */
    if ((state == MONSTER_STATE_IDLE) || (state == MONSTER_STATE_WANDER))
    {
        MON_SwitchState(instance, MONSTER_STATE_PURSUE);
    }
}

/* MON_Attack (fixup): the possessed monster swings where it faces, not at
 * its enemy (Raziel, standing there) */
int port_uncut_is_possessed(Instance *instance)
{
    return (possessed != 0) && (instance->introUniqueID == possessed);
}

/* MON_Projectile (fixup): the possessed monster fires straight ahead, at
 * chest height, not at its enemy */
void port_uncut_fire_missile(Instance *instance, MonsterMissile *missileDef)
{
    static Position ahead;
    int yaw = instance->rotation.z & 0xFFF;

    ahead.x = instance->position.x + (short)((rsin(yaw) * 4000) >> 12);
    ahead.y = instance->position.y - (short)((rcos(yaw) * 4000) >> 12);
    ahead.z = instance->position.z + 300;

    MISSILE_Fire(instance, missileDef, &ahead, THROW_TYPE_POSITION);
}

/* MON_IdleMessageHandler (fixup), which the idle, walking and running
 * states call: 1 when the message was the possessed monster's command */
int port_uncut_monster_message(Instance *instance, Message *message)
{
    if (!port_uncut_is_possessed(instance))
    {
        return 0;
    }

    if ((message->ID == 0) || (message->ID & 0xF2000000))
    {
        MON_PossessedMessageHandler(instance, message);
        return 1;
    }

    return 0;
}

/* --- the player side ------------------------------------------------------------ */

static int is_monster(Instance *instance)
{
    MonsterAttributes *attributes = (MonsterAttributes *)instance->data;

    return (instance != gameTrackerX.playerInstance) && (attributes != NULL) &&
        (attributes->magicnum == MAGIC_MONSTER) && (instance->extraData != NULL);
}

/* dead, or not in this realm (a sluagh in the material one: hidden, out of
 * the game until the realm changes) */
static int is_dead(Instance *instance)
{
    /* one that only sleeps far from the camera has 0x20000000 too, and its own
     * in 0x40000 (INSTANCE_Deactivate) */
    int hidden = (instance->flags2 & 0x1) ? (instance->flags & 0x40000) : (instance->flags2 & 0x20000000);

    if ((hidden != 0) || (instance->flags & 0x800) || (instance->flags2 & 0x4000000))
    {
        return 1;
    }

    switch (instance->currentMainState)
    {
    case MONSTER_STATE_IMPALEDEATH:
    case MONSTER_STATE_GENERALDEATH:
    case MONSTER_STATE_DEAD:
    case MONSTER_STATE_TERRAINIMPALEDEATH:
        return 1;
    }

    return 0;
}

Instance *port_uncut_living_monster(long id)
{
    Instance *instance = INSTANCE_Find(id);

    return ((instance != NULL) && is_monster(instance) && !is_dead(instance)) ? instance : NULL;
}

static long distance_to(Instance *instance)
{
    Position *body = &gameTrackerX.playerInstance->position;

    return MATH3D_LengthXYZ(instance->position.x - body->x, instance->position.y - body->y, instance->position.z - body->z);
}

/* no wall between the bodies: the bolt does not stop at one */
static int in_sight(Instance *instance)
{
    Instance *raziel = gameTrackerX.playerInstance;
    Position from = raziel->position;
    Position to = instance->position;

    from.z += HEAD;
    to.z += HEAD;

    return !port_uncut_turel_line(STREAM_GetLevelWithID(raziel->currentStreamUnitID), &from, &to, 1);
}

/* the monster nearest the middle of the view, within range */
Instance *port_uncut_aimed_monster(void)
{
    Instance *raziel = gameTrackerX.playerInstance;
    Position *eye = &theCamera.core.position;
    short view = MATH3D_AngleFromPosToPos(eye, &raziel->position);
    Instance *best = NULL;
    long bestScore = 0x7FFFFFFF;
    Instance *i;

    for (i = gameTrackerX.instanceList->first; i != NULL; i = i->next)
    {
        long distance;
        int off;

        if (!is_monster(i) || is_dead(i))
        {
            continue;
        }

        distance = distance_to(i);
        off = abs(AngleDiff(view, MATH3D_AngleFromPosToPos(eye, &i->position)));

        if ((distance > POSSESS_RANGE) || (off > POSSESS_ANGLE) || !in_sight(i))
        {
            continue;
        }

        if (off * 8 + distance < bestScore)
        {
            bestScore = off * 8 + distance;
            best = i;
        }
    }

    return best;
}

int port_uncut_raziel_away(void)
{
    return possessed != 0;
}

void port_uncut_possess(Instance *monster)
{
    static Position middle = { 0, 0, 0x100 };

    possessed = monster->introUniqueID;
    wasMoving = 0;
    handsAt = NOTHING;

    /* controlled, as a level script would make it: its AI stands aside */
    INSTANCE_Post(monster, 0x4000E, 1);
    CAMERA_SetInstanceFocus(&theCamera, monster);

    FX_StartFField(gameTrackerX.playerInstance, 0x160, &middle, 0x80, 0x20, 0x40, SOUL_BLUE);

    printf("[rewraithed] -uncut: Raziel possesses %s\n", monster->introName);
}

/* Raziel is in his body again, or loses the bolt */
static void release(void)
{
    Instance *monster;

    port_uncut_bolt_drop();

    if (possessed == 0)
    {
        return;
    }

    monster = INSTANCE_Find(possessed);     /* also one that only left the game for a time (is_dead) */

    if ((monster != NULL) && is_monster(monster))
    {
        ((MonsterVars *)monster->extraData)->auxFlags &= ~TURNING;
        monster->flags2 &= ~STAYS_AWAKE;

        if (!is_dead(monster))
        {
            INSTANCE_Post(monster, 0, 0);
            INSTANCE_Post(monster, 0x4000E, 0);
        }
    }

    possessed = 0;

    gameTrackerX.playerInstance->flags &= ~0x100;
    FX_EndFField(gameTrackerX.playerInstance);
    CAMERA_SetInstanceFocus(&theCamera, gameTrackerX.playerInstance);

    printf("[rewraithed] -uncut: Raziel is himself again\n");
}

/* --- switches -------------------------------------------------------------------- */

/* how far a target is off the monster's facing, -2048..2047
 * (MON_FacingOffset gives 0..4095) */
static int facing_off(Instance *monster, Instance *target)
{
    int off = MON_FacingOffset(monster, target) & 0xFFF;

    return (off >= 2048) ? off - 4096 : off;
}

/* a switch within reach, in front of the possessed monster: as Raziel's
 * senses find one (SENSES.c), a physical object (0x20) able to be switched
 * (0x40) */
static Instance *switch_in_reach(Instance *monster)
{
    Instance *best = NULL;
    long bestDistance = 0x7FFFFFFF;
    Instance *i;

    for (i = gameTrackerX.instanceList->first; i != NULL; i = i->next)
    {
        PhysObSwitchProperties *prop;
        long xy;
        long z;

        if ((i == monster) || (i == gameTrackerX.playerInstance) || (i->flags & 0x800) ||
            !(INSTANCE_Query(i, queryWhatAmI) & 0x20) || !(INSTANCE_Query(i, queryPhysicalAbility) & 0x40))
        {
            continue;
        }

        prop = (PhysObSwitchProperties *)INSTANCE_Query(i, queryPhysicalSwitchProperties);

        if (prop == NULL)
        {
            continue;
        }

        xy = MATH3D_LengthXYZ(i->position.x - monster->position.x, i->position.y - monster->position.y, 0);
        z = i->position.z - monster->position.z;

        if ((xy > prop->engageXYDistance + SWITCH_EXTRA_XY) ||
            (z < (signed char)prop->engageZMinDelta - SWITCH_EXTRA_Z) || (z > (signed char)prop->engageZMaxDelta + SWITCH_EXTRA_Z) ||
            (abs(facing_off(monster, i)) > SWITCH_ANGLE))
        {
            continue;
        }

        if (xy < bestDistance)
        {
            bestDistance = xy;
            best = i;
        }
    }

    return best;
}

/* A held lever goes back when its pull has ended and Attack is let go of, as
 * Raziel's does (StateHandlerPullSwitch). The level's scripts see a pull only
 * at its end, so they get one frame first. */
static void put_lever_back(int held)
{
    Instance *lever = (heldSwitch != 0) ? INSTANCE_Find(heldSwitch) : NULL;
    long status = (lever != NULL) ? INSTANCE_Query(lever, queryPhysicalStatus) : 0;

    if (status & SWITCH_PULLED)
    {
        return;
    }

    if ((status & SWITCH_ON) && (held || !pullSeen))
    {
        pullSeen = 1;
        return;
    }

    if (status & SWITCH_ON)
    {
        INSTANCE_Post(lever, 0x800020, 0);
    }

    heldSwitch = 0;
}

/* walking (controlled) heads for mv->destination: just ahead */
static void send_monster(Instance *monster, short yaw, int walk)
{
    MonsterVars *mv = (MonsterVars *)monster->extraData;

    mv->destination.x = monster->position.x + (short)((rsin(yaw) * 1500) >> 12);
    mv->destination.y = monster->position.y - (short)((rcos(yaw) * 1500) >> 12);
    mv->destination.z = monster->position.z;

    INSTANCE_Post(monster, 0x10000000 | (walk ? 0x1000 : 0), yaw);
}

/* the switch works as when Raziel pulls it (StateHandlerPullSwitch): it
 * plays its own animation and changes state, which the level's scripts
 * follow. Raziel's own pulling animation is for his body only. */
static void pull_switch(Instance *monster, Instance *sw)
{
    long switchClass = INSTANCE_Query(sw, queryPhysicalClass);

    if (switchClass == SWITCH_SIDED)
    {
        /* which side it is worked from */
        long status = INSTANCE_Query(sw, queryPhysicalStatus);
        short offset = MON_FacingOffset(monster, sw) & 0xFFF;

        if (offset > 2048)
        {
            offset |= 0xF000;
        }

        if (((offset + 1024) < 0) || ((offset + 1024) > 2048))
        {
            status |= 0x1;
        }
        else
        {
            status &= ~0x1;
        }

        INSTANCE_Post(sw, 0x80002A, status);
    }

    INSTANCE_Post(sw, 0x800020, 0);

    if (switchClass == SWITCH_HOLD)
    {
        heldSwitch = sw->introUniqueID;
        pullSeen = 0;
    }

    printf("[rewraithed] -uncut: %s works a switch (class %ld)\n", monster->introName, switchClass);
}

/* Attack by a switch: 1, or 0 for no switch in reach */
static int work_switch(Instance *monster)
{
    Instance *sw = switch_in_reach(monster);

    if ((sw == NULL) || (heldSwitch != 0))      /* or still at a lever */
    {
        return sw != NULL;
    }

    if ((signed char)((MonsterVars *)monster->extraData)->subAttr->animList[MONSTER_ANIM_FLIPSWITCH] == -1)
    {
        pull_switch(monster, sw);
    }
    else
    {
        handsAt = GOES;
        handsSwitch = sw->introUniqueID;
        wayTime = 0;
    }

    return 1;
}

/* The monster goes to where its hands meet the switch, stands and turns to it.
 * Then its hands move as it works. 1 until it is done. A hit ends it too. */
static int hands_at_switch(Instance *monster)
{
    MonsterVars *mv = (MonsterVars *)monster->extraData;
    Instance *sw = (handsAt != NOTHING) ? INSTANCE_Find(handsSwitch) : NULL;
    int state = monster->currentMainState;

    if ((sw == NULL) || ((state != MONSTER_STATE_IDLE) &&
        ((handsAt > STOPS) || ((state != MONSTER_STATE_WANDER) && (state != MONSTER_STATE_PURSUE)))))
    {
        mv->auxFlags &= (handsAt == TURNS) ? ~TURNING : -1;
        handsAt = NOTHING;
    }
    else if (handsAt == GOES)
    {
        long gap = MATH3D_LengthXYZ(sw->position.x - monster->position.x, sw->position.y - monster->position.y, 0) - ARM;

        if (wayTime == 0)
        {
            way = (abs(gap) <= ARM_SLACK) ? 0 : (gap > 0) ? 1 : -1;
        }

        if ((way * gap > 0) && (wayTime < WAY_TIME))
        {
            wayTime += gameTrackerX.timeMult;
            send_monster(monster, MATH3D_AngleFromPosToPos((way > 0) ? &monster->position : &sw->position,
                (way > 0) ? &sw->position : &monster->position), 1);
        }
        else
        {
            INSTANCE_Post(monster, 0, 0);
            wasMoving = 0;
            handsAt = STOPS;
        }
    }
    else if ((handsAt == STOPS) && (state == MONSTER_STATE_IDLE))
    {
        mv->destination.z = MATH3D_AngleFromPosToPos(&monster->position, &sw->position) & 0xFFF;
        mv->auxFlags |= TURNING;
        handsAt = TURNS;
    }
    else if ((handsAt == TURNS) && !(mv->auxFlags & TURNING))
    {
        pull_switch(monster, sw);
        MON_PlayAnim(monster, MONSTER_ANIM_FLIPSWITCH, 1);
        handsAt = PULLS;
    }
    else if ((handsAt == PULLS) && !(mv->mvFlags & ANIM_RUNS))
    {
        MON_SwitchState(monster, MONSTER_STATE_IDLE);
        handsAt = NOTHING;
    }

    return handsAt != NOTHING;
}

/* the direction pushed, as a world angle (Raziel's own ProcessMovement) */
static int pushed_direction(long *command, short *yaw)
{
    long x = command[3];
    long y = command[4];

    if ((x == 0) && (y == 0))
    {
        if (!(command[0] & CMD_DIRECTIONS))
        {
            return 0;
        }

        x = (command[0] & 0x4) ? -128 : ((command[0] & 0x8) ? 128 : 0);
        y = (command[0] & 0x1) ? -128 : ((command[0] & 0x2) ? 128 : 0);
    }

    *yaw = (short)((((1024 - ratan2((y * 4096) / 96, (x * 4096) / 96)) & 0xFFF) + theCamera.lagZ) & 0xFFF);

    return 1;
}

/* RazielPost (fixup): message 0x4000E, Raziel puppeted for a cutscene
 * (on != 0) or given back to the player */
static void put_raziel_back(void)
{
    Instance *raziel = gameTrackerX.playerInstance;
    evPositionData where;

    if (raziel == NULL)
    {
        return;
    }

    where.x = razielStood.x;
    where.y = razielStood.y;
    where.z = razielStood.z;

    STREAM_SetInstancePosition(raziel, &where);
    raziel->oldPos = raziel->position;
    raziel->rotation = razielFacing;
}

void port_uncut_cutscene(int on)
{
    inCutscene = on;

    if (on)
    {
        if (possessed != 0)
        {
            razielStood = gameTrackerX.playerInstance->position;
            razielFacing = gameTrackerX.playerInstance->rotation;
            putBack = 1;
        }

        release();
    }
    else if (putBack)
    {
        putBack = 0;
        put_raziel_back();

        /* and again in case the script moves him once it has let go */
        putBackFrames = 2;
    }
}

/* Raziel stands still (flag 0x100, which the end of a pause clears). The camera
 * gets no presses and no stick to act on either. The buttons held stay as they are: the game
 * finds presses by comparing them frame to frame. */
static void no_controls(long *command)
{
    gameTrackerX.playerInstance->flags |= 0x100;

    command[1] &= CMD_KEEP;
    command[2] &= CMD_KEEP;
    command[3] = 0;
    command[4] = 0;
}

/* GAMEPAD_Process (fixup), once the pad has been read. Presses are found
 * here from the buttons held, as the game's own "pressed" commands are
 * changed below for Raziel. */
void port_uncut_frame(GameTracker *gameTracker)
{
    static long previousHeld;
    static int told;
    long *command = gameTracker->controlCommand[0];
    long held = command[0];
    long pressed = held & ~previousHeld;
    Instance *monster;
    long far;
    short yaw;

    previousHeld = held;

    if (!port_has_flag("-uncut"))
    {
        return;
    }

    if (!told)
    {
        told = 1;
        printf("[rewraithed] -uncut: possession (aim, then Feed)\n");
    }

    port_cut_content_frame();

    if ((mainTrackerX.mainState != 1) || (gameTracker->playerInstance == NULL))
    {
        return;
    }

    if ((putBackFrames > 0) && !inCutscene)
    {
        put_raziel_back();
        putBackFrames--;
    }

    if (gameTracker->gameMode != 0)
    {
        return;
    }

    if (!(gameTracker->streamFlags & 0x100000))     /* the glyph menu stops the scripts */
    {
        put_lever_back((possessed != 0) && (held & CMD_ATTACK));
    }

    if (inCutscene)
    {
        return;
    }

    /* turned off on the debug menu's Cut Content page */
    if (!port_cut_possession_on())
    {
        release();
        return;
    }

    if (possessed == 0)
    {
        switch (port_uncut_bolt_frame(held, pressed))
        {
        case BOLT_HELD:
            /* he still aims, but Triangle would throw the bolt as the force */
            command[1] &= ~(CMD_FEED | CMD_ATTACK | CMD_TELEKINESIS);
            break;
        case BOLT_THROWN:
        case BOLT_FLIES:
            INSTANCE_Post(gameTracker->playerInstance, 0, 4);
            no_controls(command);
            break;
        }

        return;
    }

    monster = port_uncut_living_monster(possessed);
    far = (monster != NULL) ? distance_to(monster) : 0;

    /* a loaded game can have a monster with the same number */
    if ((monster == NULL) || !(((MonsterVars *)monster->extraData)->mvFlags & CONTROLLED) || (far > LINK_RANGE) || (pressed & CMD_FEED))
    {
        release();
        command[1] &= ~CMD_FEED;
        return;
    }

    if ((far > LINK_WARNING) && (gameTracker->gameFramePassed != 0) && (monster->matrix != NULL))
    {
        FX_MakeSoulDust(monster, 1);
    }

    monster->flags2 |= STAYS_AWAKE;         /* a script's camera can be far from him */

    /* Without his controls he does not hear that nothing is pushed, and runs
     * on. The 4 is for StateHandlerMove, which waits while a key is held. */
    INSTANCE_Post(gameTracker->playerInstance, 0, 4);

    /* a script's camera ends on Raziel (CAMERA_RestoreMode) */
    if ((theCamera.mode != 5) && (theCamera.focusInstance == gameTracker->playerInstance))
    {
        CAMERA_SetInstanceFocus(&theCamera, monster);
    }

    if (hands_at_switch(monster))
    {
        pressed = 0;
    }
    else if (pushed_direction(command, &yaw))
    {
        send_monster(monster, yaw, (held & CMD_STEALTH) != 0);
        wasMoving = 1;
    }
    else if (wasMoving)
    {
        INSTANCE_Post(monster, 0, 0);
        wasMoving = 0;
    }

    /* Attack by a switch works it; anywhere else, attacks */
    if ((pressed & CMD_ATTACK) && !work_switch(monster))
    {
        INSTANCE_Post(monster, (int)0x80000000, 0);
    }

    if (pressed & CMD_TELEKINESIS)
    {
        INSTANCE_Post(monster, (int)0x80000020, 0);
    }

    no_controls(command);
}
