/*
 * -uncut: the Spirit Glyph of the April 14, 1999 prototype, between the
 * Sunlight and plane shift glyphs of the menu.
 *
 * Raziel gets it at the altar beyond the snow canyon (uncut_morlock_caves.c), as
 * in the February 16, 1999 prototype. It costs 12. Its green ring starts 10752
 * units away and closes in on him. The first sweep strikes each monster and human
 * inside it. A victim flashes green, writhes and screams, then falls at the first
 * AGONY loop point, as in the February 4, 1999 prototype. When the ring passes a
 * victim, its soul flies to Raziel. The soul of a victim of the Spirit Reaver
 * (uncut_reaver.c) flies into the blade.
 *
 * Fixups call in from GLYPH.c (the menu and the ring), SENSES.c (the pickup)
 * and RAZIEL.c (the cast). MONMSG.c, MON_GeneralDeath and ALUKA_GeneralDeath (in
 * water) call in for the strike, the soul and the scream. SOUL_SoulSuck calls in
 * for the flight. MON_DeadEntry, MON_Dead and MON_GetSaveInfo call in for the corpse.
 * Glyph numbers are July's. The Spirit Glyph is 8, and its cast and ring post
 * 0x80008.
 */
#include "uncut_spirit.h"
#include "uncut_reaver.h"
#include "Game/G2/ANMG2ILF.h"
#include "Game/G2/INSTNCG2.h"
#include "Game/INSTANCE.h"
#include "Game/MONSTER/MONLIB.h"
#include "Game/MONSTER/MONSTER.h"
#include "Game/GAMEPAD.h"
#include "Game/RAZIEL/RAZLIB.h"
#include "Game/SAVEINFO.h"
#include "Game/SOUND.h"
#include "Game/STATE.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern GameTracker gameTrackerX;
void GainHealth(int data);

int port_has_flag(const char *name);  /* pc_main.c */

#define SPIRIT_GLYPH    8

static int uncut = -1;

static int uncut_flag(void)
{
    if (uncut < 0)
    {
        uncut = port_has_flag("-uncut");

        if (uncut)
        {
            printf("[rewraithed] -uncut: the Spirit Glyph (glyph menu, between the Sunlight and plane shift glyphs)\n");
        }
    }

    return uncut;
}

/* April's cast, added to raziel.drm by uncut_spirit_cast.c */
#define SPIRIT_CAST_KEYLIST 230

static int spirit_enabled(void)
{
    static int told;
    Instance *player = gameTrackerX.playerInstance;

    if (!uncut_flag() || player == NULL || player->object == NULL)
    {
        return 0;
    }

    if (player->object->numAnims <= SPIRIT_CAST_KEYLIST)
    {
        if (!told)
        {
            told = 1;
            printf("[rewraithed] -uncut: the Spirit Glyph is off: Raziel's object has no keylist %d\n",
                   SPIRIT_CAST_KEYLIST);
        }

        return 0;
    }

    return 1;
}

/* glyphs in the menu, and the turn from one to the next */
int port_uncut_glyphs(void)
{
    return spirit_enabled() ? SPIRIT_GLYPH : 7;
}

int port_uncut_glyph_step(void)
{
    return spirit_enabled() ? (4096 / SPIRIT_GLYPH) : 585;
}

/* The glyph of each menu slot, from right to left. Only the slots change:
 * the glyphs keep July's numbers, bits, costs and messages. */
static const signed char spirit_menu[SPIRIT_GLYPH] = {1, 2, 3, 4, 5, 6, SPIRIT_GLYPH, 7};

int port_uncut_slot_glyph(int slot)
{
    return spirit_enabled() ? spirit_menu[slot] : slot + 1;
}

static int glyph_slot(int glyph)
{
    int slot;

    for (slot = 0; spirit_enabled() && slot < SPIRIT_GLYPH; slot++)
    {
        if (spirit_menu[slot] == glyph)
        {
            return slot;
        }
    }

    return glyph - 1;
}

int port_uncut_glyph_rotation(int glyph)
{
    return glyph_slot(glyph) * port_uncut_glyph_step();
}

/* the glyph of the next slot to the left (way 1) or right (way -1) */
int port_uncut_glyph_turn(int glyph, int way)
{
    int slots = port_uncut_glyphs();

    return port_uncut_slot_glyph((glyph_slot(glyph) + way + slots) % slots);
}

long port_uncut_spirit_ability(void)
{
    return spirit_enabled() ? (INSTANCE_Query(gameTrackerX.playerInstance, queryRazielAbilities) & ABILITY_SPIRIT_GLYPH) : 0;
}

/* The prototype's pickup has the number of the first glyph. The game reads only 8
 * bits of a number, which are too few for an eighth glyph. */
unsigned long port_uncut_spirit_pickup(Instance *instance, unsigned long ability)
{
    return (port_has_flag("-uncut") && (strncmp(instance->object->name, "ispirit", 7) == 0)) ? ABILITY_SPIRIT_GLYPH : ability;
}

/* Material milliseconds from the ring trigger, the clock of monster timers.
 * The souls arrive two 30 Hz ticks after the ring closes. */
enum
{
    SPIRIT_RING_SPEED = 256,
    SPIRIT_RING_SLOWING_HALVES = 1,
    SPIRIT_RING_TIME = 1462,
    SPIRIT_SOUL_TIME = SPIRIT_RING_TIME + 67,
    SPIRIT_END_TIME = SPIRIT_RING_TIME + 134,
    SPIRIT_SUCTION_SEGMENT = 15,
};

/* The ring's message data: the cast serial, shifted, and what the ring does. */
#define SPIRIT_STRIKE    1
#define SPIRIT_EXTRACT   2
#define SPIRIT_SERIALS   (1UL << 29)

/* Unused MonsterVars.auxFlags bits. A save keeps SPIRIT_COLLECTED, set on a
 * body whose soul arrived before the body was dead. */
#define SPIRIT_COLLECTED 0x04000000UL
#define SPIRIT_FLIGHT    0x02000000UL
#define SPIRIT_SCREAMED  0x01000000UL

static struct
{
    unsigned long serial;
    long player_id;
    unsigned long start;
    int feedback;
} cast;

static int in_material(void)
{
    return gameTrackerX.gameData.asmData.MorphType == 0 && gameTrackerX.gameData.asmData.MorphTime == 1000;
}

/* Milliseconds since the trigger, or -1 when no Spirit cast is live. */
static int spirit_time(void)
{
    Instance *player = gameTrackerX.playerInstance;
    unsigned long elapsed = gameTrackerX.currentMaterialTime - cast.start;

    if (cast.player_id == 0 || player == NULL || player->instanceID != cast.player_id ||
        !spirit_enabled() || !in_material() || elapsed > SPIRIT_END_TIME)
    {
        return -1;
    }

    return (int)elapsed;
}

static void spirit_slow_cast(Instance *player);

/* A new cast ends the last one. */
void port_uncut_spirit_begin(void)
{
    Instance *player = gameTrackerX.playerInstance;

    cast.player_id = 0;
    if (!spirit_enabled())
    {
        return;
    }

    if (++cast.serial >= SPIRIT_SERIALS)
    {
        cast.serial = 1;
    }

    cast.player_id = player->instanceID;
    cast.start = gameTrackerX.currentMaterialTime;
    cast.feedback = 0;
    spirit_slow_cast(player);
}

/* The other glyphs' ring speed (FX_ContinueBlastRing): 256 units per 30 Hz
 * tick, 0.5 less each tick. After n ticks the radius is 10752 - 256n +
 * n(n - 1)/4. Material time gives it, so the frame rate does not change it.
 * -1: no live cast. */
int port_uncut_spirit_radius(void)
{
    int elapsed = spirit_time();
    long long ticks;
    long long radius;

    if (elapsed < 0)
    {
        return -1;
    }

    ticks = (long long)elapsed * 30 * 4096 / 1000;
    radius = (long long)PORT_SPIRIT_RADIUS * 4096 - SPIRIT_RING_SPEED * ticks +
             SPIRIT_RING_SLOWING_HALVES * ticks * (ticks - 4096) / (4 * 4096);
    return radius > 0 ? (int)radius : 0;
}

/* The message data for a monster or human `dist` from the centre, or 0. The
 * first sweep strikes each one inside the ring. Then the ring strikes and
 * extracts each one it passes. */
long port_uncut_spirit_broadcast(int dist, int old_dist, int radius, int radius_old)
{
    long data = 0;

    if (radius_old > PORT_SPIRIT_RADIUS && dist < radius_old)
    {
        data = SPIRIT_STRIKE;
    }
    if (dist >= radius && old_dist < radius_old)
    {
        data = SPIRIT_STRIKE | SPIRIT_EXTRACT;
    }

    return (data != 0) ? (long)(cast.serial << 2) | data : 0;
}

static int spirit_human(const Instance *instance)
{
    return ((const MonsterAttributes *)instance->data)->whatAmI & 0x8;
}

static void release_soul(Instance *instance, unsigned long serial, int elapsed);

/* The ring's 0x80008 to a monster or human. A strike starts its death state.
 * An extraction births its linked soul, which flies to Raziel. */
void port_uncut_spirit_hit(Instance *instance, long data)
{
    /* No knockback, but SLUAGH_DeathEntry reads the last hit. */
    static evMonsterHitData hit = {NULL, NULL, 100, 10, 0};
    MonsterVars *mv = (MonsterVars *)instance->extraData;
    int elapsed = spirit_time();

    if (elapsed < 0 || ((unsigned long)data >> 2) != cast.serial || mv == NULL || (instance->flags & 0x20))
    {
        return;
    }

    if (!(mv->mvFlags & 0x200) && instance->currentMainState != MONSTER_STATE_GENERALDEATH &&
        instance->currentMainState != MONSTER_STATE_DEAD &&
        instance->currentMainState != MONSTER_STATE_IMPALEDEATH &&
        instance->currentMainState != MONSTER_STATE_TERRAINIMPALEDEATH)
    {
        hit.sender = gameTrackerX.playerInstance;
        /* The Sunlight Glyph's flash (MONMSG.c, 0x80006) in green. No blood,
         * and no burning: that comes with damage type 0x40. */
        MON_MonsterGlow(instance, PORT_SPIRIT_COLOR, 70, 10, 20);

        mv->damageType = 0x800;
        mv->messageData = &hit;
        MON_SwitchState(instance, MONSTER_STATE_GENERALDEATH);
    }
    else if (instance->currentMainState != MONSTER_STATE_GENERALDEATH || mv->damageType != 0x800)
    {
        return;
    }

    if (data & SPIRIT_EXTRACT)
    {
        release_soul(instance, cast.serial, elapsed);
    }
}

/* A hit of the Spirit Reaver, which kills. */
void port_uncut_spirit_reaver(Instance *instance)
{
    MON_MonsterGlow(instance, PORT_SPIRIT_COLOR, 70, 10, 20);
    release_soul(instance, 0, 0);
}

/* The soul leaves the body and flies to Raziel. `serial` is that of the cast, and
 * `elapsed` its time. The serial 0 is the Spirit Reaver: the soul flies to the blade. */
static void release_soul(Instance *instance, unsigned long serial, int elapsed)
{
    MonsterVars *mv = (MonsterVars *)instance->extraData;
    Instance *soul;
    MonsterVars *soul_vars;

    /* Scripted links and failed allocations take the normal death path. */
    if (mv->soulID != 0 || mv->soulJuice <= 0 || (spirit_human(instance) && mv->soulJuice < 4))
    {
        return;
    }

    MON_BirthSoul(instance, 1);
    if (mv->soulID == 0)
    {
        return;
    }

    soul = INSTANCE_Find(mv->soulID);
    if (soul == NULL)
    {
        mv->soulID = 0;
        return;
    }

    soul_vars = (MonsterVars *)soul->extraData;
    if (spirit_human(instance))  /* HUMAN_DeadEntry's soul energy */
    {
        soul_vars->soulJuice /= 4;
        if (soul_vars->soulJuice > 4096)
        {
            soul_vars->soulJuice = 4096;
        }
    }

    MON_SwitchState(soul, MONSTER_STATE_GRABBED);
    /* Its body sphere would push Raziel away when it reaches him. */
    MON_TurnOffBodySpheres(soul);
    soul_vars->auxFlags |= SPIRIT_FLIGHT;
    soul_vars->generalTimer = serial;
    soul_vars->generalTimer2 = elapsed;
    soul_vars->effectTimer = gameTrackerX.currentMaterialTime;
    soul->flags2 |= 0x80;  /* a far soul keeps flying */
}

int port_uncut_spirit_body_collected(Instance *instance)
{
    return (((MonsterVars *)instance->extraData)->auxFlags & SPIRIT_COLLECTED) != 0;
}

void port_uncut_spirit_body_cleanup(Instance *instance)
{
    MonsterVars *mv = (MonsterVars *)instance->extraData;

    if ((mv->auxFlags & SPIRIT_COLLECTED) && (mv->mvFlags & 0x200))
    {
        mv->auxFlags &= ~SPIRIT_COLLECTED;

        /* HUMAN_DeadEntry fades a human and births its mana. */
        if (!spirit_human(instance))
        {
            MON_SoulSucked(instance);
        }
    }
}

/* --- the scream ---
 * INSTANCE.c reads mvFlags as PhysObData.Mode. Thus the burn flag (0x400000)
 * plays a victim's burning-only object sounds: the flames (sfx 46) and a
 * scream. A victim of Spirit or of the Sound Reaver plays the scream only.
 * Humans have no object sounds. */
#define FLAME_SFX 46

/* the object's burning-only periodic sound that is not the flames, or NULL */
static const ObjectPeriodicSound *spirit_scream(const Instance *instance)
{
    const unsigned char *data = instance->object->soundData;
    int count;
    int i;

    if (!(instance->object->oflags2 & 0x4) || data == NULL || data[0] != 190 || data[1] != 239)
    {
        return NULL;
    }

    count = data[2];
    data += 4;

    for (i = 0; i < count; i++)
    {
        int size = (data[0] == 0) ? 18 : 14;
        const ObjectPeriodicSound *sound = (const ObjectPeriodicSound *)data;

        if (data[0] == 0 && (sound->flags & 0x80) && sound->numSfxIDs != 0 &&
            ((const unsigned short *)(data + size))[0] != FLAME_SFX)
        {
            return sound;
        }

        data += size + 2 * data[1];
    }

    return NULL;
}

/* Each frame of MON_GeneralDeath. generalTimer holds the time of the strike, or
 * the end of a death by Sound. */
void port_uncut_spirit_dying(Instance *instance)
{
    MonsterVars *mv = (MonsterVars *)instance->extraData;
    const ObjectPeriodicSound *sound;
    const unsigned short *sfx;
    unsigned long strike = mv->generalTimer;
    int pitch;
    int volume;

    if (mv->causeOfDeath == MONSTER_CAUSEOFDEATH_SOUND && port_has_flag("-uncut"))
    {
        strike -= PORT_SOUND_DEATH_MS;
        port_uncut_sound_dying(instance);
    }
    else if (mv->causeOfDeath != MONSTER_CAUSEOFDEATH_SPIRIT)
    {
        return;
    }

    if (mv->auxFlags & SPIRIT_SCREAMED)
    {
        return;
    }

    sound = spirit_scream(instance);
    if (sound != NULL && MON_GetTime(instance) < strike + sound->initialDelay * 1000 / 30)
    {
        return;
    }

    mv->auxFlags |= SPIRIT_SCREAMED;
    if (sound == NULL)
    {
        return;
    }

    /* the variations of processPeriodicSound */
    sfx = (const unsigned short *)&sound[1];
    pitch = sound->pitch;
    volume = sound->maxVolume;
    if (sound->pitchVariation != 0)
    {
        pitch += sound->pitchVariation - rand() % (sound->pitchVariation * 2);
    }
    if (sound->maxVolVariation != 0)
    {
        volume += sound->maxVolVariation - rand() % (sound->maxVolVariation * 2);
    }

    SOUND_Play3dSound(&instance->position, sfx[(sound->numSfxIDs >= 2) ? rand() % sound->numSfxIDs : 0], pitch,
                      volume, sound->minVolDistance);
}

static short spirit_advance_axis(short from, short to, int step, int remaining)
{
    return (short)(from + ((long long)(to - from) * step) / remaining);
}

#define BLADE_SOUL_TIME   700
#define BLADE_SOUL_HEIGHT 200  /* along the blade, from Raziel's hand */

/* The Reaver in Raziel's hand, or NULL when no blade is there to take a soul. */
static const Instance *lit_blade(void)
{
    Instance *held = (gameTrackerX.playerInstance != NULL) ? gameTrackerX.playerInstance->LinkChild : NULL;

    while (held != NULL && !(INSTANCE_Query(held, queryWhatAmI) & 0x20000))
    {
        held = held->LinkSibling;
    }

    return (held != NULL && held->matrix != NULL && in_material() && (INSTANCE_Query(held, queryReaverStatus) & 1)) ? held : NULL;
}

int port_uncut_spirit_soul(Instance *instance)
{
    MonsterVars *mv = (MonsterVars *)instance->extraData;
    Instance *player = gameTrackerX.playerInstance;
    Instance *body;
    const Instance *blade = NULL;
    int to_blade = (mv->generalTimer == 0);
    int elapsed;
    int previous;
    Position destination;

    /* Each frame of SOUL_SoulSuck. Other souls, such as Sluagh, use the
     * engine's suction. */
    if (!(mv->auxFlags & SPIRIT_FLIGHT))
    {
        return 0;
    }

    PurgeMessageQueue(&mv->messageQueue);
    if (gameTrackerX.timeMult == 0 || gameTrackerX.gameMode == 6 || (gameTrackerX.streamFlags & 0x100000))
    {
        return 1;
    }

    elapsed = spirit_time();
    previous = (int)mv->generalTimer2;
    if (to_blade)
    {
        blade = lit_blade();
        elapsed = (blade != NULL) ? (int)(gameTrackerX.currentMaterialTime - mv->effectTimer) : -1;
    }
    else if (mv->generalTimer != cast.serial)
    {
        elapsed = -1;
    }
    if (elapsed >= previous)
    {
        int remaining = (to_blade ? BLADE_SOUL_TIME : SPIRIT_SOUL_TIME) - previous;
        int step = elapsed - previous;

        destination = player->position;
        if (to_blade)
        {
            const MATRIX *hand = blade->matrix;
            destination.x = (short)(hand->t[0] + hand->m[0][2] * BLADE_SOUL_HEIGHT / 4096);
            destination.y = (short)(hand->t[1] + hand->m[1][2] * BLADE_SOUL_HEIGHT / 4096);
            destination.z = (short)(hand->t[2] + hand->m[2][2] * BLADE_SOUL_HEIGHT / 4096);
        }
        else if (player->matrix != NULL && player->anim.modelData != NULL &&
            player->anim.modelData->numSegments > SPIRIT_SUCTION_SEGMENT)
        {
            const MATRIX *mouth = &player->matrix[SPIRIT_SUCTION_SEGMENT];
            destination.x = (short)mouth->t[0];
            destination.y = (short)mouth->t[1];
            destination.z = (short)mouth->t[2];
        }

        /* Move by the fraction of the time left. The last step lands exactly. */
        if (remaining > step)
        {
            instance->position.x = spirit_advance_axis(instance->position.x, destination.x, step, remaining);
            instance->position.y = spirit_advance_axis(instance->position.y, destination.y, step, remaining);
            instance->position.z = spirit_advance_axis(instance->position.z, destination.z, step, remaining);
            mv->generalTimer2 = elapsed;
            return 1;
        }

        instance->position = destination;
    }

    instance->flags2 &= ~0x80;
    mv->auxFlags &= ~SPIRIT_FLIGHT;
    mv->generalTimer = 0;
    body = INSTANCE_Find(mv->soulID);
    if (body != NULL && !(body->flags & 0x20) && body->extraData != NULL &&
        ((MonsterVars *)body->extraData)->soulID == instance->introUniqueID)
    {
        MonsterVars *body_vars = (MonsterVars *)body->extraData;

        if (elapsed < previous)
        {
            /* The cast ended, or the blade is gone: the soul becomes a normal linked soul. */
            MON_TurnOnBodySpheres(instance);
            MON_SwitchState(instance, MONSTER_STATE_IDLE);
            return 1;
        }

        body_vars->soulJuice = 0;
        body_vars->soulID = 0;
        body_vars->auxFlags |= SPIRIT_COLLECTED;
        port_uncut_spirit_body_cleanup(body);

        if (to_blade)
        {
            /* Raziel has nothing of it. */
            SOUND_Play3dSound(&instance->position, 8, -0x1C2, 0x50, 0xDAC);
        }
        /* The devour messages need Raziel's devour state. */
        else if (gameTrackerX.debugFlags2 & 0x800)
        {
            GainHealth(mv->soulJuice);
            razSetPlayerEventHistory(0x1000);
        }

        if (!to_blade && !cast.feedback)
        {
            cast.feedback = 1;
            SOUND_Play3dSound(&instance->position, 8, -0x1C2, 0x50, 0xDAC);
            GAMEPAD_Shock1(0x80, 0x5000);
        }
    }

    SAVE_DeleteInstance(instance);
    MON_KillMonster(instance);
    return 1;
}

/* --- the cast ---
 * Keylist 230 blends in over April's 4 frames (StateHandlerGlyphs). The
 * Sunlight Glyph's last step (keylist 37) ends it, as for the Fire and
 * Water Glyphs. */
#define APRIL_CAST_FRAMES 4

static VAnim cast_pose;
static SAnim cast_step;

/* At the ring trigger, slow the rest of the cast keylist so that it ends as
 * the souls arrive. Raziel holds his cast for the ring, as each Retail
 * glyph does. The next step sets its own speed. */
static void spirit_slow_cast(Instance *player)
{
    G2AnimSection *section = &player->anim.section[0];
    int rest;
    int speed;

    if (cast_pose.anim0 == 0 || section->keylist == NULL || section->keylistID != cast_pose.anim0)
    {
        return;
    }

    rest = G2AnimKeylist_GetDuration(section->keylist) - section->elapsedTime;
    speed = rest * 4096 / (SPIRIT_SOUL_TIME * 3);
    if (rest > 0 && speed < section->speedAdjustment)
    {
        G2Anim_SetSpeedAdjustment(&player->anim, speed);
    }
}

SAnim *port_uncut_spirit_cast(Instance *player, SAnim *sound, SAnim *sunlight)
{
    SAnim *first = sound;
    SAnim *end = sunlight;
    int i;

    cast_pose.anim0 = 0;
    if (spirit_enabled() && player == gameTrackerX.playerInstance && sound != NULL && sound->anim != NULL &&
        end != NULL)
    {
        while (end->nextAnim != NULL)
        {
            end = end->nextAnim;
        }

        if (G2Instance_GetKeylist(player, SPIRIT_CAST_KEYLIST) != NULL)
        {
            cast_pose = *sound->anim;
            cast_pose.anim0 = cast_pose.anim1 = cast_pose.anim2 = SPIRIT_CAST_KEYLIST;
            cast_pose.frames = APRIL_CAST_FRAMES;

            cast_step = *sound;
            cast_step.anim = &cast_pose;
            cast_step.nextAnim = end;
            first = &cast_step;
        }
    }

    /* as razSwitchStringAnimation */
    if (player != NULL && first != NULL && first->anim != NULL)
    {
        for (i = 0; i < 3; i++)
        {
            razSwitchVAnim(player, i, first->anim, -1, -1);
        }

        G2Anim_SetSpeedAdjustment(&player->anim, first->speedAdjust);
    }

    return first;
}
