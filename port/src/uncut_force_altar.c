/*
 * -uncut: the first place of the Force Glyph's altar. In February the altar is in
 * the Drowned Abbey, under water, behind a pipe that starts in aluka7. Raziel turns
 * its three obelisks with the force, while he swims. The retail game has the same
 * room dry and outside the Abbey (out15, behind a gate in out5), where he pushes
 * them by hand. The pipe leads to a hall there (aluka40).
 *
 *  - aluka40 is only the pipe. Its hall goes, with the hall's enemies.
 *  - out15 is behind the pipe, with its light, its beams and the glyph's scene. It
 *    turns by a quarter and is under water. A shot of the force starts each obelisk.
 *  - The hall's energy upgrade and its portal to the material realm are in out15.
 *  - out5 has February's rock in the gate's place.
 *
 * Called from uncut_routes.c.
 */
#include <string.h>

#include "uncut_routes.h"
#include "uncut_script.h"

enum { ALUKA40, OUT15, OUT5, ALUKA7, FEBRUARY_OUT5, FILES };

#define PIPE_DOORWAY    54      /* aluka40's new one */
#define ALTAR_DOORWAY   3       /* out15's. In the retail game it leads to out14 */
#define GATE_DOORWAY    2       /* out5's, to out14 */

#define PIPE_END        7570    /* a ring of the pipe that no face crosses. The hall starts there */
#define HALL_FACES      1582
#define RIM_FAR         330     /* the pipe's arch is up to this much higher than the altar's */

static const short altar_shift[3] = { 8668, -3609, 0 };     /* from the turned out15 to its place at aluka40 */

static int open_pipe(Drm *d, Drm *altar)
{
    static const short low[3] = { -0x8000, -0x8000, -0x8000 }, high[3] = { PIPE_END + 1, 0x7FFF, 0x7FFF };
    static const short corner[4][3] = { { PIPE_END, 3330, 0 }, { PIPE_END, 3330, 2240 }, { PIPE_END, 1410, 2240 }, { PIPE_END, 1410, 0 } };
    static const char *const objects[] = { "waterfx" };

    if ((drop_faces(d, low, high) != HALL_FACES) || !add_trigger(d, corner, PIPE_DOORWAY) || !link_doorway(d, PIPE_DOORWAY, "out15", ALTAR_DOORWAY) ||
        !link_doorway(altar, ALTAR_DOORWAY, "aluka40", PIPE_DOORWAY) || !fit_rim(d, PIPE_DOORWAY, altar, altar_shift, RIM_FAR) ||
        !fit_doorway(d, PIPE_DOORWAY, PIPE_DOORWAY, altar, ALTAR_DOORWAY, altar_shift) || !join_light(d, PIPE_DOORWAY, altar, ALTAR_DOORWAY, RIM_FAR))
    {
        return 0;
    }

    hold_rim(d, PIPE_DOORWAY, RIM_SLACK);

    /* the hall's objects: nothing of them is in the pipe */
    p32(d, T(d) + 0x08, 0);
    p32(d, 0x78, 0);
    name_objects(d, objects, COUNT(objects));

    return !d->bad;
}

/* --- the altar's objects --- */

/* A save has the places of these, and the room is turned now. So they get UniqueIDs
 * that no save has. Nobody can kill them, so they need no place in the save's list of
 * the dead. The obelisks keep theirs: a save has only how far they are. */
#define FIRST_ID        6663

static int renumber_objects(Drm *d)
{
    static const struct { const char *name; int num; } object[] =
    {
        { "mobelis", 1 }, { "mobelis", 2 }, { "mobelis", 3 }, { "gforce", 1 }, { "gforce", 2 }, { "gforce", 3 }, { "eaggotr", 1 }
    };
    int i;

    for (i = 0; i < COUNT(object); i++)
    {
        long it = find_intro(d, object[i].name, object[i].num);

        if ((it == 0) || !renumber_intro(d, g32(d, it + 0x14), FIRST_ID + i))
        {
            return 0;
        }
    }

    return 1;
}

/* The upgrade and the portal keep their UniqueIDs. So he gets the upgrade one time,
 * also with a save from the hall (SAVE_HasSavedIntro in fixups.cmake). */
static int take_guests(Drm *d, Drm *hall)
{
    static const ObjectCopy guest[] = { { "eaggotu", 0, 0, 0, { -7100, 3600, 0 } }, { "wportal", 0, 0, 0, { -7100, 8360, 0 } } };

    if (!copy_objects(d, hall, guest, COUNT(guest), NULL))
    {
        return 0;
    }

    add_object_name(d, "eaggotu");
    add_object_name(d, "wportal");
    add_object_name(d, "waterfx");

    return !d->bad;
}

/* Actions 0 to 2 of event 1 move an obelisk when he pushes its handle (mobelis). A
 * shot starts them now, as in February. He stays where he swims. */
static int shoot_obelisks(Drm *d)
{
    static const short place[] = { PLAYER, ATTR(ATTR_SETPOSITION) }, facing[] = { PLAYER, ATTR(ATTR_SETROTATION) }, push[] = { PLAYER, ATTR(ATTR_SETACTION), NUM(1) };
    static const Edit stay[] = { { place, COUNT(place), NULL, 0, NULL, 0 }, { facing, COUNT(facing), NULL, 0, NULL, 0 }, { push, COUNT(push), NULL, 0, NULL, 0 } };
    long ev = find_event(d, 1);
    int i;

    for (i = 0; i < 3; i++)
    {
        long handle = find_intro(d, "mobelis", i + 1), obelisk = find_intro(d, "obelisk", i + 1), unit = g32(d, L_UNIT_ID);

        if ((ev == 0) || (handle == 0) || (obelisk == 0) || (d->body[ev + 4] < 3))
        {
            return 0;
        }

        {
            const short pushed[] = { OBJ((short)event_object(d, ev, EVENT_ID_INSTANCE, 0, unit, g32(d, handle + 0x14))), ATTR(ATTR_INTERACTED) };
            const short shot[] = { OBJ((short)event_object(d, ev, EVENT_ID_INSTANCE, 0, unit, g32(d, obelisk + 0x14))), ATTR(ATTR_FORCED), NUM(1), AND };
            const Edit starts = { pushed, COUNT(pushed), NULL, 0, shot, COUNT(shot) };

            if (!edit_script(d, ev, E_CONDITIONS, i, &starts, 1) || !edit_script(d, ev, E_ACTIONS, i, stay, COUNT(stay)))
            {
                return 0;
            }
        }
    }

    return 1;
}

/* --- textures --- */

#define PIPE            ((1 << ALUKA40) | (1 << OUT15))
#define ALTAR           (1 << OUT15)
#define WALL            (1 << FEBRUARY_OUT5)

/* Three of the altar's pictures are where the pipe or its colours are. The first
 * one moves by itself. No block gets February's: out5's block has them all. */
static const ImageMove moves[] =
{
    { 416, 192, 64, 64, 0, 256, 94, 208, 128, 192, 139, PIPE, ALTAR },
    { 176, 128, 64, 64, 0, 256, 245, 208, 0, 192, 137, PIPE, ALTAR },
    { 176, 192, 64, 64, 0, 256, 244, 208, 64, 192, 138, PIPE, ALTAR },
    { 16, 128, 64, 64, 0, 0, 250, 80, 0, 256, 65, 0, WALL },
    { 48, 0, 64, 64, 0, 0, 253, 256, 172, 272, 239, 0, WALL },
    { 48, 64, 64, 64, 0, 0, 252, 320, 128, 256, 103, 0, WALL },
    { 48, 192, 64, 64, 0, 32, 234, 64, 128, 272, 252, 0, WALL },
    { 64, 0, 64, 64, 0, 0, 248, 64, 192, 272, 243, 0, WALL },
    { 64, 64, 64, 64, 0, 32, 237, 80, 64, 256, 64, 0, WALL },
    { 64, 128, 64, 64, 0, 32, 234, 288, 192, 272, 252, 0, WALL },
    { 64, 192, 64, 64, 0, 0, 239, 384, 64, 272, 238, 0, WALL },
    { 96, 64, 64, 64, 0, 0, 238, 256, 108, 272, 240, 0, WALL },
    { 344, 64, 64, 64, 0, 32, 233, 296, 128, 256, 97, 0, WALL },
    { 360, 0, 64, 64, 0, 0, 247, 296, 64, 256, 98, 0, WALL },
    { 496, 128, 64, 64, 0, 0, 251, 384, 128, 256, 106, 0, WALL },
    { 496, 192, 64, 64, 0, 0, 254, 160, 0, 272, 251, 0, WALL }
};

/* what the moving picture shows, one after the other */
static const SharedImage frames[] =
{
    { OUT15, 1 << ALUKA40, 96, 64, 16, 126, 192, 135, 16 },
    { OUT15, 1 << ALUKA40, 160, 65, 16, 126, 192, 136, 16 }
};

/* The pipe and the altar have one block: the hall's pictures are gone, so there is
 * room for all. 1, or 0. */
static int join_blocks(Drm *altar, LinkRoom *room)
{
    long list = ptr(altar, T(altar) + T_ANIMATED), picture = (list != 0) ? ptr(altar, list + 4) : 0;

    if ((picture == 0) || (g32(altar, list) != 1) || (g16(altar, picture) != moves[0].x + BLOCK_W) || (g16(altar, picture + 2) != moves[0].y) ||
        (g16(altar, picture + 8) != moves[0].clutX + BLOCK_W) || (g16(altar, picture + 10) != moves[0].clutY) ||
        !move_images(room, FILES, moves, COUNT(moves)) || !copy_images(altar, room[OUT15].image, room[ALUKA40].image))
    {
        return 0;
    }

    p16(altar, picture, moves[0].toX + BLOCK_W);
    p16(altar, picture + 2, moves[0].toY);
    p16(altar, picture + 8, moves[0].toClutX + BLOCK_W);
    p16(altar, picture + 10, moves[0].toClutY);
    share_images(room, frames, COUNT(frames));
    memcpy(room[OUT15].image, room[ALUKA40].image, CRM_SIZE);

    return !altar->bad;
}

/* --- out5 --- */

#define GATE_FACES      20

/* February's rock is in the gate's place: 1, or 0. The gate goes first: a light shines on it, which must not be on the rock. */
static int close_gate(Drm *d, Drm *february)
{
    static const short gate_low[3] = { 7613, 5477, -4717 }, gate_high[3] = { 9535, 5479, -3435 };
    static const short low[3] = { 6200, 4500, -4900 }, high[3] = { 10600, 6700, -2100 };
    static const int february_shift[3] = { -9360, -1399, 1363 };

    return (drop_faces(d, gate_low, gate_high) == GATE_FACES) && take_faces(d, february, low, high, february_shift) && close_doorway(d, GATE_DOORWAY);
}

/* --- all of it --- */

/* NULL, or what is not as expected */
static const char *change_rooms(Drm *level, LinkRoom *room, Bank *sounds)
{
    Drm *altar = &level[OUT15];
    long flags = g32(altar, L_UNIT_FLAGS);

    (void)sounds;

    room[FEBRUARY_OUT5].level = &level[FEBRUARY_OUT5];      /* its pictures move */
    room[FEBRUARY_OUT5].some = 1;

    if (!join_blocks(altar, room))
    {
        return "the textures are not as expected";
    }

    take_water(altar, &level[ALUKA7]);
    p32(altar, L_UNIT_FLAGS, flags | g32(altar, L_UNIT_FLAGS));     /* it is still a glyph's room */

    if ((turn_room(altar) != NULL) || !renumber_objects(altar) || !shoot_obelisks(altar) || !take_guests(altar, &level[ALUKA40]))
    {
        return "the altar in out15 is not as expected";
    }

    if (!open_pipe(&level[ALUKA40], altar))
    {
        return "the pipe in aluka40 is not as expected";
    }

    if (!close_gate(&level[OUT5], &level[FEBRUARY_OUT5]))
    {
        return "the gate of out5 is not as expected";
    }

    return NULL;
}

const Route force_altar_route =
{
    {
        { "aluka40", NULL, NULL, NEW_LEVEL | NEW_BLOCK },
        { "out15", NULL, NULL, NEW_LEVEL | NEW_BLOCK, "al" },
        { "out5", NULL, NULL, NEW_LEVEL },
        { "aluka7", NULL, NULL, READ_LEVEL },
        { "out5", NULL, FEBRUARY_16, READ_LEVEL | READ_BLOCK }
    },
    FILES, change_rooms
};
