/* uncut_spirit_forge.c: the forge's contents, its scene and that of the energy
 * upgrade, and its place for each texture. The file is included, for its static
 * functions and its table. */
#include "../../src/uncut_spirit_forge.c"
#include "../common/check.h"
#include "../common/small_room.h"
#include "../common/image_moves.h"

/* the Lost Levels' room, whose scene is far outside it */
static const SmallObject own_object[] =
{
    { "raziel", 0, 50, { 0 }, 0 }, { "mforge", 0, 1433, { 0 }, 0 }, { "marker", 1, 1429, { -26000, -23000, -2560 }, 0 }, { "hostfor", 0, 1432, { 0 }, 0 },
    { "campath", 2, 1431, { -26000, -23000, 0 }, 1 }, { "campath", 1, 1430, { -26000, -25000, 0 }, 1 }
};
static const SmallObject prototype_object[] =
{
    { "marker", 1, 5387, { -10200, 21100, -1280 }, 0 }, { "campath", 2, 5389, { -10200, 21200, -1100 }, 1 }, { "campath", 1, 5388, { -11200, 21900, -600 }, 1 }
};
static const SmallObject disc_object[] =
{
    { "sluagh", 3, 2222, { -10250, 18371, -1193 }, 0 }, { "sluagh", 2, 2223, { -8618, 16529, -1193 }, 0 }, { "sluagh", 1, 2224, { -11767, 16578, -1193 }, 0 },
    { "portal", 1, 2226, { 1, 2, 3 }, 0 }, { "marker", 2, 2219, { 4, 5, 6 }, 0 }, { "hunter", 2, 2227, { 7, 8, 9 }, 0 }, { "hunter", 1, 2228, { 1, 1, 1 }, 0 },
    { "flamec", 4, 2229, { 0, 0, -745 }, 0 }, { "flamec", 3, 2230, { 0, 0, -745 }, 0 }, { "flamec", 2, 2231, { 0, 0, -745 }, 0 }, { "flamec", 1, 2232, { 0, 0, -745 }, 0 },
    { "eaggotu", 0, 2218, { 2, 2, 2 }, 0 }, { "campath", 6, 2221, { 3, 3, 3 }, 1 }, { "campath", 5, 2220, { 4, 4, 4 }, 1 }
};
static const SmallObject fire_object[] = { { "healthr", 1, 6376, { 700, 700, -80 }, 0 } };

static const SmallRoom plan[FILES] =
{
    [CITY4] = { "city4", 0, NULL, 0, own_object, COUNT(own_object), 1, 0 },
    [DISC] = { "city4", 0, NULL, 0, disc_object, COUNT(disc_object), 1, 0 },
    [PROTOTYPE] = { "city4", 156, NULL, 0, prototype_object, COUNT(prototype_object), 0, 0 },
    [FIRE_FORGE] = { "aluka47", 0, NULL, 0, fire_object, COUNT(fire_object), 0, 0 }
};

static Drm level[FILES];

enum { WITHOUT_NOTHING, WITHOUT_WIPE, WITHOUT_STRIKE, WITHOUT_WAIT, WITHOUT_GIFT };

/* a scene of the test's own, with the statements that the builder looks for: event 1 gives the reaver and calls event -1 */
static void add_forge(Drm *d, int without)
{
    static const short here[] = { IF, VARIABLE(1, 0), NUM(0), AND, GAME, ATTR(ATTR_KEYPAD), NUM(32), AND, OBJ(0), ATTR(ATTR_HIDE), NUM(5), AND, ENDIF };
    const short begin[] = { DO, PLAYER, ATTR(ATTR_ENABLEABILITY), NUM((without == WITHOUT_GIFT) ? 5 : 16), SET, CALL(2), VARIABLE(1, 0), NUM(1), SET, DONE };
    const short scene[] = { DO, PLAYER, ATTR(ATTR_STOPCONTROL), END, GAME, ATTR((without == WITHOUT_WIPE) ? ATTR_TIMER : ATTR_SCREENWIPE), 11, -1, END, TIMER(50),
        PLAYER, ATTR(ATTR_ANIMATE), ATTR((without == WITHOUT_STRIKE) ? ATTR_STOP : ATTR_START), END, TIMER((without == WITHOUT_WAIT) ? 140 : 150), TIMER(1), DONE };
    long ev = add_event(d, -1), unit = g32(d, L_UNIT_ID);

    add_action(d, ev, NULL, 0, scene, COUNT(scene), NULL);
    ev = add_event(d, 1);
    event_object(d, ev, EVENT_ID_INSTANCE, 0, unit, 1429);
    event_object(d, ev, EVENT_ID_EVENT, 1, unit, 0);
    event_object(d, ev, EVENT_ID_EVENT, -1, unit, 0);
    add_action(d, ev, here, COUNT(here), begin, COUNT(begin), NULL);
}

/* the disc's scene of the upgrade: event 1, which waits until nobody has spoken of it */
static void add_upgrade(Drm *d)
{
    static const short near[] = { IF, VARIABLE(0, 1), NUM(0), AND, ENDIF };
    static const short scene[] = { DO, VARIABLE(0, 1), NUM(1), SET, CAMERA_TARGET(3), TIMER(7), CAMERA_TARGET(4), VOICE(245), TIMER(9), PLAYER, ATTR(ATTR_SETPOSITION), OBJ(2), ATTR(ATTR_POSITION), SET,
        TIMER(11), PLAYER, ATTR(ATTR_LOOKAT), OBJ(1), ATTR(ATTR_POSITION), SET, DONE };
    static const long id[] = { 2218, 2219, 2220, 2221 };
    long ev = add_event(d, 1);
    int i;

    event_object(d, ev, EVENT_ID_EVENT, 1, -9233, 0);

    for (i = 0; i < COUNT(id); i++)
    {
        event_object(d, ev, EVENT_ID_INSTANCE, 0, g32(d, L_UNIT_ID), id[i]);
    }

    add_action(d, ev, near, COUNT(near), scene, COUNT(scene), NULL);
}

static void make_rooms(int without)
{
    int i;

    for (i = 0; i < FILES; i++)
    {
        if (i != CITY3)
        {
            drm_free(&level[i]);
            small_room(&level[i], &plan[i]);
        }
    }

    add_forge(&level[CITY4], without);
    add_upgrade(&level[DISC]);
}

static int contents(void)
{
    return renumber_intros(&level[CITY4], FIRST_ID) && place_scene(&level[CITY4], &level[PROTOTYPE]) && add_guests(level);
}

static void test_contents(void)
{
    static const char *const names[] = { "sluagh", "hunter", "fthrow", "eaggotu", "healthr", "portal" };
    static const struct { const char *name; int num, x, y, z; } place[] =
    {
        { "marker", 1, -10200, 21100, -1280 }, { "campath", 1, -11200, 21900, -600 }, { "campath", 2, -10200, 21200, -1100 },
        { "sluagh", 1, -11767, 16578, -1193 }, { "eaggotu", 0, 2, 2, 2 }
    };
    Drm *d = &level[CITY4];
    long it, keys, seen[64];
    int i, k;

    scenario = "the forge's room has the disc's contents";
    make_rooms(0);
    CHECK(contents() && (g32(d, T(d) + 0x08) == 17) && (g32(d, 0x78) == 17));

    for (i = 0; i < COUNT(disc_object); i++)        /* a save knows them by these IDs */
    {
        it = find_intro(d, disc_object[i].name, disc_object[i].num);

        if (strcmp(disc_object[i].name, "flamec") == 0)     /* its bracket is not in this room */
        {
            CHECK(it == 0);
            continue;
        }

        CHECK((it != 0) && (g32(d, it + 0x14) == disc_object[i].id));
    }

    for (i = 0; i < 17; i++)
    {
        seen[i] = g32(d, ptr(d, T(d) + 0x0C) + i * INTRO_SIZE + 0x14);

        for (k = 0; k < i; k++)
        {
            CHECK(seen[k] != seen[i]);
        }
    }

    for (i = 0; i < COUNT(names); i++)
    {
        CHECK(has_object(d, names[i]));
    }

    CHECK(!has_object(d, "flamec"));

    scenario = "the scene is in the room, and new objects are on its floor";

    for (i = 0; i < COUNT(place); i++)
    {
        it = find_intro(d, place[i].name, place[i].num);
        CHECK((g16(d, it + 0x20) == place[i].x) && (g16(d, it + 0x22) == place[i].y) && (g16(d, it + 0x24) == place[i].z));
    }

    CHECK(g32(d, find_intro(d, "healthr", 1) + 0x14) == 6643);     /* the Fire Forge's keeps 6376 */
    keys = ptr(d, ptr(d, ptr(d, find_intro(d, "campath", 1) + 0x38)));
    CHECK((g16(d, keys + 2) == -11200) && (g32(d, find_intro(d, "campath", 1) + 0x14) >= 6637) && (g32(d, find_intro(d, "campath", 1) + 0x14) < 6643));
}

static void test_scenes(void)
{
    Drm *d = &level[CITY4];
    short w[128], old[128];
    long ev;
    int n, i, voice, gift, wait = 0;

    scenario = "the scene speaks, then gives the reaver";
    CHECK(fit_forge_scene(d, ABILITY));
    n = words_of(d, -1, E_ACTIONS, 0, w, COUNT(w));
    {
        static const short says[] = { GAME, ATTR(ATTR_VOICEPLAY), NUM(395), SET }, gives[] = { PLAYER, ATTR(ATTR_ENABLEABILITY), NUM(16), SET };
        static const short timer[] = { GAME, ATTR(ATTR_TIMER) }, wipe[] = { GAME, ATTR(ATTR_SCREENWIPE) };

        voice = find_statement(w, n, 0, says, COUNT(says));
        gift = find_statement(w, n, 0, gives, COUNT(gives));
        CHECK((voice > find_statement(w, n, 0, wipe, COUNT(wipe))) && (gift > voice));

        for (i = find_statement(w, n, voice, timer, COUNT(timer)); i >= 0; i = find_statement(w, n, statement_end(w, n, i), timer, COUNT(timer)))
        {
            wait += w[i + 3];
        }

        CHECK(wait == 381);     /* as long as the line, as in the Water Forge */
        n = words_of(d, 1, E_ACTIONS, 0, w, COUNT(w));
        CHECK((n == 17) && (find_statement(w, n, 0, gives, COUNT(gives)) < 0));     /* the call, and that it was done */
    }

    scenario = "the forge needs the Soul Reaver and the material realm";
    n = words_of(d, 1, E_CONDITIONS, 0, w, COUNT(w));
    {
        static const short reaver[] = { PLAYER, ATTR(ATTR_ABILITY), NUM(3), AND }, material[] = { PLAYER, ATTR(ATTR_MATERIAL), NUM(1), AND };
        static const short button[] = { GAME, ATTR(ATTR_KEYPAD), NUM(32), AND };

        CHECK((find_statement(w, n, 0, reaver, COUNT(reaver)) > 0) && (find_statement(w, n, 0, material, COUNT(material)) > 0) &&
              (find_statement(w, n, 0, button, COUNT(button)) > 0) && (w[n - 1] == ENDIF));
    }

    scenario = "the upgrade has its scene";
    CHECK(add_upgrade_scene(d, &level[DISC]) && (find_event(d, 2) != 0) && (find_event(d, 1) != 0));
    ev = find_event(d, 2);
    CHECK(find_object(d, ev, EVENT_ID_EVENT, O_UNIT, -9233) != 0);
    n = words_of(d, 2, E_ACTIONS, 0, w, COUNT(w));
    CHECK((n == words_of(&level[DISC], 1, E_ACTIONS, 0, old, COUNT(old))));

    for (i = 2218; i <= 2221; i++)
    {
        CHECK(find_object(d, ev, EVENT_ID_INSTANCE, O_ID, i) != 0);
    }

    CHECK(!add_upgrade_scene(d, &level[DISC]));     /* the number is taken */
}

static void test_refusals(void)
{
    static const struct { const char *name; int without; } scene[] =
    {
        { "a scene without a wipe", WITHOUT_WIPE }, { "a scene that does not strike", WITHOUT_STRIKE }, { "a scene with another wait", WITHOUT_WAIT },
        { "an event that gives something else", WITHOUT_GIFT }
    };
    int i;

    for (i = 0; i < COUNT(scene); i++)
    {
        scenario = scene[i].name;
        make_rooms(scene[i].without);
        CHECK(!fit_forge_scene(&level[CITY4], ABILITY));
    }

    scenario = "an event with an empty script";
    make_rooms(0);
    p16(&level[CITY4], ptr(&level[CITY4], ptr(&level[CITY4], find_event(&level[CITY4], 1) + E_ACTIONS)), 0);
    CHECK(!fit_forge_scene(&level[CITY4], ABILITY));

    scenario = "a room without its events";
    make_rooms(0);
    cut_pointer(&level[CITY4], L_EVENTS);
    CHECK(!fit_forge_scene(&level[CITY4], ABILITY));

    scenario = "the disc's room lacks an enemy";
    make_rooms(0);
    p32(&level[DISC], find_intro(&level[DISC], "hunter", 2) + 0x10, 9);
    CHECK(!contents());

    scenario = "the prototype's room lacks a camera";
    make_rooms(0);
    p32(&level[PROTOTYPE], find_intro(&level[PROTOTYPE], "campath", 1) + 0x10, 9);
    CHECK(!contents());
}

int main(void)
{
    int i;

    test_contents();
    test_scenes();
    test_refusals();
    scenario = "each image has its own place";

    for (i = CITY4; i <= CITY3; i++)
    {
        CHECK(first_clash(moves, COUNT(moves), copies, COUNT(copies), i) == -1);
    }

    for (i = 0; i < FILES; i++)
    {
        drm_free(&level[i]);
    }

    puts("PASS spirit forge");

    return 0;
}
