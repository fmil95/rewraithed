/*
 * Blend Distances (the launcher's Game box, F10 in game): how the far edge of
 * the fog meets the background colour the frame is cleared to.
 *
 *  Original     as the game draws it, at 8 bits a channel: walls in the
 *               distance fogged almost but not quite fully can show as a flat
 *               shape a shade off the background (out5's doorways, Material
 *               realm).
 *  PSX Blend    as the PlayStation's 15-bit screen shows it: colours in the
 *               same 5-bit step as the background are drawn as it
 *               (port_fog_snap, port/psycross/psyx_port.cpp).
 *
 * GAMELOOP.c asks here each frame (port/fixups.cmake).
 */
#include "settings.h"

int port_fog_blend_psx(void)
{
    return port_settings.blendDistances == BLEND_PSX;
}
