/*
 * -uncut: the Spirit Forge in the Human Citadel. The retail disc has a plain
 * hall in its place (city4). This file writes into a copy of the forge's room
 * from the Lost Levels:
 *
 *  - Its doorway has no signal and no portal there. It leads to city3 again,
 *    whose doorway is still in its place.
 *  - The scene's place and cameras are those of the February 16 prototype. The
 *    later builds have them far outside the room, so the scene could not start.
 *  - The scene starts as the Water Forge's and the Sunlight Forge's do. Raziel
 *    needs the Soul Reaver and the material realm. He stands at the forge and
 *    presses the action button. The scene has their voice, and gives the Spirit
 *    Reaver (uncut_content.c).
 *  - The hall's enemies, portal and energy upgrade with its scene come from the
 *    disc's city4. The Fire Forge's health recharger is there too.
 *  - Both rooms show each other's textures (uncut_link.c).
 *
 * Called from uncut_routes.c.
 */
#include <stdlib.h>
#include <string.h>

#include "uncut_routes.h"
#include "uncut_script.h"

enum { CITY4, CITY3, DISC, PROTOTYPE, FIRE_FORGE, FILES };

#define FIRST_ID        6637    /* UniqueIDs (lost_levels.c, NEW_UNIQUE_ID): the Lost Levels' six objects, then the recharger */
#define OWN_OBJECTS     6
#define DOORWAY         9
#define FORGE_VOICE     395     /* as in the Water Forge (lost_levels.c). Only the first forge speaks (port_uncut_forge_voice) */
#define SCENE_TIME      330     /* the last wait, for the voice: with the others the 381 frames of the Water Forge */
#define UPGRADE         2       /* the event of the upgrade's scene. The disc has it as event 1 */
#define VOICES_UNIT     -9233   /* its event 1 remembers what Raziel has said */

/* An object that joins the room. `at` is its place on the forge's floor, or 0
 * for the disc's place. */
typedef struct
{
    short file;
    const char *name;
    short num;
    short at[3];
} Guest;

/* The disc's flames stay away: they burn on brackets that this room does not have. */
static const Guest guests[] =
{
    { FIRE_FORGE, "healthr", 1, { -11250, 15000, -1273 } },
    { DISC, "portal", 1, { 0 } }, { DISC, "sluagh", 1, { 0 } }, { DISC, "sluagh", 2, { -9300, 16529, -1193 } }, { DISC, "sluagh", 3, { 0 } },
    { DISC, "hunter", 1, { 0 } }, { DISC, "hunter", 2, { 0 } }, { DISC, "eaggotu", 0, { 0 } }, { DISC, "marker", 2, { 0 } },
    { DISC, "campath", 5, { 0 } }, { DISC, "campath", 6, { 0 } }
};

static const char *const guest_objects[] = { "eaggotu", "fthrow", "healthr", "hunter", "portal", "sluagh" };

static int add_guests(Drm *level)
{
    Drm *d = &level[CITY4];
    long it = g32(d, T(d) + 0x08) * INTRO_SIZE;
    int i;

    it += grow_intros(d, COUNT(guests));

    for (i = 0; i < COUNT(guests); i++, it += INTRO_SIZE)
    {
        const Guest *g = &guests[i];

        if (!copy_object(d, it, &level[g->file], g->name, g->num, g->at))
        {
            return 0;
        }

        if (g->file != DISC)        /* the Fire Forge has the recharger's ID */
        {
            p32(d, it + 0x14, FIRST_ID + OWN_OBJECTS);
        }
    }

    for (i = 0; i < COUNT(guest_objects); i++)
    {
        add_object_name(d, guest_objects[i]);
    }

    return !d->bad;
}

/* the scene's place and its two cameras are the prototype's */
static int place_scene(Drm *d, Drm *prototype)
{
    static const struct { const char *name; short num; } parts[] = { { "marker", 1 }, { "campath", 1 }, { "campath", 2 } };
    static const short same[3] = { 0 };
    int i;

    for (i = 0; i < COUNT(parts); i++)
    {
        long it = find_intro(d, parts[i].name, parts[i].num), id = g32(d, it + 0x14);

        if ((it == 0) || !copy_object(d, it, prototype, parts[i].name, parts[i].num, same))
        {
            return 0;
        }

        p32(d, it + 0x14, id);
    }

    return !d->bad;
}

/* The scene (event -1) says the forges' line and gives the reaver. The event that
 * starts it (1) gave the reaver before the scene. Now it asks for the Soul Reaver
 * and the material realm. */
static int fit_scene(Drm *d)
{
    static const short wipe[] = { GAME, ATTR(ATTR_SCREENWIPE) }, look[] = { TIMER(50) }, voice[] = { VOICE(FORGE_VOICE), TIMER(50) };
    static const short strikes[] = { PLAYER, ATTR(ATTR_ANIMATE), ATTR(ATTR_START) }, wait[] = { TIMER(150) }, end[] = { ENDIF };
    static const short give[] = { PLAYER, ATTR(ATTR_ENABLEABILITY), NUM(16), SET };
    static const short longer[] = { PLAYER, ATTR(ATTR_ENABLEABILITY), NUM(16), SET, TIMER(SCENE_TIME) };
    static const short with_reaver[] = { PLAYER, ATTR(ATTR_ABILITY), NUM(3), AND, PLAYER, ATTR(ATTR_MATERIAL), NUM(1), AND, ENDIF };
    static const Edit scene[] =
    {
        { wipe, COUNT(wipe), NULL, 0, KEEP }, { look, COUNT(look), NULL, 0, voice, COUNT(voice) },
        { strikes, COUNT(strikes), NULL, 0, KEEP }, { wait, COUNT(wait), NULL, 0, longer, COUNT(longer) }
    };
    static const Edit action[] = { { give, COUNT(give), NULL, 0, NULL, 0 } }, condition[] = { { end, COUNT(end), NULL, 0, with_reaver, COUNT(with_reaver) } };
    long plays = find_event(d, -1), start = find_event(d, 1);

    return (plays != 0) && (start != 0) && (d->body[plays + 4] == 1) && (d->body[start + 4] == 1) &&
        edit_script(d, plays, E_ACTIONS, scene, COUNT(scene)) && edit_script(d, start, E_ACTIONS, action, COUNT(action)) &&
        edit_script(d, start, E_CONDITIONS, condition, COUNT(condition));
}

/* the disc's scene of the first energy upgrade */
static int add_upgrade_scene(Drm *d, Drm *disc)
{
    static const Part part[] =
    {
        { EVENT_ID_EVENT, NULL, 1, 0, VOICES_UNIT }, { EVENT_ID_INSTANCE, "eaggotu", 0, 1 }, { EVENT_ID_INSTANCE, "marker", 2, 2 },
        { EVENT_ID_INSTANCE, "campath", 5, 3 }, { EVENT_ID_INSTANCE, "campath", 6, 4 }
    };
    int index[COUNT(part)];
    long ev = add_part_event(d, UPGRADE, part, COUNT(part), index);

    return (ev != 0) && add_disc_scene(d, ev, disc, 1, 0, part, COUNT(part), index, NULL, 0) && !d->bad;
}

/* --- textures --- */

#define C4              (1 << CITY4)
#define C3              (1 << CITY3)

/* The forge's images get 16 colours. Their new places are free in both blocks. */
static const ImageMove moves[] =
{
    { 16, 0, 64, 63, 1, 256, 253, 0, 63, 224, 252, C3 | C4, C4 },
    { 48, 0, 64, 63, 1, 256, 253, 352, 63, 128, 252, C3 | C4, C4 },
    { 80, 0, 64, 63, 1, 256, 253, 304, 0, 224, 253, C3 | C4, C4 },
    { 112, 0, 64, 15, 1, 32, 255, 384, 63, 240, 254, C3 | C4, C4 },
    { 152, 0, 64, 127, 1, 32, 255, 160, 0, 240, 253, C3 | C4, C4 },
    { 184, 0, 64, 127, 1, 256, 251, 320, 126, 416, 252, C3 | C4, C4 },
    { 216, 0, 64, 127, 1, 32, 255, 272, 0, 272, 252, C3 | C4, C4 },
    { 248, 0, 64, 127, 1, 0, 254, 336, 0, 240, 252, C3 | C4, C4 },
    { 280, 0, 64, 127, 1, 256, 251, 432, 0, 480, 254, C3 | C4, C4 },
    { 312, 0, 128, 63, 1, 256, 251, 128, 189, 384, 252, C3 | C4, C4 },
    { 376, 0, 64, 63, 1, 0, 253, 368, 126, 160, 252, C3 | C4, C4 },
    { 408, 0, 64, 63, 1, 256, 253, 288, 0, 176, 252, C3 | C4, C4 },
    { 440, 0, 64, 63, 1, 256, 253, 352, 0, 416, 255, C3 | C4, C4 },
    { 472, 0, 64, 63, 1, 256, 253, 272, 189, 480, 255, C3 | C4, C4 },
    { 112, 15, 64, 63, 1, 256, 253, 16, 0, 496, 252, C3 | C4, C4 },
    { 0, 63, 64, 63, 1, 0, 254, 368, 189, 320, 253, C3 | C4, C4 },
    { 32, 63, 64, 63, 1, 256, 251, 32, 0, 128, 253, C3 | C4, C4 },
    { 64, 63, 64, 63, 1, 256, 253, 256, 63, 144, 252, C3 | C4, C4 },
    { 312, 63, 64, 63, 1, 0, 252, 224, 0, 256, 252, C3 | C4, C4 },
    { 344, 63, 64, 63, 1, 256, 253, 384, 0, 400, 252, C3 | C4, C4 },
    { 376, 63, 64, 63, 1, 256, 253, 240, 0, 496, 253, C3 | C4, C4 },
    { 408, 63, 64, 63, 1, 256, 253, 256, 0, 384, 253, C3 | C4, C4 }
};

/* city3's images stay, and are in the forge's block too */
static const SharedImage copies[] =
{
    { CITY3, C4, 48, 0, 16, 64, 432, 254, 16 },
    { CITY3, C4, 368, 0, 16, 64, 80, 218, 16 },
    { CITY3, C4, 192, 128, 16, 64, 416, 206, 16 },
    { CITY3, C4, 464, 128, 16, 64, 80, 216, 16 },
    { CITY3, C4, 352, 192, 16, 64, 80, 217, 16 },
    { CITY3, C4, 464, 192, 16, 64, 416, 207, 16 }
};

/* NULL, or what is not as expected */
static const char *change_rooms(Drm *level, LinkRoom *room, Bank *sounds)
{
    static const short corner[3] = { -8959, 8960, 1279 };
    Drm *d = &level[CITY4];

    (void)sounds;

    if (!number_trigger(d, corner, DOORWAY) || !link_doorway(d, DOORWAY, "city3", 10))
    {
        return "the doorway of city4 is not as expected";
    }

    if ((g32(d, T(d) + 0x08) != OWN_OBJECTS) || !renumber_intros(d, FIRST_ID) || !place_scene(d, &level[PROTOTYPE]) || !add_guests(level))
    {
        return "the contents of city4 are not as expected";
    }

    if (!fit_scene(d) || !add_upgrade_scene(d, &level[DISC]))
    {
        return "the scenes of city4 are not as expected";
    }

    if (!move_images(room, FILES, moves, COUNT(moves)))
    {
        return "the textures of city4 are not as expected";
    }

    share_images(room, copies, COUNT(copies));

    return NULL;
}

const Route spirit_forge_route =
{
    {
        { "city4", NULL, LOST, NEW_LEVEL | NEW_BLOCK },
        { "city3", NULL, NULL, READ_LEVEL | NEW_BLOCK },
        { "city4", NULL, NULL, READ_LEVEL },
        { "city4", NULL, FEBRUARY_16, READ_LEVEL },
        { "aluka47", NULL, NULL, READ_LEVEL }
    },
    FILES, change_rooms
};
