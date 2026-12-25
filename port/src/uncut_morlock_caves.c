/*
 * -uncut: the two caves beside the snow canyon, as in the prototypes of
 * February 1999. There mrlock1 has a third doorway, a cave mouth, to mrlock7
 * and mrlock8. The disc's rooms with these two names are others, behind city20.
 * This file writes into copies of the rooms:
 *
 *  - mrlock1 is that of February 4, the last one with the cave mouth. It has the
 *    disc's light, cameras, monsters, objects and birds, and February's long staff.
 *  - mrlock7 and mrlock8 are those of February 16, with their contents. A switch
 *    opens a grate, which shuts behind Raziel. When the Skinner of the sanctuary
 *    comes to the altar, the light kills it, and the Spirit Glyph appears
 *    (uncut_spirit.c). The light hurts Raziel too.
 *  - The sanctuary also has the health upgrade of the disc's mrlock8.
 *  - A wall closes city20's opening to the disc's mrlock7.
 *
 * The canyon beyond mrlock1 and the textures that the rooms show of each
 * other are in uncut_smokestack.c, which calls this file.
 */
#include <stdlib.h>
#include <string.h>

#include "uncut_routes.h"
#include "uncut_script.h"

#define STAFF_ID        6589    /* UniqueIDs (lost_levels.c, NEW_UNIQUE_ID): 6589, 6590 and 6620 to 6636 */
#define CAVE7_ID        6620
#define CAVE7_OBJECTS   7
#define CAVE8_ID        (CAVE7_ID + CAVE7_OBJECTS)

/* All of the disc's objects but the fire: its fireplace is where February has the
 * cave mouth. */
static const Content contents[] =
{
    { "sluagh", 1 }, { "ronin", 1 }, { "ronin", 2 }, { "raven", 1 }, { "portal", 1 },
    { "EAGGOT", 1 }, { "crow", 1 }, { "crow", 2 }, { "boldasd", 1 }, { "boldasd", 2 },
    { "boldasd", 3 }, { "boldasd", 4 }, { "boldasd", 5 }, { "boldasd", 6 }
};

static const char *const objects[] = { "boldasd", "crow", "portal", "raven", "ronin", "sluagh", "lSTAFF" };

static const Contents entrance =
{
    contents, COUNT(contents), objects, COUNT(objects), { -17641, -14831, -3337 }, STAFF_ID, 2
};
static const char *const cave7_objects[] = { "plswtch", "spldum" };
static const char *const cave8_objects[] = { "healthu", "hitme", "ISPIRIT", "skinner", "soul" };

enum { LOADED, BIRDS, SNOW, CROW_1, CROW_2, RAVEN, BIRD_PARTS };

/* The script that makes the crows fly and the raven look around */
static int add_birds(Drm *d, Drm *disc)
{
    static const Part part[BIRD_PARTS] =
    {
        { EVENT_ID_SIGNAL, NULL, -4, LOADED }, { EVENT_ID_EVENT, NULL, 4, BIRDS }, { EVENT_ID_EVENT, NULL, 1, SNOW },
        { EVENT_ID_INSTANCE, "crow", 1, CROW_1 }, { EVENT_ID_INSTANCE, "crow", 2, CROW_2 }, { EVENT_ID_INSTANCE, "raven", 1, RAVEN }
    };
    long from = find_event(disc, 4), ev;
    int index[BIRD_PARTS], i, ok;

    if ((from == 0) || ((ev = add_part_event(d, 4, part, BIRD_PARTS, index)) == 0))
    {
        return 0;
    }

    for (i = 0, ok = 1; ok && (i < disc->body[from + 4]); i++)
    {
        /* an action with no words does nothing */
        ok = (ptr(disc, ptr(disc, from + E_ACTIONS) + i * 4) == 0) || add_disc_scene(d, ev, disc, 4, i, part, COUNT(part), index, NULL, 0);
    }

    return ok;
}

/* mrlock7's second group is the grate. In a save of the disc's room, that group
 * can be a door that its puzzle hid. So the grate shows at each load. */
static int show_grate(Drm *d)
{
    enum { LOADED, GRATE, PARTS };
    static const short loaded[] = { IF, OBJ(LOADED), ATTR(ATTR_CROSSED), END, ENDIF }, show[] = { DO, OBJ(GRATE), ATTR(ATTR_UNHIDE), END, DONE };
    long ev = find_event(d, 2), unit = g32(d, L_UNIT_ID);
    int index[PARTS];

    if (ev == 0)
    {
        return 0;
    }

    index[LOADED] = event_object(d, ev, EVENT_ID_SIGNAL, -4, unit, 0);
    index[GRATE] = event_object(d, ev, EVENT_ID_TGROUP, 1, unit, 0);
    add_action(d, ev, loaded, COUNT(loaded), show, COUNT(show), index);

    return !d->bad;
}

/* --- the sanctuary --- */

/* The scene's animation of the Skinner. The disc's list has it at another place. */
#define FEBRUARY_DEATH  29
#define DISC_DEATH      28

/* The altar's objects wait out of sight until the scene (event 3). February's
 * script also hides them at each later load, and a glyph that Raziel left there
 * would be gone. So this happens only before the scene (event 1). The light
 * alone stays hidden. */
static int fit_altar(Drm *d)
{
    enum { LOADED, LIGHT, SCENE, PARTS };
    static const short light_off[] = { DO, OBJ(LIGHT), ATTR(ATTR_HIDE), NUM(1), SET, DONE };
    static const short before[] = { LOADED_WITH(LOADED, SCENE, 0, AND) }, after[] = { LOADED_WITH(LOADED, SCENE, 1, AND) };
    long scene = find_event(d, 1), load = find_event(d, 3), light = find_intro(d, "hitme", 0), unit = g32(d, L_UNIT_ID);
    long skinner = find_intro(d, "skinner", 0);
    int index[PARTS];
    short condition[COUNT(before)];

    if ((scene == 0) || (load == 0) || (light == 0) || (skinner == 0) || (d->body[scene + 4] != 1) || (d->body[load + 4] != 1))
    {
        return 0;
    }

    index[LOADED] = event_object(d, load, EVENT_ID_SIGNAL, -4, unit, 0);
    index[LIGHT] = event_object(d, load, EVENT_ID_INSTANCE, 0, unit, g32(d, light + 0x14));
    index[SCENE] = event_object(d, load, EVENT_ID_EVENT, 1, unit, 0);
    copy_words(condition, before, COUNT(before), index);
    set_script(d, load, E_CONDITIONS, 0, condition, COUNT(condition));
    add_action(d, load, after, COUNT(after), light_off, COUNT(light_off), index);

    {
        const int pose = event_object(d, scene, EVENT_ID_INSTANCE, 0, unit, g32(d, skinner + 0x14));
        const short old[] = { OBJ(pose), ATTR(ATTR_ANIMATE), ATTR(ATTR_ANIMATION), NUM(FEBRUARY_DEATH), SET };
        const short death[] = { OBJ(pose), ATTR(ATTR_ANIMATE), ATTR(ATTR_ANIMATION), NUM(DISC_DEATH), SET };
        const Edit edit = { old, COUNT(old), NULL, 0, death, COUNT(death) };

        return edit_script(d, scene, E_ACTIONS, 0, &edit, 1);
    }
}

/* The scene needs the Skinner alive or dead, but not gone. February's never comes
 * back. This one does when the room is loaded again, as many of the disc's do. */
static int keep_skinner(Drm *d)
{
    static const short again[] = { 9, 0, 0, 0 };    /* INICommand: comes back, end */
    long it = find_intro(d, "skinner", 0), data;
    int i;

    if ((it == 0) || (ptr(d, it + 0x30) != 0))
    {
        return 0;
    }

    data = append(d, sizeof(again));

    for (i = 0; i < COUNT(again); i++)
    {
        p16(d, data + i * 2, again[i]);
    }

    p32(d, it + 0x30, data);
    add_reloc(d, it + 0x30);

    return !d->bad;
}

/* The disc's health upgrade is behind the altar. It keeps its UniqueID, so a save
 * that has it already does not get it again. */
static int add_upgrade(Drm *d, Drm *disc)
{
    static const short at[3] = { -9224, 9222, 2810 };
    long last = g32(d, T(d) + 0x08) * INTRO_SIZE;

    return copy_object(d, grow_intros(d, 1) + last, disc, "healthu", 1, at);
}

/* city20's opening is the end of a passage, two tiles wide and three high, with
 * an arch at the top. The wall is just behind it and a tile larger on each side. */
static const Wall city_wall = { { 3852, 8949, -1424 }, 4, 5, 0, 0 };
static const short city_like[3] = { 5772, 8959, -144 };

int morlock_caves(Drm *mrlock1, Drm *mrlock7, Drm *mrlock8, Drm *city20, Drm *disc1, Drm *disc7, Drm *disc8)
{
    int i;

    /* The light first: the names and doorways do not change the corners. In the material
     * realm it stays February's. The disc's has the glow of the fire, which is gone. */
    if (!take_light(mrlock1, disc1, entrance.shift, 0) || !take_place(mrlock1, disc1, "mrlock1", &entrance, 1, 0) || !add_birds(mrlock1, disc1))
    {
        return 0;
    }

    for (i = 1; i <= 3; i++)        /* the snow and the camera at the room's two ends */
    {
        if (!take_script(mrlock1, disc1, i))
        {
            return 0;
        }
    }

    if (!keep_place(mrlock7, disc7, "mrlock7", CAVE7_ID, cave7_objects, COUNT(cave7_objects), 1) ||
        !keep_place(mrlock8, disc8, "mrlock8", CAVE8_ID, cave8_objects, COUNT(cave8_objects), 0) ||
        !show_grate(mrlock7) || !fit_altar(mrlock8) || !keep_skinner(mrlock8) || !add_upgrade(mrlock8, disc8))
    {
        return 0;
    }

    return link_doorway(mrlock1, 1, "hubb3", 2) && link_doorway(mrlock1, 3, "mrlock2", 4) && link_doorway(mrlock1, 10, "mrlock7", 11) &&
        link_doorway(mrlock7, 11, "mrlock1", 10) && link_doorway(mrlock7, 12, "mrlock8", 13) &&
        link_doorway(mrlock8, 13, "mrlock7", 12) &&
        close_doorway(city20, 14) && add_wall(city20, &city_wall, city_like, 7);
}
