/*
 * -uncut: the way from the Smokestack up to Kain's Retreat. The Lost Levels
 * have both sides of it, but lair33's two doorways lead nowhere and retreat6
 * has no portals for them. This file writes into copies of the rooms:
 *
 *  - The link, and the textures that each side shows of the other
 *    (uncut_link.c). The doorways fit, so no vertex moves.
 *  - The textures that the Retreat's other rooms show of each other.
 *  - Two scenes in lair33, those of the cathedral's shaft (cathy15 event 1).
 *    A gliding Raziel rides up to the ledge, and a falling one glides down.
 *  - lair2's fan (event 7) starts with a scene, as the vents of the cathedral
 *    do (cathy8 event 1). lair9's puzzle starts it.
 *
 * The builder reads the cathedral's scenes from the player's disc and puts
 * these rooms' objects in them. The game's script code runs them (EVENT.c).
 * Called from add_uncut_lair_retreat (mod_files.c) at start-up.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "uncut_lair_retreat.h"
#include "uncut_link.h"
#include "uncut_script.h"

#define SHAFT           "lair33"
#define LEDGE           "retreat6"

enum
{
    LAIR2, LAIR33, RETREAT6, RETREAT7, RETREAT8, TREAT10, RETREAT1, RETREAT2, RETREAT3, RETREAT4, RETREAT5, TREAT11, TREAT12, TREAT13,
    TREAT14, RETREAT9, ROOMS
};

#define LEVELS          RETREAT9            /* the rooms whose level changes: not the warp gate's, which another gate shows */

/* --- the scenes: places --- */

/* Heights in the shaft are cathy15's, the same distance over the bottom.
 * The ledge is retreat6's floor in doorway 74, and the shot of it has
 * cathy15's distances, to the left of the doorway. */
#define SHAFT_Z(z)      ((z) + 22901 - 11934)
#define LEDGE_Z         2784
#define DROP_Z          (LEDGE_Z + 1089)    /* he drops onto the ledge from here */
#define RISE            2642, -418          /* he flies up past the camera here */
#define RISE_ROT        713                 /* and looks at the doorway */

#define SIGNAL_BOTTOM   52      /* the trigger to lair32, which faces up */
#define SIGNAL_UP       400
#define SIGNAL_DOWN     500

#define FIRST_ID        6513    /* UniqueIDs (lost_levels.c, NEW_UNIQUE_ID): 6513 to 6526 */

/* the objects of lair33's event 1: first the intros, in the order of their UniqueIDs */
enum
{
    LIFT, RISES, SHAFT_CAMERA, SHAFT_TARGET, LEDGE_CAMERA, LEDGE_TARGET, FALLS,
    FALL_MARKER, LIFT_MARKER, RISE_MARKER, DOOR_MARKER, LET_GO_MARKER, INSIDE_MARKER, LEDGE_MARKER,
    SCENE, GOES_UP, GOES_DOWN, LIFT_FLOOR, RISE_FLOOR, FALL_FLOOR, LEDGE_ROOM, SCENE_OBJECTS
};

/* Level squares: the two triggers, then the unseen floors that carry him.
 * Each floor is a terrain group that a spline moves. */
static const struct
{
    short x, y, z, half;        /* the middle and half the width */
    short spline;               /* a floor's spldum */
} planes[] =
{
    { 0, 0, SHAFT_Z(-22330), 6000, 0 },
    { 0, 0, LEDGE_Z - 2087, 6000, 0 },      /* cathy15's is as far below its ledge */
    { 0, 0, SHAFT_Z(-22121), 2560, LIFT },
    { RISE, LEDGE_Z - 1765, 700, RISES },
    { 0, 0, SHAFT_Z(-11999), 2560, FALLS }
};

#define PLANES          COUNT(planes)
#define FLOORS          (PLANES - 2)

static const struct
{
    const char *name;
    short num, object;
    PathKey key[2];
} paths[] =
{
    { "spldum", 1, LIFT, { { 150, { 0, 37, SHAFT_Z(-21988) } }, { 0, { 0, 37, SHAFT_Z(-12319) } } } },
    { "spldum", 2, RISES, { { 50, { RISE, LEDGE_Z - 1719 } }, { 0, { RISE, LEDGE_Z + 765 } } } },
    { "spldum", 3, FALLS, { { 150, { 0, 382, SHAFT_Z(-12305) } }, { 0, { 0, 382, SHAFT_Z(-21996) } } } },
    { "campath", 7, SHAFT_CAMERA, STILL(-494, 478, SHAFT_Z(-23414)) },
    { "campath", 6, SHAFT_TARGET, STILL(-3, 36, SHAFT_Z(-12153)) },
    { "campath", 200, LEDGE_CAMERA, STILL(2167, 129, LEDGE_Z + 72) },
    { "campath", 201, LEDGE_TARGET, STILL(4401, -1312, LEDGE_Z - 34) }
};

static const struct
{
    short num, object, rot;
    short at[3];
} markers[] =
{
    { 2, LIFT_MARKER, 0, { 0, 0, SHAFT_Z(-22187) } },
    { 4, RISE_MARKER, RISE_ROT, { RISE, LEDGE_Z - 1740 } },
    { 6, FALL_MARKER, 0, { 0, 0, SHAFT_Z(-11742) } },
    { 7, LET_GO_MARKER, 0, { 0, 0, SHAFT_Z(-22861) } },
    { 8, DOOR_MARKER, RISE_ROT, { 4195, -983, DROP_Z } },
    /* in retreat6: SETPOSITION gives him the room of the marker */
    { 90, INSIDE_MARKER, RISE_ROT, { 4607, -1084, DROP_Z } },
    { 91, LEDGE_MARKER, RISE_ROT, { 4428, -1040, DROP_Z } }
};

/* --- the scenes: from the disc --- */

static const Part shaft_parts[] =
{
    { EVENT_ID_EVENT, NULL, 1, SCENE }, { EVENT_ID_SIGNAL, NULL, SIGNAL_UP, GOES_UP },
    { EVENT_ID_SIGNAL, NULL, SIGNAL_DOWN, GOES_DOWN }, { EVENT_ID_TGROUP, NULL, 1, LIFT_FLOOR },
    { EVENT_ID_TGROUP, NULL, 2, RISE_FLOOR }, { EVENT_ID_TGROUP, NULL, 3, FALL_FLOOR },
    { EVENT_ID_INSTANCE, "spldus", 1, LIFT }, { EVENT_ID_INSTANCE, "spldum", 2, RISES },
    { EVENT_ID_INSTANCE, "spldus", 2, FALLS }, { EVENT_ID_INSTANCE, "campath", 7, SHAFT_CAMERA },
    { EVENT_ID_INSTANCE, "campath", 6, SHAFT_TARGET }, { EVENT_ID_INSTANCE, "campath", 200, LEDGE_CAMERA },
    { EVENT_ID_INSTANCE, "campath", 201, LEDGE_TARGET }, { EVENT_ID_INSTANCE, "marker", 2, LIFT_MARKER },
    { EVENT_ID_INSTANCE, "marker", 4, RISE_MARKER }, { EVENT_ID_INSTANCE, "marker", 5, LEDGE_MARKER },
    { EVENT_ID_INSTANCE, "marker", 6, FALL_MARKER }, { EVENT_ID_INSTANCE, "marker", 7, LET_GO_MARKER }
};

#define PUT_AT(m)       PLAYER, ATTR(ATTR_SETPOSITION), OBJ(m), ATTR(ATTR_POSITION), SET
#define RIDE_UP         5       /* the actions of cathy15's event 1 */
#define RIDE_DOWN       1
#define DOOR_WAIT       22      /* with DOOR_WALK and the 2 ticks after it cathy15's 30 */
#define DOOR_WALK       6       /* 14 units a tick, and the portal is 25 away */

static int add_ride(Drm *d, long ev, Drm *cathy15, int action, const int *index)
{
    /* A neighbouring room has the smaller fog range of the two. With its own
     * range set in the black, the ledge does not change when he crosses. */
    const short black[] = { TIMER(15) };
    const short fog[] =
    {
        TIMER(15), OBJ(index[LEDGE_ROOM]), ATTR(ATTR_FOGFAR), NUM(11000), SET,
        OBJ(index[LEDGE_ROOM]), ATTR(ATTR_FOGNEAR), NUM(8671), SET
    };
    /* cathy15's ledge is in the same room. Here he goes through the doorway:
     * MOVETOPOS crosses a portal, SETPOSITION does not. In the air he hangs
     * still, but over the ledge he falls. So he crosses last. */
    const short lands[] = { PUT_AT(index[LEDGE_MARKER]) }, wait[] = { GAME, ATTR(ATTR_TIMER) };
    const short door[] =
    {
        PUT_AT(index[DOOR_MARKER]),
        TIMER(DOOR_WAIT),
        PLAYER, ATTR(ATTR_MOVETOPOS), OBJ(index[INSIDE_MARKER]), ATTR(ATTR_POSITION), SET,
        TIMER(DOOR_WALK),
        PUT_AT(index[LEDGE_MARKER]),
        TIMER(2)        /* in the tick of STARTCONTROL the place is lost */
    };
    const Edit up[] =
    {
        { black, COUNT(black), NULL, 0, fog, COUNT(fog) }, { lands, COUNT(lands), NULL, 0, door, COUNT(door) }, { wait, COUNT(wait), NULL, 0, NULL, 0 }
    };

    return add_disc_scene(d, ev, cathy15, 1, action, shaft_parts, COUNT(shaft_parts), index, up, (action == RIDE_UP) ? COUNT(up) : 0);
}

/* --- the scenes: into the rooms --- */

/* the paths and markers of the ledge, or those of the shaft */
static void add_intros(Drm *d, int ledge)
{
    static const short base[3];
    int first = g32(d, T(d) + 0x08), inside = COUNT(markers) - 2, i, k;
    long it = grow_intros(d, ledge ? 2 : COUNT(paths) + inside);

    it += first * INTRO_SIZE;

    for (i = 0; !ledge && (i < COUNT(paths)); i++, it += INTRO_SIZE)
    {
        long keys;

        put_path(d, it, paths[i].name, paths[i].num, FIRST_ID + paths[i].object, base, paths[i].key, 2);
        keys = ptr(d, ptr(d, ptr(d, it + 0x38)));

        /* no tangents: the path starts and ends slowly, as cathy15's */
        for (k = 0; k < 0x18; k += 4)
        {
            p32(d, keys + 0x08 + k, 0);
            p32(d, keys + 0x28 + k, 0);
        }

        if (paths[i].name[0] == 'c')
        {
            p32(d, it + 0x2C, 0x10000);     /* as each campath of the disc */
        }
    }

    for (i = ledge ? inside : 0; i < (ledge ? COUNT(markers) : inside); i++, it += INTRO_SIZE)
    {
        put_intro(d, it, "marker", markers[i].num, FIRST_ID + markers[i].object, markers[i].at);
        p16(d, it + 0x1C, markers[i].rot);
    }
}

/* Two faces and four vertices, from the numbers `f` and `v` on: plane `i`,
 * which faces down with a negative `normal`. A trigger names its signal, and
 * a floor has no texture. */
static void put_square(Drm *d, long f, long v, int i, int normal, int signal)
{
    static const int corner[4][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
    long face = ptr(d, T(d) + T_FACES) + f * FACE_SIZE, vertex = ptr(d, T(d) + T_VERTICES) + v * VERTEX_SIZE;
    long morph = ptr(d, T(d) + T_MORPHNORMALS);
    int n, k;

    for (k = 0; k < 4; k++, vertex += VERTEX_SIZE)
    {
        p16(d, vertex, planes[i].x + corner[k][0] * planes[i].half);
        p16(d, vertex + 2, planes[i].y + corner[k][1] * planes[i].half);
        p16(d, vertex + 4, planes[i].z);
    }

    for (n = 0; (n < 2) && !d->bad; n++, face += FACE_SIZE)
    {
        for (k = 0; k < 3; k++)
        {
            int from = (normal > 0) ? k : 2 - k;

            p16(d, face + k * 2, (int)v + ((from == 0) ? 0 : n + from));
        }

        d->body[face + 6] = (signal != 0xFFFF) ? 0x44 : 0;
        p16(d, face + 8, normal);
        p16(d, face + 10, signal);

        if (morph != 0)
        {
            p16(d, morph + (f + n) * 2, normal);
        }
    }
}

/* The faces of the unit's signals must end the list, and the scripts' group
 * numbers must be free. */
static int planes_fit(Drm *d)
{
    long tree = ptr(d, T(d) + T_TREES), leaf = signal_leaf(d), i;

    for (i = 0; i < g32(d, T(d) + T_NUMTREES); i++, tree += TREE_SIZE)
    {
        if (g16(d, tree + 0x1A) > 0)
        {
            return 0;
        }
    }

    return (leaf != 0) &&
        (ptr(d, leaf + 8) + g16(d, leaf + 0xC) * FACE_SIZE == ptr(d, T(d) + T_FACES) + g32(d, T(d) + T_NUMFACES) * FACE_SIZE);
}

/* The two triggers join the leaf of the unit's signals. Each floor is a new
 * tree of one leaf. */
static int add_planes(Drm *d)
{
    long nv = g32(d, T(d) + T_NUMVERTICES), nf = g32(d, T(d) + T_NUMFACES), trees = g32(d, T(d) + T_NUMTREES);
    long bottom = signal_face(d, SIGNAL_BOTTOM), leaf;
    int signal[PLANES], normal, box[6], i, k;

    if ((bottom == 0) || !planes_fit(d))
    {
        return 0;
    }

    normal = g16(d, bottom + 8);

    for (i = 0; i < PLANES; i++)
    {
        signal[i] = (i < 2) ? add_signal(d, (i == 0) ? SIGNAL_UP : SIGNAL_DOWN, 0) : 0xFFFF;
    }

    grow_terrain(d, 4 * PLANES, 2 * PLANES, FLOORS);
    leaf = signal_leaf(d);

    for (k = 0; k < 6; k++)
    {
        box[k] = g16(d, leaf + 0x10 + k * 2);
    }

    p16(d, leaf + 0xC, g16(d, leaf + 0xC) + 4);

    for (i = 0; i < PLANES; i++)
    {
        const short low[3] = { planes[i].x - planes[i].half, planes[i].y - planes[i].half, planes[i].z };
        const short high[3] = { planes[i].x + planes[i].half, planes[i].y + planes[i].half, planes[i].z };

        /* he comes to the lower trigger from below */
        put_square(d, nf + 2 * i, nv + 4 * i, i, (i == 0) ? -normal : normal, signal[i]);

        for (k = 0; k < 3; k++)
        {
            box[k] = ((i >= 2) || (low[k] < box[k])) ? low[k] : box[k];
            box[3 + k] = ((i >= 2) || (high[k] > box[3 + k])) ? high[k] : box[3 + k];
        }

        if (i >= 2)
        {
            put_tree(d, trees + i - 2, nf + 2 * i, 2, box, 3, i - 1);       /* not drawn, no collision */
            p32(d, ptr(d, T(d) + T_TREES) + (trees + i - 2) * TREE_SIZE + 0x1C, FIRST_ID + planes[i].spline);
        }
        else
        {
            put_bounds(d, leaf, box);
        }
    }

    return !d->bad;
}

static int add_scenes(Drm *d, Drm *ledge, Drm *cathy15)
{
    long shaft = hash_unit(SHAFT), ev;
    int index[SCENE_OBJECTS], i;

    if ((g32(d, T(d) + 0x08) != 0) || (ptr(d, L_EVENTS) != 0) || !add_planes(d))
    {
        return 0;
    }

    add_object_name(d, "spldum");
    add_intros(d, 0);
    add_intros(ledge, 1);
    ev = add_event(d, 1);

    for (i = LIFT; i <= LEDGE_MARKER; i++)
    {
        index[i] = event_object(d, ev, EVENT_ID_INSTANCE, 0, (i < INSIDE_MARKER) ? shaft : hash_unit(LEDGE), FIRST_ID + i);
    }

    for (i = 0; i < FLOORS; i++)
    {
        index[LIFT_FLOOR + i] = event_object(d, ev, EVENT_ID_TGROUP, i + 1, shaft, 0);
    }

    index[SCENE] = event_object(d, ev, EVENT_ID_EVENT, 1, shaft, 0);
    index[GOES_UP] = event_object(d, ev, EVENT_ID_SIGNAL, SIGNAL_UP, shaft, 0);
    index[GOES_DOWN] = event_object(d, ev, EVENT_ID_SIGNAL, SIGNAL_DOWN, shaft, 0);
    index[LEDGE_ROOM] = event_object(d, ev, EVENT_ID_AREA, 0, hash_unit(LEDGE), 0);

    return add_ride(d, ev, cathy15, RIDE_DOWN, index) && add_ride(d, ev, cathy15, RIDE_UP, index);
}

/* --- lair2's fan --- */

#define FAN_EVENT       7
#define LOST_UPDRAFT    436     /* the UniqueID of lair33's updraft, which no room has */

enum { FAN, FAN_CAMERA, FAN_TARGET, FAN_OBJECTS };

static const Part vent_parts[] =
{
    { EVENT_ID_EVENT, NULL, 1, FAN }, { EVENT_ID_INSTANCE, "campath", 1, FAN_CAMERA }, { EVENT_ID_INSTANCE, "campath", 2, FAN_TARGET }
};

/* cathy8's scene (event 1, action 3), one time, seen by the two cameras of
 * the room that no script names. It sets variable 3. lair9 sets variable 1,
 * which starts the fan in the event's own actions, also after a return. */
#define VENT_SCENE      3

static int add_vent_scene(Drm *d, long ev, Drm *cathy8, const int *index)
{
    const short ready[] = { IF, VARIABLE(index[FAN], 1), NUM(1), AND, VARIABLE(index[FAN], 3), NUM(0), AND, ENDIF };
    /* its vents, dust and sounds go, with their two timers */
    const short vents[] = { 1, ANY, ATTR(ATTR_SPLINE) }, control[] = { PLAYER, ATTR(ATTR_STARTCONTROL) }, wait[] = { TIMER(150) };
    int n = 0, from, added;
    short *w = disc_words(cathy8, 1, E_ACTIONS, VENT_SCENE, vent_parts, COUNT(vent_parts), index, &n);

    if (w != NULL)
    {
        from = find_statement(w, n, 0, vents, COUNT(vents));
        n = replace_words(w, n, from, find_statement(w, n, from, control, COUNT(control)), wait, COUNT(wait));
    }

    added = add_scene(d, ev, ready, COUNT(ready), w, n);
    free(w);

    return added;
}

static int add_fan_scene(Drm *d, Drm *cathy8)
{
    long ev = find_event(d, FAN_EVENT), unit = hash_unit("lair2"), code;
    long camera = find_intro(d, "campath", 7), target = find_intro(d, "campath", 8);
    int index[FAN_OBJECTS], n, from, to;
    short lost[] = { OBJ(0) }, *start;

    if ((ev == 0) || (d->body[ev + 4] != 2) || (camera == 0) || (target == 0) ||
        ((start = script_words(d, code = ptr(d, ptr(d, ev + E_ACTIONS) + 4), &n)) == NULL))
    {
        return 0;
    }

    /* The fan's start also shows the lost updraft. The game waits for it
     * forever (EVENT_DoAction), so that statement goes. */
    lost[1] = (short)event_object(d, ev, EVENT_ID_INSTANCE, 0, hash_unit(SHAFT), LOST_UPDRAFT);

    if ((from = find_statement(start, n, 0, lost, COUNT(lost))) >= 0)
    {
        to = statement_end(start, n, from);
        p16(d, code, n - (to - from));

        for (; to < n; from++, to++)
        {
            p16(d, ptr(d, code + 4) + from * 2, start[to]);
        }
    }

    free(start);
    index[FAN] = event_object(d, ev, EVENT_ID_EVENT, FAN_EVENT, unit, 0);
    index[FAN_CAMERA] = event_object(d, ev, EVENT_ID_INSTANCE, 0, unit, g32(d, camera + 0x14));
    index[FAN_TARGET] = event_object(d, ev, EVENT_ID_INSTANCE, 0, unit, g32(d, target + 0x14));

    return add_vent_scene(d, ev, cathy8, index);
}

/* --- textures --- */

#define L33             (1 << LAIR33)
#define R6              (1 << RETREAT6)
#define R7              (1 << RETREAT7)
#define R8              (1 << RETREAT8)
#define T10             (1 << TREAT10)
#define R1              (1 << RETREAT1)
#define R2              (1 << RETREAT2)
#define R3              (1 << RETREAT3)
#define R4              (1 << RETREAT4)
#define R5              (1 << RETREAT5)
#define R9              (1 << RETREAT9)
#define T11             (1 << TREAT11)
#define T12             (1 << TREAT12)
#define T13             (1 << TREAT13)
#define T14             (1 << TREAT14)

/* Each image that moves goes from its place in the file to its last one. Those
 * of the shaft stay. The places of the two warp gates' emblems (lost_levels.c)
 * stay free. */
static const ImageMove moves[] =
{
    { 0, 0, 64, 61, 1, 48, 254, 144, 63, 384, 255, L33 | R6 | R7 | R8 | T10, R6 | R7 },
    { 0, 61, 64, 63, 1, 96, 239, 272, 63, 240, 255, L33 | R6 | R7, R6 },
    { 32, 0, 64, 63, 1, 96, 245, 352, 127, 208, 254, L33 | R6 | R7 | R8 | T10, R6 | R7 },
    { 32, 63, 64, 63, 1, 48, 254, 288, 63, 496, 253, L33 | R6 | R7, R6 },
    { 64, 0, 64, 63, 1, 0, 253, 304, 63, 480, 253, L33 | R6 | R7, R6 },
    { 64, 63, 64, 63, 1, 0, 251, 320, 63, 464, 253, L33 | R6 | R7, R6 },
    { 96, 0, 64, 63, 1, 0, 253, 336, 63, 448, 253, L33 | R6 | R7, R6 },
    { 128, 0, 64, 63, 1, 0, 253, 352, 63, 432, 253, L33 | R6 | R7, R6 },
    { 160, 0, 64, 63, 1, 0, 253, 368, 63, 416, 253, L33 | R6 | R7, R6 },
    { 192, 0, 64, 63, 1, 0, 253, 416, 63, 400, 253, L33 | R6 | R7, R6 },
    { 208, 63, 64, 63, 0, 224, 255, 448, 0, 464, 255, L33 | R6 | R7 | R8 | T10, R6 | R7 },
    { 224, 0, 64, 63, 1, 0, 253, 432, 63, 336, 253, L33 | R6 | R7, R6 },
    { 224, 63, 64, 63, 0, 240, 255, 464, 0, 448, 255, L33 | R6 | R7 | R8 | T10, R6 | R7 },
    { 256, 0, 64, 63, 0, 192, 255, 112, 63, 160, 254, L33 | R6 | R7 | R8 | T10, R6 | R7 },
    { 272, 0, 64, 63, 0, 208, 255, 128, 63, 400, 255, L33 | R6 | R7 | R8 | T10, R6 | R7 },
    { 288, 0, 64, 63, 1, 0, 253, 368, 189, 320, 253, L33 | R6 | R7, R6 },
    { 320, 0, 64, 63, 1, 0, 253, 384, 0, 304, 253, L33 | R6 | R7, R6 },
    { 352, 0, 64, 63, 1, 0, 253, 368, 126, 0, 255, L33 | R6 | R7, R6 },
    { 384, 0, 64, 63, 1, 96, 239, 80, 189, 272, 253, L33 | R6 | R7, R6 },
    { 416, 0, 64, 63, 1, 96, 239, 352, 0, 384, 254, L33 | R6 | R7, R6 },
    { 0, 124, 64, 63, 1, 208, 236, 160, 63, 368, 255, R6 | R7 | R8 | T10, R7 },
    { 32, 126, 64, 63, 1, 96, 238, 176, 63, 352, 255, R6 | R7 | R8 | T10, R7 },
    { 64, 126, 64, 63, 1, 0, 242, 192, 63, 144, 253, R6 | R7 | R8 | T10, R7 },
    { 96, 126, 64, 63, 1, 208, 250, 448, 189, 288, 254, R6 | R7 | R8 | T10, R7 },
    { 112, 63, 64, 63, 1, 208, 243, 64, 126, 464, 254, R6 | R7 | R8 | T10, R7 },
    { 128, 126, 64, 63, 1, 0, 242, 80, 126, 448, 254, R6 | R7 | R8 | T10, R7 },
    { 144, 63, 64, 63, 1, 208, 243, 64, 189, 144, 254, R6 | R7 | R8 | T10, R7 },
    { 160, 126, 64, 63, 1, 208, 244, 112, 126, 416, 254, R6 | R7 | R8 | T10, R7 },
    { 176, 63, 64, 63, 1, 208, 250, 400, 0, 160, 253, R6 | R7 | R8 | T10, R7 },
    { 192, 126, 64, 63, 1, 208, 244, 464, 189, 128, 254, R6 | R7 | R8 | T10, R7 },
    { 224, 126, 64, 63, 1, 208, 243, 176, 126, 336, 254, R6 | R7 | R8 | T10, R7 },
    { 240, 63, 64, 63, 0, 256, 255, 368, 0, 288, 253, R6 | R7 | R8 | T10, R7 },
    { 256, 126, 64, 63, 1, 208, 250, 128, 173, 480, 255, R6 | R7 | R8 | T10, R7 },
    { 272, 63, 64, 63, 1, 256, 251, 224, 126, 240, 253, R6 | R7 | R8 | T10, R7 },
    { 288, 126, 64, 63, 1, 0, 242, 240, 126, 224, 253, R6 | R7 | R8 | T10, R7 },
    { 304, 63, 64, 63, 1, 208, 243, 256, 126, 208, 253, R6 | R7 | R8 | T10, R7 },
    { 320, 126, 64, 63, 1, 208, 243, 272, 126, 192, 253, R6 | R7 | R8 | T10, R7 },
    { 336, 63, 64, 63, 1, 208, 243, 288, 126, 176, 253, R6 | R7 | R8 | T10, R7 },
    { 352, 126, 64, 63, 1, 208, 240, 208, 126, 96, 253, R6 | R7 | R8 | T10, R7 },
    { 368, 63, 64, 63, 1, 208, 243, 304, 127, 112, 254, R6 | R7 | R8 | T10, R7 },
    { 384, 126, 64, 63, 1, 208, 240, 448, 63, 192, 254, R6 | R7 | R8 | T10, R7 },
    { 400, 63, 64, 63, 1, 208, 243, 192, 126, 176, 254, R6 | R7 | R8 | T10, R7 },
    { 416, 126, 64, 63, 1, 208, 250, 208, 63, 224, 254, R6 | R7 | R8 | T10, R7 },
    { 432, 63, 64, 63, 1, 208, 250, 96, 130, 128, 253, R6 | R7 | R8 | T10, R7 },
    { 448, 0, 63, 63, 2, 0, 0, 144, 173, 256, 253, R6 | R7 | R8 | T10, R7 },
    { 448, 126, 64, 63, 1, 96, 241, 224, 63, 256, 254, R6 | R7 | R8 | T10, R7 },
    { 464, 63, 64, 63, 1, 0, 251, 48, 189, 112, 253, R6 | R7 | R8 | T10, R7 },
    { 480, 126, 64, 63, 1, 208, 236, 160, 126, 272, 254, R6 | R7 | R8 | T10, R7 },
    { 208, 63, 64, 63, 0, 224, 255, 64, 63, 32, 253, R7 | R8 | R9, R8 },
    { 224, 63, 64, 63, 0, 240, 255, 16, 189, 160, 255, R7 | R8 | R9, R8 },
    { 0, 0, 64, 61, 1, 48, 254, 480, 189, 368, 254, R7 | T10 | R1 | T11 | T12 | T13 | T14, T10 | T12 | T13 | T14 },
    { 0, 61, 64, 15, 1, 256, 253, 496, 189, 288, 255, R7 | T10 | R1, T10 },
    { 288, 0, 64, 63, 1, 48, 254, 16, 126, 240, 254, R7 | T10 | R1 | R2 | R4 | T11, T10 | R1 | R2 },
    { 320, 0, 64, 63, 1, 48, 254, 0, 126, 480, 254, R7 | T10 | R1 | R2 | R4 | T11, T10 | R1 | R2 },
    { 352, 0, 64, 63, 1, 48, 254, 304, 0, 368, 253, R7 | T10 | R1 | R2 | R4 | T11, T10 | R1 | R2 },
    { 384, 0, 64, 63, 1, 96, 246, 320, 0, 96, 254, R7 | T10 | R1 | R2 | R4 | T11, T10 | R1 | R2 },
    { 96, 189, 64, 31, 1, 160, 229, 320, 189, 352, 253, T10 | R1 | R2 | T11, R1 },
    { 128, 173, 64, 63, 0, 144, 255, 256, 0, 384, 254, T10 | R1 | R2 | T11, R1 },
    { 160, 126, 64, 63, 0, 224, 255, 0, 189, 480, 253, T10 | R1 | R2 | T11, R1 },
    { 160, 189, 64, 15, 1, 208, 237, 288, 189, 320, 253, T10 | R1 | R2 | T11, R1 },
    { 176, 126, 64, 63, 0, 272, 255, 80, 63, 304, 254, T10 | R1 | R2 | T11, R1 },
    { 192, 126, 64, 63, 0, 288, 255, 64, 63, 320, 255, T10 | R1 | R2 | T11, R1 },
    { 208, 126, 64, 63, 0, 304, 255, 336, 0, 496, 253, T10 | R1 | R2 | T11, R1 },
    { 224, 63, 64, 63, 1, 160, 233, 384, 0, 336, 253, T10 | R1 | R2 | T11, R1 },
    { 224, 126, 64, 63, 0, 320, 255, 16, 0, 336, 255, T10 | R1 | R2 | T11, R1 },
    { 240, 126, 64, 63, 0, 336, 255, 80, 189, 48, 254, T10 | R1 | R2 | T11, R1 },
    { 256, 0, 64, 63, 1, 256, 253, 352, 0, 416, 253, T10 | R1 | R2 | T11, R1 },
    { 256, 126, 64, 63, 0, 352, 255, 272, 0, 272, 253, T10 | R1 | R2 | T11, R1 },
    { 272, 126, 64, 63, 0, 368, 255, 32, 189, 320, 254, T10 | R1 | R2 | T11, R1 },
    { 288, 126, 64, 63, 0, 384, 255, 432, 63, 432, 253, T10 | R1 | R2 | T11, R1 },
    { 304, 126, 64, 63, 0, 400, 255, 240, 63, 304, 253, T10 | R1 | R2 | T11, R1 },
    { 352, 126, 64, 63, 0, 448, 255, 16, 189, 464, 253, T10 | R1 | R2 | T11, R1 },
    { 384, 126, 64, 63, 0, 464, 255, 384, 126, 496, 254, T10 | R1 | R2 | T11, R1 },
    { 400, 126, 64, 63, 0, 480, 255, 400, 126, 64, 254, T10 | R1 | R2 | T11, R1 },
    { 432, 63, 64, 63, 1, 160, 229, 288, 0, 448, 253, T10 | R1 | R2 | T11, R1 },
    { 0, 126, 64, 63, 1, 256, 251, 400, 0, 176, 254, R1 | R2 | R4, R2 },
    { 0, 189, 32, 63, 1, 256, 253, 368, 0, 256, 254, R1 | R2 | R4, R2 },
    { 16, 189, 32, 63, 1, 208, 243, 376, 0, 224, 255, R1 | R2 | R4, R2 },
    { 32, 189, 32, 63, 1, 256, 251, 64, 189, 128, 254, R1 | R2 | R4, R2 },
    { 48, 189, 32, 63, 1, 256, 253, 48, 189, 208, 255, R1 | R2 | R4, R2 },
    { 64, 63, 64, 63, 1, 96, 236, 128, 173, 144, 254, R1 | R2 | R4, R2 },
    { 64, 189, 32, 63, 1, 256, 253, 72, 189, 400, 253, R1 | R2 | R4, R2 },
    { 80, 189, 32, 63, 1, 256, 253, 224, 63, 448, 255, R1 | R2 | R4, R2 },
    { 144, 63, 64, 63, 1, 256, 251, 208, 126, 464, 255, R1 | R2 | R4, R2 },
    { 144, 173, 32, 63, 1, 256, 253, 192, 126, 272, 254, R1 | R2 | R4, R2 },
    { 176, 63, 64, 63, 1, 160, 235, 192, 63, 352, 255, R1 | R2 | R4, R2 },
    { 208, 63, 64, 63, 0, 240, 255, 144, 173, 160, 254, R1 | R2 | R4, R2 },
    { 256, 63, 32, 63, 1, 256, 253, 224, 126, 208, 254, R1 | R2 | R4, R2 },
    { 0, 0, 64, 63, 0, 112, 255, 176, 63, 336, 254, R2 | R3 | R4 | R5, R3 | R4 | R5 },
    { 16, 0, 64, 63, 0, 128, 255, 304, 167, 112, 255, R2 | R3 | R4 | R5, R3 | R4 | R5 },
    { 160, 63, 128, 127, 0, 112, 254, 464, 127, 496, 253, R3 | R5, R3 },
    { 192, 0, 64, 63, 0, 96, 255, 448, 63, 288, 253, R2 | R3 | R4 | R5, R3 | R4 | R5 },
    { 208, 0, 64, 63, 0, 192, 255, 160, 63, 128, 255, R2 | R3 | R4 | R5, R3 | R4 | R5 },
    { 224, 0, 64, 63, 0, 144, 255, 160, 126, 224, 254, R2 | R3 | R4 | R5, R3 | R4 | R5 },
    { 240, 0, 64, 63, 0, 208, 255, 176, 126, 384, 253, R2 | R3 | R4 | R5, R3 | R4 | R5 },
    { 304, 127, 64, 63, 0, 224, 254, 160, 189, 480, 254, R3 | R5, R3 },
    { 352, 127, 64, 63, 0, 256, 254, 240, 0, 272, 252, R3 | R5, R3 },
    { 416, 0, 64, 63, 0, 160, 255, 0, 0, 144, 255, R2 | R3 | R4 | R5, R3 | R4 | R5 },
    { 416, 126, 64, 63, 0, 496, 255, 16, 0, 304, 253, R3 | R5, R3 },
    { 432, 0, 64, 63, 0, 176, 255, 352, 167, 352, 254, R2 | R3 | R4 | R5, R3 | R4 | R5 },
    { 432, 126, 64, 63, 0, 0, 254, 416, 0, 80, 252, R3 | R5, R3 },
    { 448, 0, 128, 127, 0, 16, 254, 416, 126, 128, 252, R3 | R5, R3 },
    { 464, 127, 64, 63, 0, 336, 254, 256, 0, 304, 252, R3 | R5, R3 },
    { 480, 127, 64, 63, 0, 352, 254, 448, 0, 208, 253, R3 | R5, R3 },
    { 0, 61, 64, 63, 1, 208, 250, 256, 167, 464, 254, R1 | T11 | T12 | T13 | T14, T11 | T12 | T13 },
    { 32, 63, 64, 63, 1, 208, 250, 288, 126, 448, 254, R1 | T11 | T12 | T13 | T14, T11 | T12 | T13 },
    { 64, 63, 64, 63, 1, 0, 253, 0, 0, 176, 255, R1 | T11 | T12 | T13 | T14, T11 | T12 | T13 },
    { 112, 63, 64, 63, 0, 112, 255, 272, 126, 112, 255, R1 | T11 | T12 | T13 | T14, T11 | T12 | T13 },
    { 128, 63, 64, 63, 0, 208, 255, 240, 126, 384, 255, R1 | T11 | T12 | T13 | T14, T11 | T12 | T13 },
    { 192, 63, 64, 63, 0, 176, 255, 160, 126, 416, 254, R1 | T11 | T12 | T13 | T14, T11 | T12 | T13 },
    { 256, 63, 4, 1, 0, 240, 255, 96, 189, 112, 254, R1 | T11 | T12, T11 },
    { 448, 0, 64, 63, 1, 208, 251, 304, 167, 304, 255, R1 | T11 | T12 | T13 | T14, T11 | T12 | T13 },
    { 0, 124, 64, 63, 1, 208, 251, 0, 63, 400, 254, T11 | T12 | T13, T12 },
    { 32, 126, 64, 63, 1, 208, 237, 16, 63, 432, 254, T11 | T12 | T13, T12 },
    { 224, 63, 64, 63, 1, 208, 251, 112, 63, 208, 255, T11 | T12 | T13, T12 },
    { 256, 0, 64, 63, 1, 208, 251, 464, 189, 128, 253, T11 | T12 | T13, T12 },
    { 272, 63, 64, 63, 1, 208, 251, 128, 63, 144, 253, T11 | T12 | T13, T12 },
    { 288, 0, 64, 63, 1, 208, 251, 176, 126, 160, 253, T11 | T12 | T13, T12 },
    { 304, 63, 64, 63, 1, 208, 251, 448, 0, 96, 253, T11 | T12 | T13, T12 },
    { 320, 0, 64, 63, 1, 208, 240, 352, 126, 208, 253, T11 | T12 | T13, T12 },
    { 336, 63, 64, 63, 1, 208, 244, 224, 126, 0, 253, T11 | T12 | T13, T12 },
    { 352, 0, 64, 63, 1, 208, 251, 32, 63, 336, 254, T11 | T12 | T13, T12 },
    { 368, 63, 64, 63, 1, 208, 244, 464, 0, 288, 255, T11 | T12 | T13, T12 },
    { 384, 0, 64, 63, 1, 208, 237, 48, 63, 352, 254, T11 | T12 | T13, T12 },
    { 400, 63, 64, 63, 1, 208, 251, 496, 189, 352, 255, T11 | T12 | T13, T12 },
    { 432, 63, 64, 63, 1, 208, 251, 192, 63, 112, 253, T11 | T12 | T13, T12 },
    { 0, 124, 64, 63, 1, 48, 254, 16, 126, 352, 252, T13 | T14, T14 },
    { 0, 187, 64, 63, 1, 256, 253, 16, 189, 448, 255, T13 | T14, T14 },
    { 64, 0, 64, 63, 1, 0, 253, 64, 0, 448, 252, T13 | T14, T14 },
    { 64, 126, 64, 63, 1, 256, 253, 0, 126, 240, 252, T13 | T14, T14 },
    { 96, 126, 64, 63, 1, 256, 253, 368, 126, 368, 252, T13 | T14, T14 },
    { 128, 126, 64, 63, 1, 256, 253, 16, 0, 288, 252, T13 | T14, T14 },
    { 160, 126, 64, 63, 1, 256, 253, 80, 63, 48, 252, T13 | T14, T14 },
    { 224, 126, 64, 63, 1, 256, 253, 416, 126, 64, 252, T13 | T14, T14 },
    { 256, 126, 64, 63, 1, 208, 242, 80, 0, 320, 252, T13 | T14, T14 },
    { 288, 126, 64, 63, 1, 256, 253, 0, 189, 272, 252, T13 | T14, T14 },
    { 352, 126, 64, 63, 1, 0, 253, 480, 126, 144, 252, T13 | T14, T14 },
    { 416, 126, 64, 63, 1, 0, 253, 496, 126, 400, 252, T13 | T14, T14 },
    { 464, 63, 64, 63, 1, 256, 253, 432, 126, 368, 255, T13 | T14, T14 },
    { 480, 126, 64, 63, 1, 0, 253, 64, 63, 224, 253, T13 | T14, T14 }
};

/* Images that stay at their places, which are free in the blocks of more rooms */
static const SharedImage copies[] =
{
    { TREAT10, R1, 256, 63, 16, 63, 272, 255, 16 },
    { RETREAT1, T10, 32, 0, 16, 63, 0, 255, 16 },
    { RETREAT1, T10, 48, 0, 16, 63, 16, 255, 16 },
    { RETREAT1, R7, 128, 0, 16, 63, 32, 255, 16 },
    { RETREAT1, R7, 144, 0, 16, 63, 48, 255, 16 },
    { RETREAT1, T10, 128, 126, 32, 47, 96, 250, 256 },
    { RETREAT1, T10, 320, 126, 16, 63, 416, 255, 16 },
    { RETREAT1, T10, 336, 126, 16, 63, 432, 255, 16 },
    { RETREAT1, T10, 368, 126, 16, 63, 96, 246, 256 },
    { RETREAT1, T10, 416, 126, 16, 63, 496, 255, 16 },
    { RETREAT1, T10, 432, 126, 16, 63, 96, 245, 256 },
    { RETREAT1, T10, 448, 126, 16, 63, 96, 239, 256 },
    { RETREAT1, T10, 464, 126, 16, 63, 0, 254, 16 },
    { RETREAT1, T10, 480, 126, 16, 63, 16, 254, 16 },
    { RETREAT1, T10, 496, 126, 16, 63, 32, 254, 16 },
    { TREAT11, R1, 144, 63, 16, 63, 128, 255, 16 },
    { TREAT11, R1, 160, 63, 16, 63, 144, 255, 16 },
    { TREAT11, R1, 176, 63, 16, 63, 160, 255, 16 },
    { TREAT11, R1, 208, 63, 16, 63, 192, 255, 16 },
    { TREAT14, T13, 256, 0, 32, 63, 208, 244, 256 },
    { TREAT14, T13, 288, 0, 32, 63, 48, 254, 256 },
    { TREAT14, T13, 320, 0, 32, 63, 208, 243, 256 },
    { TREAT14, T13, 352, 0, 32, 63, 48, 254, 256 },
    { TREAT14, T13, 384, 0, 32, 63, 208, 251, 256 },
    { TREAT14, T13, 224, 63, 32, 63, 208, 240, 256 },
    { TREAT14, T13, 272, 63, 32, 63, 48, 254, 256 },
    { TREAT14, T13, 304, 63, 32, 63, 48, 254, 256 },
    { TREAT14, T13, 336, 63, 32, 63, 208, 251, 256 },
    { TREAT14, T13, 368, 63, 32, 63, 208, 244, 256 },
    { TREAT14, T13, 400, 63, 32, 63, 48, 254, 256 },
    { TREAT14, T13, 432, 63, 32, 63, 48, 254, 256 },
    { TREAT14, T13, 32, 126, 32, 63, 256, 253, 256 },
    { RETREAT9, R8, 0, 0, 32, 127, 416, 196, 16 },
    { RETREAT9, R8, 32, 0, 16, 63, 416, 208, 16 },
    { RETREAT9, R8, 48, 0, 16, 63, 416, 197, 16 },
    { RETREAT9, R8, 304, 0, 16, 63, 432, 248, 16 },
    { RETREAT9, R8, 336, 0, 32, 127, 432, 254, 16 },
    { RETREAT9, R8, 384, 0, 16, 63, 432, 242, 16 },
    { RETREAT9, R8, 432, 0, 16, 31, 416, 195, 16 },
    { RETREAT9, R8, 432, 32, 16, 63, 432, 225, 16 },
    { RETREAT9, R8, 304, 64, 16, 63, 416, 193, 16 },
    { RETREAT9, R8, 320, 64, 16, 127, 416, 213, 16 },
    { RETREAT9, R8, 368, 64, 16, 63, 432, 228, 16 },
    { RETREAT9, R8, 384, 64, 16, 63, 432, 241, 16 },
    { RETREAT9, R8, 416, 65, 16, 63, 80, 251, 16 },
    { RETREAT9, R8, 496, 66, 16, 63, 80, 252, 16 },
    { RETREAT9, R8, 96, 67, 16, 63, 80, 253, 16 },
    { RETREAT9, R8, 432, 96, 16, 63, 432, 224, 16 },
    { RETREAT9, R8, 0, 128, 16, 63, 416, 255, 16 },
    { RETREAT9, R8, 368, 128, 16, 63, 432, 227, 16 },
    { RETREAT9, R8, 384, 128, 16, 63, 416, 218, 16 },
    { RETREAT9, R8, 416, 128, 16, 63, 416, 192, 16 },
    { RETREAT9, R8, 432, 160, 16, 63, 432, 243, 16 },
    { RETREAT9, R8, 304, 192, 16, 63, 432, 251, 16 },
    { RETREAT9, R8, 320, 192, 16, 63, 416, 194, 16 },
    { RETREAT9, R8, 368, 192, 16, 63, 432, 226, 16 },
    { RETREAT9, R8, 384, 192, 16, 63, 416, 212, 16 },
    { RETREAT9, R8, 400, 192, 16, 63, 432, 249, 16 },
    { RETREAT9, R8, 496, 192, 8, 63, 432, 253, 16 },
    { RETREAT9, R8, 416, 221, 16, 31, 432, 252, 16 }
};

/* --- the files --- */

/* NULL, or what is not as expected */
static const char *change_rooms(Drm *level, LinkRoom *room, Drm *cathy15, Drm *cathy8)
{
    int i;

    for (i = RETREAT6; i < LEVELS; i++)
    {
        room[i].level = &level[i];
        room[i].some = (i > RETREAT7);      /* `moves` has each image of the first two */
    }

    if (!move_images(room, ROOMS, moves, COUNT(moves)) ||
        !copy_images(&level[LAIR33], room[LAIR33].image, room[RETREAT6].image))
    {
        return "the textures are not as expected";
    }

    share_images(room, copies, COUNT(copies));

    if (!link_doorway(&level[LAIR33], 74, LEDGE, 75) || !link_doorway(&level[RETREAT6], 75, SHAFT, 74) ||
        !link_doorway(&level[LAIR33], 76, LEDGE, 77) || !link_doorway(&level[RETREAT6], 77, SHAFT, 76))
    {
        return "the doorways are not as expected";
    }

    if (!add_scenes(&level[LAIR33], &level[RETREAT6], cathy15))
    {
        return SHAFT " has scenes already, or its triggers or the disc's cathy15 are not as expected";
    }

    if (!add_fan_scene(&level[LAIR2], cathy8))
    {
        return "lair2's fan or the disc's cathy8 is not as expected";
    }

    name_music(&level[LAIR2], "ml");
    name_music(&level[LAIR33], "ml");

    for (i = RETREAT6; i < LEVELS; i++)
    {
        name_music(&level[i], "kn");
    }

    return NULL;
}

static int load_room(UncutReadFile read, void *ctx, const char *unit, Drm *d)
{
    char path[64];
    unsigned char *file;
    long size;
    int loaded;

    area_path(unit, "drm", path, sizeof(path));
    file = read(ctx, path, &size);
    loaded = (file != NULL) && level_load(d, file, size);
    free(file);

    return loaded;
}

int uncut_lair_retreat(UncutReadFile read, UncutAddFile add, void *ctx, char *report, size_t reportSize)
{
    static const char *const name[ROOMS] =
    {
        "lair2", SHAFT, LEDGE, "retreat7", "retreat8", "treat10", "retreat1", "retreat2", "retreat3", "retreat4", "retreat5", "treat11",
        "treat12", "treat13", "treat14", "retreat9"
    };
    const char *why = NULL;
    Drm level[LEVELS], cathy15 = { 0 }, cathy8 = { 0 };
    LinkRoom room[ROOMS] = { { NULL, NULL } };
    unsigned char *out[LEVELS] = { NULL };
    long size[LEVELS], n;
    char path[64];
    int i;

    memset(level, 0, sizeof(level));

    for (i = 0; i < ROOMS; i++)
    {
        area_path(name[i], "crm", path, sizeof(path));
        room[i].image = read(ctx, path, &n);
        why = ((room[i].image != NULL) && (n == CRM_SIZE)) ? why : "a room's file is missing or not as expected";

        if ((i < LEVELS) && !load_room(read, ctx, name[i], &level[i]))
        {
            why = "a room's file is missing or not as expected";
        }
    }

    if (!load_room(read, ctx, "cathy15", &cathy15) || !load_room(read, ctx, "cathy8", &cathy8))
    {
        why = "the disc's cathy15 or cathy8 is missing or not as expected";
    }

    why = (why == NULL) ? change_rooms(level, room, &cathy15, &cathy8) : why;
    drm_free(&cathy15);
    drm_free(&cathy8);

    for (i = 0; (why == NULL) && (i < LEVELS); i++)
    {
        why = (!level[i].bad && ((out[i] = drm_save(&level[i], &size[i])) != NULL)) ? NULL : "a room is not as expected";
    }

    for (i = 0; i < ROOMS; i++)
    {
        if ((why == NULL) && (i != LAIR2))
        {
            area_path(name[i], "crm", path, sizeof(path));
            add(ctx, path, room[i].image, CRM_SIZE);
        }

        free(room[i].image);

        if (i < LEVELS)
        {
            if (why == NULL)
            {
                area_path(name[i], "drm", path, sizeof(path));
                add(ctx, path, out[i], size[i]);
            }

            free(out[i]);
            drm_free(&level[i]);
        }
    }

    snprintf(report, reportSize, "%s", (why == NULL) ? "two doorways, the ride up and the way down, lair2's fan" : why);

    return why == NULL;
}
