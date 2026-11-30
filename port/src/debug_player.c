/*
 * Development aids about Raziel, for native/debug_capture.c (which cannot
 * include the game's headers next to <windows.h>).
 *
 * port_player_state: a line with the area, Raziel's position and facing, and
 * whether a cutscene is on, written beside each recorded frame.
 *
 * REWRAITHED_TEST_TP="frame,x,y,z,rotz[,area]": at that frame, put Raziel at
 * (x, y, z) in the area (the "local" position of a recording) facing rotz,
 * for automated runs that need him somewhere in
 * particular (only if he is in that area, when one is given).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common.h"
#include "Game/CAMERA.h"

extern GameTracker gameTrackerX;

/* An area is moved in the world to line up with the one it is reached from
 * (STREAM_ConnectStream's RelocateLevel), so a world position differs from
 * one visit to the next. Its terrain keeps the total move in each BSP tree's
 * globalOffset: positions here are relative to that, the same every time. */
static int area_offset(Instance *player, long *ox, long *oy, long *oz)
{
    StreamUnit *unit = STREAM_GetStreamUnitWithID(player->currentStreamUnitID);

    if ((unit == NULL) || (unit->level == NULL) || (unit->level->terrain == NULL) ||
        (unit->level->terrain->numBSPTrees <= 0))
    {
        return 0;
    }

    *ox = unit->level->terrain->BSPTreeArray[0].globalOffset.x;
    *oy = unit->level->terrain->BSPTreeArray[0].globalOffset.y;
    *oz = unit->level->terrain->BSPTreeArray[0].globalOffset.z;

    return 1;
}

void port_player_state(char *buf, int size)
{
    Instance *player = gameTrackerX.playerInstance;
    long ox = 0, oy = 0, oz = 0;

    if (player == NULL)
    {
        snprintf(buf, size, "%s no player", gameTrackerX.baseAreaName);
        return;
    }

    area_offset(player, &ox, &oy, &oz);

    snprintf(buf, size, "%s local %ld,%ld,%ld rotz %d world %d,%d,%d unit %ld control %s camera %ld",
        gameTrackerX.baseAreaName, player->position.x - ox, player->position.y - oy, player->position.z - oz,
        player->rotation.z, player->position.x, player->position.y, player->position.z,
        (long)player->currentStreamUnitID, (gameTrackerX.gameFlags & 0x10) ? "off" : "on", (long)theCamera.mode);
}

void port_test_teleport(int frame)
{
    const char *tp = getenv("REWRAITHED_TEST_TP");
    Instance *player = gameTrackerX.playerInstance;
    char area[32];
    int f, x, y, z, r, n;

    if ((tp == NULL) || (player == NULL))
    {
        return;
    }

    area[0] = 0;
    n = sscanf(tp, "%d,%d,%d,%d,%d,%31s", &f, &x, &y, &z, &r, area);

    if ((n < 5) || (frame != f))
    {
        return;
    }

    if ((area[0] != 0) && (_stricmp(area, gameTrackerX.baseAreaName) != 0))
    {
        printf("[rewraithed] teleport skipped: in %s, not %s\n", gameTrackerX.baseAreaName, area);
        return;
    }

    {
        long ox = 0, oy = 0, oz = 0;

        area_offset(player, &ox, &oy, &oz);

        player->position.x = (short)(x + ox);
        player->position.y = (short)(y + oy);
        player->position.z = (short)(z + oz);
        player->rotation.z = (short)r;

        /* where it was a moment ago too, or the collision sends it back */
        player->oldPos = player->position;
    }

    printf("[rewraithed] teleported to %d,%d,%d (in the area)\n", x, y, z);
}
