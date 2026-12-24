/*
 * -uncut: the plain force that Raziel starts with, and the amplified force that
 * Turel's soul gives.
 *
 * The plain force pushes an enemy back and does no damage. The amplified force
 * does the retail game's damage, throws the enemy three times as fast, and
 * opens the doors that ask for it. The Soul Reaver's projectiles follow the
 * same rules.
 *
 * Also the end of a projectile that something absorbs (Turel's, and the bolt of
 * Raziel's possession), and the speed of a force field's pulse above 30 FPS.
 *
 * Changes razLaunchForce (RAZLIB.c), MON_DefaultMessageHandler (MONMSG.c) and
 * EVENT_GetTGroupValue (EVENT.c).
 *
 * Called from PhysObGetWeapon, GetPhysObCollisionType and CheckForceCollision
 * (PHYSOBS.c), CollideReaverProjectile (REAVER.c), FX_StartInstanceEffect
 * and FX_DrawFField (FX.c) and RONINBSS_Message (roninbss.c) (fixups).
 */
#include "uncut_force.h"
#include "Game/COLLIDE.h"
#include "Game/GAMELOOP.h"
#include "Game/INSTANCE.h"
#include "Game/PHYSOBS.h"

extern GameTracker gameTrackerX;

int port_has_flag(const char *name);  /* pc_main.c */
int port_hud_ticks(void);             /* gpu_hooks.c */

int port_uncut_force_amplified(void)
{
    return port_has_flag("-uncut") && ((INSTANCE_Query(gameTrackerX.playerInstance, queryRazielAbilities) & ABILITY_AMPLIFIED_FORCE) != 0);
}

int port_uncut_force_plain(void)
{
    return port_has_flag("-uncut") && !port_uncut_force_amplified();
}

PhysObWeaponAttributes *port_uncut_force_weapon(Instance *instance, PhysObWeaponAttributes *weapon)
{
    static PhysObWeaponAttributes own;

    /* the enemies' projectiles have the same record */
    if ((weapon == NULL) || (instance->parent != gameTrackerX.playerInstance))
    {
        return weapon;
    }

    own = *weapon;

    if (port_uncut_force_plain())
    {
        own.Damage = 0;
    }
    else if (port_uncut_force_amplified())
    {
        /* the push of the April 14, 1999 prototype's amplified projectile */
        own.knockBackDistance = 600;
        own.knockBackFrames = 6;
    }
    else
    {
        return weapon;
    }

    return &own;
}

int port_uncut_force_throw(void)
{
    if (port_uncut_force_plain())
    {
        return 0;
    }

    /* 100 is the retail game's. The amplified push is three times as long too. */
    return port_uncut_force_amplified() ? 300 : 100;
}

int port_uncut_force_ripples(Instance *instance)
{
    return (instance->parent != gameTrackerX.playerInstance) || (CheckPhysObFamily(instance, 7) == 0) ||
           (((evObjectBirthProjectileData *)instance->extraData)->joint != 0) || !port_uncut_force_plain();
}

void port_uncut_absorb(Instance *instance, int time, Instance *Force, int node)
{
    PhysObData *Data;
    PhysObWeaponAttributes *weapon;

    weapon = PhysObGetWeapon(instance);

    if (weapon != NULL)
    {
        COLLIDE_SegmentCollisionOff(instance, weapon->LeftHandSphere);
        COLLIDE_SegmentCollisionOff(instance, weapon->RightHandSphere);
        COLLIDE_SegmentCollisionOff(instance, weapon->ThrowSphere);
    }

    Data = (PhysObData *)instance->extraData;

    /* ExecuteGravitate draws it to Force and scales it down to nothing. Its
     * own speed would take it off that line. */
    Data->Mode = (Data->Mode & ~0x10) | 0x24000;

    instance->xVel = instance->yVel = instance->zVel = 0;

    Data->Force = Force;

    Data->LinkNode = node;

    /* one step a frame */
    Data->Steps = time / gameTrackerX.timeMult;
    Data->Step = 0;
}

int port_uncut_field_ticks(void)
{
    return port_has_flag("-uncut") ? port_hud_ticks() : 1;
}
