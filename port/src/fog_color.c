/*
 * The fog's colour as the background shows it. The game clears the screen to
 * it rounded to the middle of a 5-bit step (MainRenderLevel, GAMELOOP.c), and
 * works out the colour of the opening to the next area from the one before
 * the rounding (GetFogColor, STREAM.c). Both ask here (port/fixups.cmake).
 */

/* 1 while the background is rounded: not at dawn and dusk, nor while shifting
 * realms */
int port_fog_rounded;

/* Black stays. */
long port_fog_round(long color)
{
    if (!port_fog_rounded || ((color & 0xF8F8F8) == 0))
    {
        return color;
    }

    return (color & 0xF8F8F8) | 0x40404;
}
