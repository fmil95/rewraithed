/*
 * -uncut: the bolt of soul energy with which Raziel possesses a monster.
 *
 * Feed, held while Raziel aims, puts the bolt in his hand. Without the aim it
 * goes out. When Feed is let go of, he throws it. It needs about a second to
 * the monster in the middle of the view, however far that is, and shrinks into
 * it. With no monster there it flies straight on and does nothing.
 *
 * The bolt is projectile 2 of the game's force object, which the release does
 * not use. April's StateHandlerSoulSuck throws it. It has no weapon.
 *
 * Sets Raziel's clips for the throw and for his empty body, and keeps his
 * health while he is out of it.
 *
 * Called from uncut_possession.c, and from ProcessHealth (HEALTH.c, fixup).
 */
#include "uncut_possession.h"
#include "uncut_force.h"
#include "Game/CAMERA.h"
#include "Game/COLLIDE.h"
#include "Game/FX.h"
#include "Game/GAMELOOP.h"
#include "Game/INSTANCE.h"
#include "Game/MATH3D.h"
#include "Game/PHYSOBS.h"
#include "Game/PHYSICS.h"
#include "Game/STATE.h"
#include "Game/RAZIEL/ATTACK.h"
#include "Game/RAZIEL/RAZIEL.h"
#include "Game/RAZIEL/RAZLIB.h"

extern GameTracker gameTrackerX;
extern Camera theCamera;

int rsin(int a);
int rcos(int a);
int port_has_flag(const char *name);  /* pc_main.c */

#define HAND            49
#define BOLT_TYPE       2
#define FORCE_THROW     4           /* RazielData.throwList */
#define FLIGHT          (30 * 4096) /* in GameTracker.timeMult */
#define MISS_RANGE      8000

#define GLOW_COLOR      0xFF4040    /* blue, green, red */

#define STASIS_CLIP     94
#define SAFE_TIME       12288       /* more than one frame takes off */

static int phase;                   /* BOLT_... */
static long boltID;
static long target;                 /* the monster's introUniqueID, or 0 */
static long left;                   /* until the bolt leaves his hand, or the end of a miss */
static int throwing;                /* the game's own throw, which would take the bolt */

/* The game starts the bolt's own effects, which have no colour */
static void colour(Instance *bolt, int ring)
{
    Position middle = { 0 };
    FXParticle *glow;

    FX_EndInstanceEffects(bolt);

    if (ring != 0)
    {
        FXForceFieldEffect *field = FX_StartFField(bolt, 0x78, &middle, 0x20, 0x10, 0x80, SOUL_BLUE);

        if (field != NULL)
        {
            field->type = 1;
        }
    }

    glow = FX_StartGenericParticle(bolt, 0, 0, 0, 0);

    if (glow != NULL)
    {
        glow->startColor = (glow->startColor & 0xFF000000) | GLOW_COLOR;
    }
}

/* For the game the bolt was all that he held (message 0x100013) */
static void hand_is_free(void)
{
    Instance *held = razGetHeldItem();

    if (held != NULL)
    {
        INSTANCE_Post(gameTrackerX.playerInstance, 0x100012, (intptr_t)held);
    }
}

static Instance *find_bolt(void)
{
    Instance *bolt = (phase != BOLT_NONE) ? INSTANCE_Find(boltID) : NULL;

    /* a loaded game can give its number to something else */
    return ((bolt != NULL) && (bolt->parent == gameTrackerX.playerInstance)) ? bolt : NULL;
}

/* The bolt does not reach the monster */
static void end_throw(void)
{
    Instance *monster = INSTANCE_Find(target);      /* also one that the other realm hides */

    gameTrackerX.playerInstance->flags &= ~0x100;

    if (monster != NULL)
    {
        monster->flags2 &= ~STAYS_AWAKE;
    }
}

void port_uncut_bolt_drop(void)
{
    Instance *bolt = find_bolt();

    if (bolt != NULL)
    {
        if (bolt->LinkParent != NULL)
        {
            INSTANCE_UnlinkFromParent(bolt);
            hand_is_free();
        }

        /* the game moves it once more, and its target can be gone */
        ((PhysObData *)bolt->extraData)->Mode &= ~0x4000;

        INSTANCE_KillInstance(bolt);
    }

    if ((phase == BOLT_THROWN) || (phase == BOLT_FLIES))
    {
        end_throw();
    }

    phase = BOLT_NONE;
}

/* Straight on from the camera, as far as it goes until the wall */
static void miss(Instance *bolt, int speed)
{
    SVECTOR from;
    SVECTOR to;
    PCollideInfo line;
    Position end;
    int turn = theCamera.core.rotation.z;
    int rise = theCamera.core.rotation.x;
    int flat = (rcos(rise) * MISS_RANGE) >> 12;

    from.vx = bolt->position.x;
    from.vy = bolt->position.y;
    from.vz = bolt->position.z;

    to.vx = from.vx - ((rsin(turn) * flat) >> 12);
    to.vy = from.vy + ((rcos(turn) * flat) >> 12);
    to.vz = from.vz + ((rsin(rise) * MISS_RANGE) >> 12);

    line.oldPoint = &from;
    line.newPoint = &to;

    PHYSICS_CheckLineInWorld(gameTrackerX.playerInstance, &line);

    end.x = to.vx;
    end.y = to.vy;
    end.z = to.vz;

    INSTANCE_Post(bolt, 0x800010, SetObjectThrowData(&end, NULL, THROW_TYPE_POSITION, THROW_SPIN_TYPE_NONE, speed, 0, 0, 0));

    left = (MATH3D_LengthXY(to.vx - from.vx, to.vy - from.vy) * 4096) / speed;
}

static void launch(Instance *bolt, Instance *monster, int speed)
{
    if ((monster != NULL) && (monster->matrix != NULL))
    {
        INSTANCE_Post(bolt, 0x800010, SetObjectThrowData(monster, NULL, THROW_TYPE_TARGET, THROW_SPIN_TYPE_NONE, 1, 0, 0, 0));
        port_uncut_absorb(bolt, FLIGHT, monster, 1);
        phase = BOLT_FLIES;
    }
    else
    {
        miss(bolt, speed);
        end_throw();
        phase = BOLT_MISSES;
    }

    colour(bolt, 0);
    hand_is_free();
}

static void take_bolt(void)
{
    Instance *bolt = PHYSOB_BirthProjectile(gameTrackerX.playerInstance, HAND, BOLT_TYPE)->birthInstance;

    if (bolt != NULL)
    {
        /* it would push blocks and open the force's doors */
        COLLIDE_SegmentCollisionOff(bolt, 0);
        colour(bolt, 1);
        boltID = bolt->introUniqueID;
        phase = BOLT_HELD;
    }
}

int port_uncut_bolt_frame(long held, long pressed)
{
    ThrowItem *force = ((RazielData *)gameTrackerX.playerInstance->data)->throwList[FORCE_THROW];
    int aims = (held & CMD_AIM) == CMD_AIM;
    Instance *bolt;
    Instance *monster;

    if (phase == BOLT_NONE)
    {
        if (aims && (pressed & CMD_FEED) && !throwing)
        {
            take_bolt();
        }

        return phase;
    }

    bolt = find_bolt();
    monster = port_uncut_living_monster(target);
    left -= gameTrackerX.timeMult;

    if ((bolt == NULL) || ((phase == BOLT_HELD) && (held & CMD_FEED) && !aims) || ((phase == BOLT_MISSES) && (left <= 0)))
    {
        port_uncut_bolt_drop();
    }
    else if ((phase == BOLT_HELD) && !(held & CMD_FEED))
    {
        monster = port_uncut_aimed_monster();
        target = (monster != NULL) ? monster->introUniqueID : 0;
        left = force->throwFrameToLaunch * 4096;
        phase = BOLT_THROWN;
    }
    else if ((phase == BOLT_THROWN) && (left <= 0) && (bolt->matrix != NULL))
    {
        launch(bolt, monster, force->velocity);
    }
    else if (phase == BOLT_FLIES)
    {
        PhysObData *Data = (PhysObData *)bolt->extraData;

        /* ExecuteGravitate reads the matrices of both, without a check */
        if ((monster == NULL) || (monster->matrix == NULL) || (bolt->matrix == NULL))
        {
            port_uncut_bolt_drop();
        }
        else if ((Data->Step + 1) >= Data->Steps)
        {
            phase = BOLT_NONE;      /* the last step removes the bolt */
            port_uncut_possess(monster);
        }
    }

    /* a sleeping monster has no clips to take over */
    if (((phase == BOLT_THROWN) || (phase == BOLT_FLIES)) && (monster != NULL))
    {
        monster->flags2 |= STAYS_AWAKE;
    }

    return phase;
}

/* Nothing hurts his empty body */
static void keep_health(Player *player)
{
    static int plane;               /* the realm where he is away, or 0 */
    static int health;

    if (!port_uncut_raziel_away())
    {
        plane = 0;
        return;
    }

    if (player->invincibleTimer < SAFE_TIME)
    {
        player->invincibleTimer = SAFE_TIME;
    }

    /* in the material realm DrainHealth does not ask for the timer */
    if ((plane == player->CurrentPlane) && (player->HitPoints < health))
    {
        player->HitPoints = health;
    }

    plane = player->CurrentPlane;
    health = player->HitPoints;
}

static void pose(Player *player, ThrowItem *force)
{
    static int posed;               /* the clip that he has from here, or 0 */
    CharacterState *state = &player->State;
    int clip = 0;
    int stays = 1;                  /* other clips give way to it */
    int i;

    /* the other states have their own clips, and set them at their start */
    if ((state->SectionList[0].Process != StateHandlerIdle) &&
        ((state->SectionList[0].Process != StateHandlerLookAround) || (player->returnState != StateHandlerIdle)))
    {
        posed = 0;
        return;
    }

    if (port_uncut_raziel_away())
    {
        clip = STASIS_CLIP;
    }
    else if (phase == BOLT_HELD)
    {
        clip = force->coilAnim;
    }
    else if ((phase != BOLT_NONE) && (posed != 0))
    {
        clip = force->throwAnim;
        stays = (phase == BOLT_THROWN);     /* the end of the aim starts another one */
    }

    if (clip != 0)
    {
        /* a bored Raziel starts clips of his own (StateHandlerIdle) */
        if ((posed != clip) || (stays && (G2EmulationQueryAnimation(state, 0) != clip)))
        {
            G2EmulationSwitchAnimationCharacter(state, clip, 0, 4, (clip == force->throwAnim) ? 1 : 2);
        }
    }
    else if (posed != 0)
    {
        for (i = 0; i < 3; i++)
        {
            StateInitIdle(state, i, 0);
        }
    }

    posed = clip;
}

void port_uncut_raziel_body(Player *player, RazielData *data)
{
    if (!port_has_flag("-uncut"))
    {
        return;
    }

    throwing = (player->State.SectionList[1].Process == StateHandlerThrow2);

    keep_health(player);
    pose(player, data->throwList[FORCE_THROW]);
}
