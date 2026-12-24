/*
 * -uncut: the elements of the Soul Reaver, from the April 14, 1999 prototype.
 *
 * The release has the numbers and the debug flags of all eight Reavers, but only
 * Spectral (1), Material (2) and Fire (6) do anything. Here each element has its own
 * hit, the same for the blade and the bolt:
 *
 *  - Sunlight (3): burns a stunned monster to death. Else a hard hit.
 *  - Water (4):    the same, for monsters that water hurts. Nothing to others.
 *  - Stone (5):    turns a monster to stone. A stunned one shatters.
 *  - Fire (6):     burns a monster to death.
 *  - Spirit (7):   kills in agony. The soul flies into the blade (uncut_spirit.c).
 *  - Sound (8):    a vampire holds its ears until it shatters. Nothing to humans.
 *
 * With the "Amplified" ability of April's debug menu each hit kills, but not a boss.
 * April lost the ability in a hit that also hurts.
 *
 * April's models for the bolts of Water and Stone are not on the disc. Their bolts
 * look like the plain force.
 *
 * Called from SoulReaverInit, SoulReaverCollide and CollideReaverProjectile
 * (REAVER.c), MON_DefaultMessageHandler (MONMSG.c), MON_Petrified,
 * MON_GeneralDeathEntry, MON_GeneralDeath, MON_Dead and MON_CleanUp (MONSTER.c),
 * MON_KillMonster (MONLIB.c) and ALUKA_Message (aluka.c).
 * Raziel's side is UpdateEngagementList (SENSES.c). All are fixups.
 */
#include "uncut_reaver.h"
#include "uncut_spirit.h"
#include "Game/GAMELOOP.h"
#include "Game/INSTANCE.h"
#include "Game/SOUND.h"
#include "Game/MONSTER/MONLIB.h"

extern GameTracker gameTrackerX;

int port_has_flag(const char *name);  /* pc_main.c */

#define WHAT_BOSS       0x10000
#define PLAIN_POWER     4096
#define SOURCE_ELEMENTS 0x1B8   /* 1 << number, without Fire (6) */

int port_uncut_reaver_amplified(Instance *target)
{
    return port_has_flag("-uncut") && !(INSTANCE_Query(target, queryWhatAmI) & WHAT_BOSS) &&
           (INSTANCE_Query(gameTrackerX.playerInstance, queryRazielAbilities) & ABILITY_AMPLIFIED_REAVER);
}

/* `power` is the release's, which has only the plain and the Fire Reaver. A bolt
 * with the power 0 hits nothing: that is the plain force's (uncut_force.c). */
long port_uncut_reaver_power(long number, long power, Instance *target)
{
    static const short elements[REAVER_LAST + 1] = { [3] = 0x40, [4] = 0x10, [5] = 0x400, [7] = 0x800, [8] = 0x200 };

    if (!port_has_flag("-uncut"))
    {
        return power;
    }

    if ((number <= REAVER_LAST) && (elements[number] != 0))
    {
        return elements[number];
    }

    return ((power == 0) && port_uncut_reaver_amplified(target)) ? PLAIN_POWER : power;
}

/* A monster's answer to a hit (0x100001F, 0x1000021), as in April. The power is the
 * element. Returns 0 for the release's own answer. */
int port_uncut_reaver_hit(Instance *instance, evMonsterHitData *data, int *fatal, int *damage)
{
    MonsterVars *mv = (MonsterVars *)instance->extraData;
    MonsterAttributes *ma = (MonsterAttributes *)instance->data;
    int stunned = (mv->mvFlags & 0x10) != 0;

    if (!port_has_flag("-uncut"))
    {
        return 0;
    }

    *fatal = port_uncut_reaver_amplified(instance);

    switch (data->power)
    {
    case 0x10:  /* water */
        if (mv->subAttr->waterVuln == 0)
        {
            return 1;       /* only an amplified hit kills it */
        }
        /* fall through */
    case 0x40:  /* sunlight */
        *fatal |= stunned;

        if (!*fatal)
        {
            *damage = 12288;
        }

        break;
    case 0x400: /* stone */
        *fatal |= stunned;

        if (!*fatal && (instance->petrifyValue == 0))
        {
            MON_SwitchState(instance, MONSTER_STATE_PETRIFIED);

            instance->petrifyValue = 4096;

            /* the last blow of the Stone Glyph's cast (Raziel's keylist 113) */
            SOUND_Play3dSound(&instance->position, 50, 0, 120, 3500);
        }

        break;
    case 0x800: /* spirit: the blade takes its soul */
        port_uncut_spirit_reaver(instance);
        /* fall through */
    case 0x20:  /* fire */
        *fatal = 1;
        break;
    case 0x200: /* sound */
        *fatal |= (ma->whatAmI & 0x2) != 0;
        break;
    default:
        if (!*fatal)
        {
            return 0;
        }
    }

    /* the death's knockback reads the hit */
    if (*fatal)
    {
        mv->messageData = data;
    }

    return 1;
}

int port_uncut_bolt_shatters(Instance *instance, evMonsterHitData *data)
{
    return port_uncut_reaver_amplified(instance) || (port_has_flag("-uncut") && (data->power != PLAIN_POWER));
}

/* April's death by Sound (MON_GeneralDeathEntry). Humans have no clip for it, and
 * die as from a plain blow. */
int port_uncut_sound_death(Instance *instance)
{
    MonsterVars *mv = (MonsterVars *)instance->extraData;

    if (!port_has_flag("-uncut") || !(((MonsterAttributes *)instance->data)->whatAmI & 0x2))
    {
        return 0;
    }

    MON_PlayAnim(instance, MONSTER_ANIM_DEAF, 2);

    mv->causeOfDeath = MONSTER_CAUSEOFDEATH_SOUND;
    mv->generalTimer = MON_GetTime(instance) + PORT_SOUND_DEATH_MS;

    instance->xAccl = 0;
    instance->yAccl = 0;
    instance->xVel = 0;
    instance->yVel = 0;

    return 1;
}

/* One tone of the Sound Glyph's blast: its handle, or 0. The low half of a handle is
 * the number of its sound, so an old value in the field is not one. */
static unsigned long tone(Instance *instance, unsigned long handle, int sfx, int pitch, int volume)
{
    if ((handle & 0xFFFF) != (unsigned long)sfx)
    {
        return SOUND_Play3dSound(&instance->position, sfx, pitch, volume, 3500);
    }

    if (SOUND_Update3dSound(&instance->position, handle, pitch, volume, 3500) == 0)
    {
        SndEndLoop(handle);

        return 0;
    }

    return handle;
}

/* Each frame of a death by Sound: the two tones of the glyph's blast (ProcessEffects,
 * RAZIEL.c) fade until the shatter. They are loops. `effect` and `effectTimer`,
 * which this death does not use, have their handles. */
void port_uncut_sound_dying(Instance *instance)
{
    MonsterVars *mv = (MonsterVars *)instance->extraData;
    int left = (int)(mv->generalTimer - MON_GetTime(instance));
    int volume = (left > 0) ? 120 * left / PORT_SOUND_DEATH_MS : 0;

    mv->effect = (void *)tone(instance, (unsigned long)mv->effect, 19, 1000, volume);
    mv->effectTimer = tone(instance, mv->effectTimer, 20, 1030, volume);
}

/* The enemy goes (MON_CleanUp) */
void port_uncut_sound_end(Instance *instance)
{
    MonsterVars *mv = (MonsterVars *)instance->extraData;

    if ((mv->causeOfDeath == MONSTER_CAUSEOFDEATH_SOUND) && port_has_flag("-uncut"))
    {
        SndEndLoop((unsigned long)mv->effect);
        SndEndLoop(mv->effectTimer);

        mv->effect = NULL;
        mv->effectTimer = 0;
    }
}

int port_uncut_sound_shatters(Instance *instance)
{
    MonsterVars *mv = (MonsterVars *)instance->extraData;

    return (mv->causeOfDeath == MONSTER_CAUSEOFDEATH_SOUND) && port_has_flag("-uncut") && (mv->generalTimer < MON_GetTime(instance));
}

/* The release still has a source of Water (tower1) and one of Sunlight (skinnr1).
 * They are 159 and 609 above the floor, but their reach is 128. Raziel gets the reach
 * of the release's fires, and more height. The object keeps its own numbers, because
 * a monster in that zone dies (MONSENSE_SenseInstance). */
PhysObInteractProperties *port_uncut_source_reach(PhysObInteractProperties *source)
{
    static PhysObInteractProperties own;

    if (!(source->conditions & SOURCE_ELEMENTS) || !port_has_flag("-uncut"))
    {
        return source;
    }

    own = *source;
    own.engageXYDistance = 500;
    own.engageZMinDelta = -640;
    own.engageZMaxDelta = 640;
    own.engageYCone = 120;
    own.engageZCone = 90;

    return &own;
}

/* The release has a dark red placeholder for each of these elements in the Reaver's
 * tune data (0xBBGGRR). The glow is April's. April's blade was blue for each Reaver.
 * Here it has a pale core and a glow of its own colour, as the Fire Reaver has. The
 * lightning around Raziel's arm has the colours of the blade. */
void port_uncut_reaver_colors(Instance *reaver)
{
    static const unsigned long april[REAVER_LAST + 1][3] = {
        /*      glow      blade     blade glow */
        [3] = {0x089691, 0xE0F0F0, 0x10F0F0},  /* Sunlight: yellow */
        [4] = {0x721F18, 0xF0D0C0, 0xF04030},  /* Water: blue */
        [5] = {0x808080, 0xE0E0E0, 0xA0A0A0},  /* Stone: grey */
        [7] = {0x2D852F, 0xD0F0D0, 0x40F040},  /* Spirit: green */
        [8] = {0x721050, 0xF0C0E0, 0xF020A0},  /* Sound: purple */
    };
    ReaverTuneData *tune;
    int n;

    if (!port_has_flag("-uncut") || (reaver == NULL) || (reaver->data == NULL))
    {
        return;
    }

    tune = (ReaverTuneData *)reaver->data;

    for (n = REAVER_FIRST; n <= REAVER_LAST; n++)
    {
        if (n == 6)
        {
            continue;  /* the Fire Reaver has its own */
        }

        (&tune->spectralGlowColor)[n - 1] = april[n][0];
        (&tune->spectralInnerColor)[n - 1] = april[n][1];
        (&tune->spectralInnerGlowColor)[n - 1] = april[n][2];
    }
}
