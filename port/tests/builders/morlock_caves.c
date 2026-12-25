/* uncut_morlock_caves.c and the parts of uncut_link.c that put a prototype's
 * room in the place of the disc's. The rooms are small ones of the test's own,
 * with the doorways and objects that the builder looks for. */
#include "uncut_routes.h"
#include "../common/check.h"
#include "../common/small_room.h"

enum { M1, M7, M8, CITY, DISC1, DISC7, DISC8, ROOMS };

#define FLOOR_AT(x0, y0, x1, y1, z)     { { { x0, y0, z }, { x1, y0, z }, { x1, y1, z }, { x0, y1, z } }, 0, NULL }
#define DOOR(y0, y1, z, num, to)        { { { 0, y0, z }, { 0, y1, z }, { 0, y1, (z) + 2000 }, { 0, y0, (z) + 2000 } }, num, to }

#define FLOOR           -8637

/* mrlock1's floor and two doorways, here and in the disc's room, which is elsewhere */
#define ENTRANCE(x, y, z) \
    FLOOR_AT(-24000 + (x), -21000 + (y), -11000 + (x), -9000 + (y), FLOOR + (z)), \
    { { { (x), -15520 + (y), -8640 + (z) }, { (x), -10880 + (y), -8640 + (z) }, { (x), -10880 + (y), -6640 + (z) }, { (x), -15520 + (y), -6640 + (z) } }, 1, "hubb3,02" }, \
    { { { (x), -21280 + (y), -8640 + (z) }, { (x), -16320 + (y), -8640 + (z) }, { (x), -16320 + (y), -6640 + (z) }, { (x), -21280 + (y), -6640 + (z) } }, 3, "mrlock2,04" }

static const Piece4 m1_piece[] = { ENTRANCE(0, 0, 0), DOOR(-10720, -8720, -8720, 10, "mrlock7,11") };
static const Piece4 m7_piece[] = { FLOOR_AT(-4000, -6000, 5000, 4000, 0), DOOR(-6480, -4480, -400, 11, "mrlock1,10"), DOOR(2872, 4400, 2400, 12, "mrlock8,13") };
static const Piece4 m8_piece[] = { FLOOR_AT(-9000, 3000, -3000, 9000, 2560), DOOR(2872, 4400, 2400, 13, "mrlock7,12") };
static const Piece4 disc1_piece[] = { ENTRANCE(17640, 14830, 3337) };
static const Piece4 disc7_piece[] = { FLOOR_AT(0, 0, 100, 100, 0), DOOR(0, 100, 0, 15, "city20,14") };
static const Piece4 disc8_piece[] = { FLOOR_AT(0, 0, 100, 100, 0), DOOR(0, 100, 0, 17, "mrlock7,16") };
/* city20: the side of the passage has the corner that the wall's tile comes from */
static const Piece4 city_piece[] =
{
    DOOR(8959, 9000, -784, 14, "mrlock7,15"),
    { { { 5772, 9600, -784 }, { 5772, 8959, -784 }, { 5772, 8959, -144 }, { 5772, 9600, -144 } }, 0, NULL },
    DOOR(10240, 12000, -1918, 13, "city19,12")
};

static const SmallObject m1_object[] = { { "raziel", 0, 207, { -20868, -17022, -8320 }, 0 }, { "lSTAFF", 0, 2266, { -20840, -18724, -8011 }, 0 } };
static const SmallObject m7_object[] =
{
    { "spldum", 0, 9341, { -2465, 2492, 2562 }, 1 }, { "raziel", 0, 233, { 3910, -4884, 0 }, 0 }, { "plswtch", 0, 9344, { -1246, 2915, 2561 }, 0 },
    { "campath", 4, 9343, { 0 }, 0 }, { "campath", 3, 9342, { 0 }, 0 }, { "campath", 2, 9345, { 0 }, 0 }, { "campath", 1, 9346, { 0 }, 0 }
};
static const SmallObject m8_object[] =
{
    { "soul", 0, 9408, { 0 }, 0 }, { "skinner", 0, 9411, { -6010, 6020, 2566 }, 0 }, { "raziel", 0, 382, { -4553, 5373, 2560 }, 0 },
    { "ISPIRIT", 0, 9409, { 0 }, 0 }, { "hitme", 0, 9407, { 0 }, 0 }
};
static const SmallObject disc1_object[] =
{
    { "sluagh", 1, 11, { -900, -2000, -5250 }, 0 }, { "ronin", 2, 12, { 2600, -4400, -4990 }, 0 }, { "ronin", 1, 13, { -4900, -700, -5200 }, 0 },
    { "raziel", 0, 14, { -3200, -2100, -4900 }, 0 }, { "raven", 1, 15, { 1400, -2100, -3070 }, 0 }, { "portal", 1, 16, { -200, 400, -4960 }, 0 },
    { "EAGGOT", 1, 17, { 3300, -3600, -4970 }, 0 }, { "crow", 2, 18, { -500, 2500, -2050 }, 1 }, { "crow", 1, 19, { 1700, -1000, -3040 }, 1 },
    { "boldasd", 6, 20, { -1100, 2800, -4890 }, 0 }, { "boldasd", 5, 21, { -900, 2300, -4890 }, 0 }, { "boldasd", 4, 22, { -1500, 2800, -4960 }, 0 },
    { "boldasd", 3, 23, { -5200, 2700, -4890 }, 0 }, { "boldasd", 2, 24, { -3900, 2200, -4890 }, 0 }, { "boldasd", 1, 25, { -4500, 2600, -4960 }, 0 },
    { "blaze", 1, 26, { 200, 5600, -5290 }, 0 }
};
static const SmallObject disc7_object[] =
{
    { "a", 1, 31, { 0 }, 0 }, { "b", 1, 32, { 0 }, 0 }, { "c", 1, 33, { 0 }, 0 }, { "raziel", 0, 34, { 0 }, 0 }, { "d", 1, 35, { 0 }, 0 },
    { "e", 1, 36, { 0 }, 0 }, { "f", 1, 37, { 0 }, 0 }, { "g", 1, 38, { 0 }, 0 }, { "h", 1, 39, { 0 }, 0 }, { "i", 1, 40, { 0 }, 1 }
};
static const SmallObject disc8_object[] =
{
    { "a", 1, 41, { 0 }, 0 }, { "raziel", 0, 42, { 0 }, 0 }, { "healthu", 1, 6263, { 5131, -5920, 2666 }, 0 }
};

static SmallRoom plan[ROOMS] =
{
    { "mrlock1", 43, m1_piece, COUNT(m1_piece), m1_object, COUNT(m1_object), 1, 1 },
    { "mrlock7", 60, m7_piece, COUNT(m7_piece), m7_object, COUNT(m7_object), 1, 1 },
    { "mrlock8", 70, m8_piece, COUNT(m8_piece), m8_object, COUNT(m8_object), 0, 0 },
    { "city20", 0, city_piece, COUNT(city_piece), NULL, 0, 4, 0 },
    { "mrlock1", 0, disc1_piece, COUNT(disc1_piece), disc1_object, COUNT(disc1_object), 3, 1 },
    { "mrlock7", 0, disc7_piece, COUNT(disc7_piece), disc7_object, COUNT(disc7_object), 3, 0 },
    { "mrlock8", 0, disc8_piece, COUNT(disc8_piece), disc8_object, COUNT(disc8_object), 3, 0 }
};

static Drm room[ROOMS];

enum { SIGNAL, SELF, CROW_1, CROW_2, RAVEN, OTHER };

/* The birds' event. One action starts the crows, and one has no words. One is for
 * the raven, and also sets a variable of event 1. */
static void add_flight(Drm *d)
{
    static const short loaded[] = { IF, OBJ(SIGNAL), ATTR(ATTR_CROSSED), END, ENDIF };
    static const short fly[] = { DO, OBJ(CROW_1), ATTR(ATTR_SPLINE), 21, END, OBJ(CROW_2), ATTR(ATTR_SPLINE), 21, END, DONE };
    static const short look[] = { DO, OBJ(RAVEN), ATTR(ATTR_SPLINE), 22, END, VARIABLE(OTHER, 1), NUM(6), SET, VARIABLE(SELF, 2), NUM(7), SET, DONE };
    long ev = add_event(d, 4), unit = hash_unit("mrlock1");

    event_object(d, ev, EVENT_ID_SIGNAL, -4, unit, 0);
    event_object(d, ev, EVENT_ID_EVENT, 4, unit, 0);
    event_object(d, ev, EVENT_ID_INSTANCE, 0, unit, 19);
    event_object(d, ev, EVENT_ID_INSTANCE, 0, unit, 18);
    event_object(d, ev, EVENT_ID_INSTANCE, 0, unit, 15);
    event_object(d, ev, EVENT_ID_EVENT, 1, unit, 0);
    add_action(d, ev, loaded, COUNT(loaded), fly, COUNT(fly), NULL);
    add_action(d, ev, loaded, COUNT(loaded), look, COUNT(look), NULL);
    add_action(d, ev, loaded, COUNT(loaded), look, COUNT(look), NULL);
    cut_pointer(d, ptr(d, ev + E_ACTIONS) + 4);     /* the second */
}

/* The camera and the snow of the room's two ends */
static void add_ends(Drm *d, int tilt)
{
    const short view[] = { DO, CAMERA(ATTR_MODE), NUM(tilt), SET, DONE };
    static const short crossed[] = { IF, OBJ(0), ATTR(ATTR_CROSSED), END, ENDIF };
    int i;

    for (i = 2; i <= 3; i++)
    {
        long ev = add_event(d, i);

        event_object(d, ev, EVENT_ID_SIGNAL, 96 + i, g32(d, L_UNIT_ID), 0);
        add_action(d, ev, crossed, COUNT(crossed), view, COUNT(view), NULL);
    }

    set_script(d, find_event(d, 1), E_ACTIONS, 0, view, COUNT(view));
}

enum { SKINNER, SCENE, SOUL, GLYPH, LIGHT };

/* The altar's scene (event 1), and what hides its objects at a load (event 3) */
static void add_altar(Drm *d, int pose)
{
    const short scene[] = { DO, OBJ(SKINNER), ATTR(ATTR_ANIMATE), ATTR(ATTR_ANIMATION), NUM(pose), SET, OBJ(SKINNER), ATTR(ATTR_DESTROY), NUM(29), SET,
        OBJ(GLYPH), ATTR(ATTR_UNHIDE), NUM(1), SET, VARIABLE(SCENE, 0), NUM(1), SET, DONE };
    static const short near[] = { IF, VARIABLE(SCENE, 0), NUM(0), AND, ENDIF }, loaded[] = { IF, OBJ(0), ATTR(ATTR_CROSSED), NUM(1), AND, ENDIF };
    static const short hide[] = { DO, OBJ(1), ATTR(ATTR_HIDE), NUM(1), SET, TIMER(2), OBJ(2), ATTR(ATTR_HIDE), NUM(1), SET, TIMER(3), OBJ(3), ATTR(ATTR_HIDE), NUM(1), SET, DONE };
    long ev = add_event(d, 1), unit = g32(d, L_UNIT_ID);

    event_object(d, ev, EVENT_ID_INSTANCE, 0, unit, 9411);
    event_object(d, ev, EVENT_ID_EVENT, 1, unit, 0);
    event_object(d, ev, EVENT_ID_INSTANCE, 0, unit, 9408);
    event_object(d, ev, EVENT_ID_INSTANCE, 0, unit, 9409);
    add_action(d, ev, near, COUNT(near), scene, COUNT(scene), NULL);
    ev = add_event(d, 3);
    event_object(d, ev, EVENT_ID_SIGNAL, -4, unit, 0);
    event_object(d, ev, EVENT_ID_INSTANCE, 0, unit, 9407);
    event_object(d, ev, EVENT_ID_INSTANCE, 0, unit, 9408);
    event_object(d, ev, EVENT_ID_INSTANCE, 0, unit, 9409);
    add_action(d, ev, loaded, COUNT(loaded), hide, COUNT(hide), NULL);
}

static int altar_pose = 29;

/* each corner's light in both realms */
static void add_light(Drm *d, int light)
{
    long i;

    point_at(d, T(d) + T_MORPHCOLOR, append(d, g32(d, T(d) + T_NUMVERTICES) * 2));

    for (i = 0; i < g32(d, T(d) + T_NUMVERTICES) * 3; i++)
    {
        d->body[ptr(d, T(d) + T_VERTICES) + i / 3 * VERTEX_SIZE + 8 + i % 3] = (unsigned char)light;
        p16(d, ptr(d, T(d) + T_MORPHCOLOR) + i / 3 * 2, light >> 3);
    }
}

static void make_rooms(void)
{
    int i;

    for (i = 0; i < ROOMS; i++)
    {
        drm_free(&room[i]);
        small_room(&room[i], &plan[i]);
        p32(&room[i], 0xCC, 0x1000 + i);        /* Level.unitFlags */
        p32(&room[i], 0x13C, 0x2000 + i);       /* the colours of the times of day */
        p32(&room[i], 0x17C, 0x3000 + i);
    }

    add_flight(&room[DISC1]);
    add_ends(&room[M1], 0);
    add_ends(&room[DISC1], 10);
    add_light(&room[M1], 50);
    add_light(&room[DISC1], 80);
    add_altar(&room[M8], altar_pose);
    add_event(&room[M7], 2);
    p32(&room[M7], ptr(&room[M7], T(&room[M7]) + T_TREES) + TREE_SIZE + 0x1C, 9341);
}

static int build(void)
{
    return morlock_caves(&room[M1], &room[M7], &room[M8], &room[CITY], &room[DISC1], &room[DISC7], &room[DISC8]);
}

static long intro_at(Drm *d, int i)
{
    return ptr(d, T(d) + 0x0C) + i * INTRO_SIZE;
}

/* A save finds a room's objects and groups by their places in its lists. */
static void test_lists(void)
{
    long seen[64];
    int r, i, k, n = 0;

    scenario = "the lists keep the disc's order";
    make_rooms();
    CHECK(build());

    for (r = M1; r <= M8; r++)
    {
        Drm *d = &room[r], *disc = &room[DISC1 + r - M1];
        const SmallRoom *p = &plan[DISC1 + r - M1];
        int own = plan[r].objects - 1, caves = (r == M7) ? COUNT(m7_object) : COUNT(m8_object) + 1;     /* the health upgrade */

        CHECK(g32(d, T(d) + T_NUMTREES) == g32(disc, T(disc) + T_NUMTREES));

        for (i = 0; i < g32(d, T(d) + T_NUMTREES); i++)
        {
            long tree = ptr(d, T(d) + T_TREES) + i * TREE_SIZE, last = g32(d, T(d) + T_NUMTREES) - 1;

            CHECK(g16(d, tree + 0x1A) == ((i == last) ? -1 : i));
            CHECK((g16(d, ptr(d, tree + 4) + 0xC) != 0) == ((i == last) || (i < plan[r].groups + 1)));
        }

        if (r != M1)
        {
            CHECK(!d->bad && (g32(d, T(d) + 0x08) == caves) && (g32(d, 0x78) == caves) && (g32(d, L_UNIT_ID) == hash_unit(p->name)));
            continue;
        }

        CHECK(!d->bad && !disc->bad && (g32(d, T(d) + 0x08) == p->objects + own) && (g32(d, 0x78) == p->objects + own));
        CHECK((g32(d, L_UNIT_ID) == hash_unit(p->name)) && (g32(d, 0xCC) == 0x1000 + DISC1 + r) && (g32(d, 0x13C) == 0x2000 + DISC1 + r) &&
              (g32(d, 0x17C) == 0x3000 + DISC1 + r));

        for (i = 0; i < p->objects + own; i++)
        {
            long it = intro_at(d, i);
            const char *name = (const char *)d->body + it;

            if (i >= p->objects)
            {
                CHECK((strcmp(name, "lSTAFF") == 0) && (g32(d, it + 0x14) == 6589));
            }
            else if (strcmp(p->object[i].name, "blaze") == 0)       /* a marker has the place of the fire */
            {
                CHECK((strcmp(name, "marker") == 0) && (g32(d, it + 0x14) == 6590));
            }
            else
            {
                CHECK((strcmp(name, p->object[i].name) == 0) && (g32(d, it + 0x10) == p->object[i].num) && (g32(d, it + 0x14) == p->object[i].id));
            }

            for (k = 0; k < n; k++)
            {
                CHECK(seen[k] != g32(d, it + 0x14));
            }

            seen[n++] = g32(d, it + 0x14);
        }

        CHECK((find_intro(d, "blaze", 1) == 0) && !has_object(d, "blaze") && has_object(d, "lSTAFF"));
    }
}

/* mrlock7 and mrlock8 keep their own objects, and mrlock8 has one of the disc's */
static void test_caves(void)
{
    static const int again[4] = { 9, 0, 0, 0 };        /* INICommand: comes back, end */
    Drm *d = &room[M8];
    long it, ob, ev = find_event(d, 1), hidden = find_event(d, 3);
    short w[64];
    int i, n;

    scenario = "the caves' objects have IDs of their own";

    for (i = 0; i < COUNT(m7_object); i++)
    {
        CHECK(g32(&room[M7], find_intro(&room[M7], m7_object[i].name, m7_object[i].num) + 0x14) == 6620 + i);
    }

    for (i = 0; i < COUNT(m8_object); i++)
    {
        CHECK(g32(d, find_intro(d, m8_object[i].name, 0) + 0x14) == 6627 + i);
    }

    CHECK(g32(&room[M7], ptr(&room[M7], T(&room[M7]) + T_TREES) + TREE_SIZE + 0x1C) == 6620);
    CHECK(has_object(&room[M7], "spldum") && has_object(&room[M7], "plswtch") && has_object(d, "skinner") && has_object(d, "ISPIRIT") &&
          has_object(d, "hitme") && has_object(d, "soul") && has_object(d, "healthu"));

    scenario = "the grate is there after a save of the disc's room, which hid a door in its place";
    ev = find_event(&room[M7], 2);
    CHECK((ev != 0) && (words_of(&room[M7], 2, E_CONDITIONS, 0, w, COUNT(w)) == 8) && (w[3] >= 0));
    ob = ptr(&room[M7], ptr(&room[M7], ev + E_OBJECTS) + w[3] * 4);
    CHECK((g16(&room[M7], ob) == EVENT_ID_SIGNAL) && (g16(&room[M7], ob + 2) == -4));
    CHECK((words_of(&room[M7], 2, E_ACTIONS, 0, w, COUNT(w)) == 8) && (w[5] == ATTR_UNHIDE));
    ob = ptr(&room[M7], ptr(&room[M7], ev + E_OBJECTS) + w[3] * 4);
    CHECK((g16(&room[M7], ob) == EVENT_ID_TGROUP) && (g16(&room[M7], ob + 2) == 1) && (g32(&room[M7], ob + 4) == hash_unit("mrlock7")));
    ev = find_event(d, 1);

    scenario = "the disc's health upgrade is in the sanctuary, once for each save";
    it = find_intro(d, "healthu", 1);
    CHECK((it != 0) && (g32(d, it + 0x14) == 6263) && (g16(d, it + 0x24) > 2560) && (g16(d, it + 0x24) < 2560 + 400));
    CHECK((g16(d, it + 0x20) < -8500) && (g16(d, it + 0x22) > 8500));      /* behind the altar */

    scenario = "the Skinner comes back";
    it = ptr(d, find_intro(d, "skinner", 0) + 0x30);

    for (i = 0; i < COUNT(again); i++)
    {
        CHECK((it != 0) && (g16(d, it + i * 2) == again[i]));
    }

    scenario = "the scene has the disc's number of the animation";
    n = words_of(d, 1, E_ACTIONS, 0, w, COUNT(w));
    CHECK((n > 18) && (w[9] == 28) && (w[17] == 29));      /* only the animation's */
    ob = ptr(d, ptr(d, ev + E_OBJECTS) + w[3] * 4);
    CHECK(g32(d, ob + 8) == g32(d, find_intro(d, "skinner", 0) + 0x14));

    scenario = "a glyph that was left at the altar is still there after a return";
    CHECK(d->body[hidden + 4] == 2);

    for (i = 0; i < 2; i++)     /* before the scene all three hide, after it the light alone */
    {
        const long light = g32(d, find_intro(d, "hitme", 0) + 0x14);

        n = words_of(d, 3, E_CONDITIONS, i, w, COUNT(w));
        ob = ptr(d, ptr(d, hidden + E_OBJECTS) + w[3] * 4);
        CHECK((n == 17) && (g16(d, ob) == EVENT_ID_SIGNAL) && (g16(d, ob + 2) == -4));
        ob = ptr(d, ptr(d, hidden + E_OBJECTS) + w[8] * 4);
        CHECK((g16(d, ob) == EVENT_ID_EVENT) && (g16(d, ob + 2) == 1) && (w[11] == 0) && (w[13] == i));
        n = words_of(d, 3, E_ACTIONS, i, w, COUNT(w));
        ob = ptr(d, ptr(d, hidden + E_OBJECTS) + w[3] * 4);
        CHECK((n == ((i == 0) ? 37 : 11)) && (g32(d, ob + 8) == light) && (w[5] == ATTR_HIDE));
    }
}

/* mrlock1 has the disc's spectral light and cameras, and February's material light */
static void test_look(void)
{
    Drm *d = &room[M1];
    short w[64];
    long v;
    int i;

    scenario = "the entrance has the disc's light in the spectral realm only: the fire is gone";

    for (v = 0; v < COUNT(m1_piece) * 4; v++)
    {
        CHECK((d->body[ptr(d, T(d) + T_VERTICES) + v * VERTEX_SIZE + 8] == 50) && (g16(d, ptr(d, T(d) + T_MORPHCOLOR) + v * 2) == (80 >> 3)));
    }

    scenario = "the entrance has the disc's cameras";

    for (i = 1; i <= 3; i++)
    {
        const short want[] = { DO, CAMERA(ATTR_MODE), NUM(10), SET, DONE };

        CHECK((words_of(d, i, E_ACTIONS, 0, w, COUNT(w)) == COUNT(want)) && (memcmp(w, want, sizeof(want)) == 0));
    }
}

/* the disc's mrlock1 is at another place than February's */
static void test_places(void)
{
    Drm *d = &room[M1];
    long it, multi, keys;
    int i, k;

    scenario = "the objects are at their places";

    for (i = 0; i < COUNT(disc1_object); i++)
    {
        const SmallObject *o = &disc1_object[i];

        it = find_intro(d, o->name, o->num);

        if (strcmp(o->name, "blaze") == 0)
        {
            continue;       /* its fireplace is where the cave mouth is here */
        }

        if (strcmp(o->name, "raziel") == 0)
        {
            CHECK((g16(d, it + 0x20) == -20868) && (g16(d, it + 0x24) == -8320));
            continue;
        }

        CHECK((g16(d, it + 0x20) == o->at[0] - 17641) && (g16(d, it + 0x22) == o->at[1] - 14831) && (g16(d, it + 0x24) == o->at[2] - 3337));
    }

    scenario = "a crow's path comes along";
    it = find_intro(d, "crow", 1);
    multi = ptr(d, it + 0x38);
    keys = ptr(d, ptr(d, multi));

    for (k = 0; k < 3; k++)
    {
        CHECK((g16(d, keys + 2 + k * 2) == g16(d, it + 0x20 + k * 2)) && (g16(d, keys + 0x22 + k * 2) == g16(d, it + 0x20 + k * 2) + 100));
    }

    CHECK(g16(d, ptr(d, multi + 4) + 4) == 3);

    for (k = 0; k < 15; k++)
    {
        CHECK(g16(d, ptr(d, ptr(d, multi + 4)) + k * 2) == 100 + k);
    }

    it = find_intro(d, "lSTAFF", 0);
    CHECK((g16(d, it + 0x20) == -20840) && (g16(d, it + 0x24) == -8011));
}

static void test_scripts(void)
{
    Drm *d = &room[M1];
    long ev = find_event(d, 4), ob;
    short w[64], old[64];
    int i, n;

    scenario = "the birds' script finds them";
    CHECK((ev != 0) && (d->body[ev + 4] == 2));     /* not the one without words */

    for (i = 0; i < 2; i++)
    {
        n = words_of(d, 4, E_ACTIONS, i, w, COUNT(w));
        CHECK((n > 0) && (n == words_of(&room[DISC1], 4, E_ACTIONS, i * 2, old, COUNT(old))));
    }

    words_of(d, 4, E_ACTIONS, 0, w, COUNT(w));
    ob = ptr(d, ptr(d, ev + E_OBJECTS) + w[3] * 4);     /* DO, END, OBJ, its number */
    CHECK((g16(d, ob) == EVENT_ID_INSTANCE) && (g32(d, ob + 4) == hash_unit("mrlock1")) && (g32(d, ob + 8) == 19));
    words_of(d, 4, E_ACTIONS, 1, w, COUNT(w));
    ob = ptr(d, ptr(d, ev + E_OBJECTS) + w[3] * 4);
    CHECK(g32(d, ob + 8) == 15);
    ob = ptr(d, ptr(d, ev + E_OBJECTS) + w[9] * 4);
    CHECK((g16(d, ob) == EVENT_ID_EVENT) && (g16(d, ob + 2) == 1));
}

static void check_link(int r, int num, const char *to, const char *unit)
{
    Drm *d = &room[r];
    long signal = ptr(d, T(d) + T_SIGNALS) + g16(d, signal_face(d, num) + 10), units = ptr(d, T(d) + T_PORTALS), i;
    int found = 0;

    for (i = 0; i < g32(d, units); i++)
    {
        long p = units + 4 + i * PORTAL_SIZE;

        if (g32(d, p + 0x10) == num)
        {
            CHECK((strcmp((char *)d->body + p, to) == 0) && (g32(d, p + 0x14) == hash_unit(unit)));
            found++;
        }
    }

    CHECK((found == 1) && (strcmp((char *)d->body + signal + 20, to) == 0) && (g32(d, signal + 16) == hash_unit(unit)));
}

static void test_doorways(void)
{
    Drm *d = &room[CITY];
    int x, z;

    scenario = "the doorways lead on";
    check_link(M1, 1, "hubb3,2", "hubb3");
    check_link(M1, 3, "mrlock2,4", "mrlock2");
    check_link(M1, 10, "mrlock7,11", "mrlock7");
    check_link(M7, 11, "mrlock1,10", "mrlock1");
    check_link(M7, 12, "mrlock8,13", "mrlock8");
    check_link(M8, 13, "mrlock7,12", "mrlock7");

    scenario = "a wall closes city20";
    CHECK((signal_face(d, 14) == 0) && (signal_face(d, 13) != 0) && (g32(d, ptr(d, T(d) + T_PORTALS)) == 1));
    CHECK(strcmp((char *)d->body + ptr(d, T(d) + T_PORTALS) + 4, "city19,12") == 0);

    for (x = 4401; x <= 5860; x += 74)      /* x is odd and z is even, so no point is on an edge */
    {
        for (z = -870; z <= 1240; z += 72)
        {
            CHECK(walls_at(d, COUNT(city_piece) * 2, x, z) == 1);
        }
    }

    CHECK(g16(d, ptr(d, T(d) + T_TREES) + (g32(d, T(d) + T_NUMTREES) - 1) * TREE_SIZE + 0x1A) == 7);

    for (x = g32(d, T(d) + T_NUMVERTICES) - 80; x < g32(d, T(d) + T_NUMVERTICES); x++)      /* just behind the opening */
    {
        z = g16(d, ptr(d, T(d) + T_VERTICES) + x * VERTEX_SIZE + 2);
        CHECK((z < 8959) && (z > 8900));
    }
}

/* a room that is not as expected gives 0 */
static void test_refusals(void)
{
    static const SmallObject no_start[] =
    {
        { "a", 1, 41, { 0 }, 0 }, { "j", 1, 42, { 0 }, 0 }, { "b", 1, 43, { 0 }, 0 }, { "c", 1, 44, { 0 }, 0 }, { "d", 1, 45, { 0 }, 0 },
        { "e", 1, 46, { 0 }, 0 }, { "f", 1, 47, { 0 }, 0 }, { "g", 1, 48, { 0 }, 0 }, { "h", 1, 49, { 0 }, 0 }, { "i", 1, 50, { 0 }, 0 }
    };
    static const SmallObject two[] = { { "raziel", 0, 207, { 0 }, 0 }, { "lSTAFF", 0, 2266, { 0 }, 1 } };
    static const SmallObject no_skinner[COUNT(m8_object)] = { { "soul", 0, 9408, { 0 }, 0 }, { "sluagh", 0, 9411, { 0 }, 0 }, { "raziel", 0, 382, { 0 }, 0 },
        { "ISPIRIT", 0, 9409, { 0 }, 0 }, { "hitme", 0, 9407, { 0 }, 0 } };
    SmallRoom old;
    int i;

    static const struct
    {
        const char *what;
        int room;
        SmallRoom change;       /* a field that is not 0 replaces the plan's */
    } fault[] =
    {
        { "another number of objects", DISC1, { .objects = COUNT(disc1_object) - 1 } },
        { "the disc's room has no start", DISC1, { .object = no_start, .objects = COUNT(no_start) } },
        { "the disc has no health upgrade", DISC8, { .objects = COUNT(disc8_object) - 1 } },
        { "no Skinner", M8, { .object = no_skinner } },
        { "no cave mouth", M1, { .pieces = COUNT(m1_piece) - 1 } },
        { "the prototype's object has a path", M1, { .object = two } },
        { "fewer groups than February", DISC1, { .groups = -1 } },
        { "no tile for the wall", CITY, { .pieces = 1 } },
        { "city20 has no such doorway", CITY, { .piece = city_piece + 1, .pieces = COUNT(city_piece) - 1 } }
    };

    for (i = 0; i < COUNT(fault); i++)
    {
        SmallRoom *p = &plan[fault[i].room];

        scenario = fault[i].what;
        old = *p;
        p->object = (fault[i].change.object != NULL) ? fault[i].change.object : p->object;
        p->objects = (fault[i].change.objects != 0) ? fault[i].change.objects : p->objects;
        p->piece = (fault[i].change.piece != NULL) ? fault[i].change.piece : p->piece;
        p->pieces = (fault[i].change.pieces != 0) ? fault[i].change.pieces : p->pieces;
        p->groups += fault[i].change.groups * 3;
        make_rooms();
        CHECK(!build());
        *p = old;
    }

    scenario = "another object in the place of one";
    make_rooms();
    p32(&room[DISC1], find_intro(&room[DISC1], "boldasd", 1) + 0x10, 9);
    CHECK(!build());

    scenario = "an event that also waits for another room";

    for (i = M1; i <= M7; i++)
    {
        make_rooms();
        event_object(&room[i], find_event(&room[i], 1), EVENT_ID_SIGNAL, -5, 99, 0);
        CHECK(!build());
    }

    scenario = "a room without events";

    for (i = M1; i <= M7; i++)
    {
        make_rooms();
        cut_pointer(&room[i], L_EVENTS);
        CHECK(!build());
    }

    scenario = "an altar whose load event has no list of conditions";
    make_rooms();
    cut_pointer(&room[M8], find_event(&room[M8], 3) + E_CONDITIONS);
    CHECK(!build());

    scenario = "a scene with another animation";
    altar_pose = 30;
    make_rooms();
    altar_pose = 29;
    CHECK(!build());

    scenario = "the disc's entrance has no script for one end";
    make_rooms();
    p16(&room[DISC1], find_event(&room[DISC1], 3), 9);
    CHECK(!build());
}

int main(void)
{
    int i;

    test_lists();
    test_places();
    test_scripts();
    test_caves();
    test_look();
    test_doorways();
    test_refusals();

    for (i = 0; i < ROOMS; i++)
    {
        drm_free(&room[i]);
    }

    puts("PASS morlock caves");

    return 0;
}
