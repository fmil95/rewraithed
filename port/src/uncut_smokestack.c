/*
 * -uncut: the snow canyon leads to the Smokestack, as in the February
 * prototype. mrlock3 of the Lost Levels is the stair hall between them. This
 * file writes into copies of the rooms:
 *
 *  - The canyon (mrlock2) is that of the April prototype, the last one with the
 *    arch that fits the hall's doorway. It has the monsters, the objects, the
 *    fireplaces and the camera of the disc's canyon.
 *  - A door stands in the tunnel behind the arch. A wall switch beside the arch
 *    opens it, with the script of lair7's door. It stays open, because nothing
 *    inside could open it. The door is a copy of lair7's with the arch's shape,
 *    and has its textures in the canyon's block.
 *  - The Smokestack's doors of the same kind (lair7, lair17 and lair21) sink
 *    into the ground. Their scripts need a path to move them.
 *  - The room before the canyon and its two caves (uncut_morlock_caves.c) are
 *    part of this way, because they share texture blocks with the canyon.
 *  - The Smokestack's puzzle with the water (uncut_morlock_water.c).
 *  - The Spirit Glyph's pickup at the altar (ispirit) is from April's disc. The
 *    retail disc lacks it.
 *  - The textures that each room shows of the others (uncut_link.c).
 *
 * Called from uncut_routes.c.
 */
#include <math.h>
#include <string.h>

#include "uncut_routes.h"
#include "uncut_script.h"

enum
{
    MRLOCK2, MRLOCK3, LAIR9, MRLOCK1, MRLOCK7, MRLOCK8, HUBB3, DOOR, LAIR7, LAIR17, LAIR21, CITY20, MRLOCK4, MRLOCK5, MRLOCK6, MRLOCK10,
    LAIR6, LAIR16, LAIR20, LAIR31, RETAIL2, RETAIL1, RETAIL7, RETAIL8, NIGHTA5, PICKUP, FILES
};

#define DOOR_ID         6527    /* UniqueIDs (lost_levels.c, NEW_UNIQUE_ID): 6527, 6528 and 6530 to 6535 */
#define SWITCH_ID       6528
#define MARKER_ID       6530
#define MARKERS         6
#define NEW_DOOR        "mrdoorc"
#define FLOOR_Z         -5118   /* in front of the arch */

/* The door's model is built at an angle, and one of its corners is its origin. */
#define DOOR_TURN       -831    /* of 4096: the way it faces -y */
#define TURN            (3.14159265358979 * 2 / 4096)
#define DOOR_MIDDLE     953     /* from its origin, along it */
#define DOOR_CORNERS    40

/* --- the canyon's contents --- */

/* The disc's objects that come along, on April's floor at their old places.
 * Those with a place here stood on the porch: the sluagh wait in front of the
 * arch, and the two fires burn on its towers. */
static const Content contents[] =
{
    { "ronin", 1, 0, 0, -15 }, { "ronin", 2, 0, 0, -355 }, { "sluagh", 1, -4266, -15230, -640 }, { "sluagh", 2, -3775, -15376, -640 },
    { "EAGGOT", 1 }, { "boldasd", 1 }, { "boldasd", 2, 0, 0, 166 }, { "boldasd", 4 }, { "boldasd", 5, 0, 0, 188 },
    { "boldasd", 6, 0, 0, 121 }, { "blaze", 1 }, { "blaze", 2, -1759, -12947, -721 }, { "blaze", 3, -5599, -12947, -721 }
};

static const char *const objects[] = { "blaze", "boldasd", "ronin", "sluagh", "plswtch", NEW_DOOR };

/* The dial, the porch's doors and their scene do not come along. */
static const Contents canyon =
{
    contents, COUNT(contents), objects, COUNT(objects), { 0, 0, 0 }, MARKER_ID, MARKERS
};

/* Where ronin 2 walks. The first place is in the tunnel now, so it comes out.
 * April's floor is `up` higher there. */
static int add_walk(Drm *d, Drm *retail)
{
    static const short up[] = { -584, 298, -159, -308, -183, -240 };
    long place = ptr(retail, L_PLAN_MARKERS + 4);
    int i;

    for (i = 0; i < COUNT(up); i++, place += 8)
    {
        const short at[3] = { g16(retail, place), g16(retail, place + 2) - ((i == 0) ? 2000 : 0), g16(retail, place + 4) + up[i] };

        add_plan_marker(d, at, g16(retail, place + 6));
    }

    return (g32(retail, L_PLAN_MARKERS) == COUNT(up)) && !retail->bad && !d->bad;
}

/* The disc's fireplaces are terrain groups. One fire has a heap of embers (2) and
 * its logs (3). The bowls of the two others are one group, on the two sides of
 * `between`. Each fireplace stays under its fire. */
static int add_fireplaces(Drm *d, Drm *retail)
{
    static const struct { short group, fire, look[3]; } part[] = { { 2, 1 }, { 3, 1 }, { 5, 2, { 1, -1, 0 } }, { 5, 3, { -1, 1, 0 } } };
    static const short between[3] = { -3316, -11308, 0 };
    int i, k, shift[3];

    for (i = 0; i < COUNT(part); i++)
    {
        long fire = find_intro(d, "blaze", part[i].fire), old = find_intro(retail, "blaze", part[i].fire);

        for (k = 0; k < 3; k++)
        {
            shift[k] = g16(d, fire + 0x20 + k * 2) - g16(retail, old + 0x20 + k * 2);
        }

        if ((fire == 0) || (old == 0) || !take_group(d, retail, part[i].group, between, part[i].look, shift))
        {
            return 0;
        }
    }

    return 1;
}

/* --- the doors --- */

#define DOOR_FRAMES     75      /* the scripts' number */
#define DOOR_DEPTH      2480    /* the door is 1920 high */

static const PathKey door_path[2] = { { DOOR_FRAMES, { 0, 0, 0 } }, { 0, { 0, 0, -DOOR_DEPTH } } };

/* a door that has scripts gets its path */
static int sink_door(Drm *d, int num)
{
    long it = find_intro(d, "dndoor", num);
    short at[3];
    int k;

    if ((it == 0) || (ptr(d, it + 0x38) != 0))
    {
        return 0;
    }

    for (k = 0; k < 3; k++)
    {
        at[k] = (short)g16(d, it + 0x20 + k * 2);
    }

    put_path(d, it, "dndoor", num, g32(d, it + 0x14), at, door_path, 2);

    return 1;
}

enum { SWITCH, SCENE, DOOR_PROP, LOADED, SCENE_OBJECTS };

/* The door and its switch, with the script that opens lair7's door. After a
 * return the door is down again. */
static int add_door(Drm *d, long it, Drm *lair7)
{
    /* The door is 460 inside the tunnel: from the canyon, the floor hides it
     * well when it sinks. The switch is on the wall beside the arch. It faces
     * -y, and works only for a Raziel on its own height. */
    static const short door_at[3] = { -3688 - DOOR_MIDDLE, -13055, FLOOR_Z }, switch_at[3] = { -4980, -13364, FLOOR_Z };
    static const Part opens[] =
    {
        { EVENT_ID_INSTANCE, "plswtch", 0, SWITCH }, { EVENT_ID_EVENT, NULL, 2, SCENE }, { EVENT_ID_INSTANCE, "dndoor", 3, DOOR_PROP }
    };
    static const short loaded[] = { LOADED_WITH(LOADED, SCENE, 1, AND) };
    static const short down[] = { DO, OBJ(DOOR_PROP), ATTR(ATTR_SPLINE), ATTR(ATTR_FRAME), NUM(DOOR_FRAMES), SET, DONE };
    long unit = hash_unit("mrlock2"), ev;
    int index[SCENE_OBJECTS];

    put_path(d, it, NEW_DOOR, 0, DOOR_ID, door_at, door_path, 2);
    p16(d, it + 0x1C, DOOR_TURN);
    put_intro(d, it + INTRO_SIZE, "plswtch", 0, SWITCH_ID, switch_at);
    ev = add_event(d, 2);
    index[SWITCH] = event_object(d, ev, EVENT_ID_INSTANCE, 0, unit, SWITCH_ID);
    index[SCENE] = event_object(d, ev, EVENT_ID_EVENT, 2, unit, 0);
    index[DOOR_PROP] = event_object(d, ev, EVENT_ID_INSTANCE, 0, unit, DOOR_ID);
    index[LOADED] = event_object(d, ev, EVENT_ID_SIGNAL, -4, unit, 0);

    if (!add_disc_scene(d, ev, lair7, 2, 0, opens, COUNT(opens), index, NULL, 0))
    {
        return 0;
    }

    add_action(d, ev, loaded, COUNT(loaded), down, COUNT(down), index);

    return !d->bad;
}

/* the door's copy has its own name */
static int rename_door(Drm *d)
{
    long i;
    int n = 0;

    for (i = 0; i + 8 <= d->size; i += 4)
    {
        if (memcmp(d->body + i, "dndoor__", 8) == 0)
        {
            memcpy(d->body + i, NEW_DOOR "_", 8);
            n++;
        }
    }

    return n > 0;
}

/* The arch and the tunnel behind it are 1920 wide at the floor and 960 at the
 * top, 1920 higher. The door's rows of corners are where the wall's are. So only
 * those at its two edges move, and its emblem keeps its shape. 1, or 0 for
 * another model. */
static int fit_arch(Drm *d)
{
    double c = cos(DOOR_TURN * TURN), s = sin(DOOR_TURN * TURN);
    long model = ptr(d, ptr(d, 0x0C)), corners = ptr(d, model + 0x04), count = g32(d, model), i;

    if ((model == 0) || (corners == 0) || (count != DOOR_CORNERS))
    {
        return 0;
    }

    for (i = 0; i < count; i++)
    {
        long v = corners + i * 8;
        double along = g16(d, v) * c - g16(d, v + 2) * s - DOOR_MIDDLE, across = g16(d, v) * s + g16(d, v + 2) * c;
        double edge = 960 - g16(d, v + 4) / 4.0;

        if (fabs(along) > 640)
        {
            along = ((along < 0) ? -edge : edge) + DOOR_MIDDLE;
            p16(d, v, (int)rint(along * c + across * s));
            p16(d, v + 2, (int)rint(across * c - along * s));
        }
    }

    return !d->bad;
}

/* --- textures --- */

#define M2              (1 << MRLOCK2)
#define M3              (1 << MRLOCK3)
#define L9              (1 << LAIR9)
#define M1              (1 << MRLOCK1)
#define M4              (1 << MRLOCK4)
#define M5              (1 << MRLOCK5)
#define M6              (1 << MRLOCK6)
#define M7              (1 << MRLOCK7)
#define M8              (1 << MRLOCK8)
#define H3              (1 << HUBB3)
#define R2              (1 << RETAIL2)
#define DR              (1 << DOOR)
#define L6              (1 << LAIR6)
#define L7              (1 << LAIR7)
#define L16             (1 << LAIR16)
#define L17             (1 << LAIR17)
#define L20             (1 << LAIR20)
#define L21             (1 << LAIR21)
#define L31             (1 << LAIR31)

/* Each image that moves goes from its place in the file to its last one. The
 * canyon, mrlock1 and mrlock7 have many images that hubb3 has too. So their
 * blocks start as hubb3's, and those images point at hubb3's. Two of lair9's go
 * to the place of one that looks the same. Images of 64 lines lose one.
 *
 * Some blocks do not have room for all images of the rooms beside them (`known`
 * in port/tests/disc/disc.c). mrlock3's has those of the canyon that show in more
 * than one of 4,000 sight lines. The bowls are too high to be seen from there. The
 * places of the objects that draw from a room's block (dndoor, trifrca) stay.
 *
 * mrlock6's block has Turel's pictures too (morboss), at the places of mrlock5's.
 * It has room for two of these: the ones that show the most from the arena. */
static const ImageMove moves[] =
{
    { 0, 0, 64, 64, 0, 192, 247, 208, 192, 80, 224, 0, M1 | M7 },
    { 112, 192, 64, 64, 0, 384, 168, 208, 192, 80, 224, 0, M2 },
    { 0, 64, 64, 64, 0, 192, 246, 208, 64, 80, 226, 0, M1 | M7 },
    { 128, 0, 64, 64, 0, 384, 171, 208, 64, 80, 226, 0, M2 },
    { 0, 128, 64, 64, 0, 192, 243, 208, 0, 80, 227, 0, M1 | M7 },
    { 64, 64, 64, 64, 0, 384, 154, 208, 0, 80, 227, 0, M2 },
    { 16, 0, 64, 64, 0, 0, 226, 224, 128, 80, 221, 0, M1 | M7 },
    { 80, 64, 64, 64, 0, 384, 150, 224, 128, 80, 221, 0, M2 },
    { 16, 64, 64, 64, 0, 192, 249, 64, 63, 16, 126, M2 | M3 | M1 | M7 | M8 | H3, M1 | M7, 63 },
    { 96, 192, 64, 64, 0, 384, 144, 64, 63, 16, 126, 0, M2, 63 },
    { 16, 128, 64, 64, 0, 192, 248, 256, 64, 416, 206, 0, M1 | M7 },
    { 80, 192, 64, 64, 0, 384, 148, 256, 64, 416, 206, 0, M2 },
    { 32, 0, 64, 64, 0, 192, 242, 224, 0, 80, 223, 0, M1 | M7 },
    { 64, 192, 64, 64, 0, 384, 152, 224, 0, 80, 223, 0, M2 },
    { 32, 64, 64, 64, 0, 32, 252, 256, 192, 432, 233, 0, M1 | M7 },
    { 64, 128, 64, 64, 0, 384, 153, 256, 192, 432, 233, 0, M2 },
    { 48, 192, 64, 64, 0, 192, 226, 288, 63, 16, 127, M2 | M3 | M1 | M7 | M8 | H3, M1 | M7, 63 },
    { 96, 0, 64, 64, 0, 384, 147, 288, 63, 16, 127, 0, M2, 63 },
    { 144, 0, 64, 64, 0, 0, 240, 480, 64, 432, 245, 0, M1 | M7 },
    { 128, 132, 64, 64, 0, 384, 224, 480, 64, 432, 245, 0, M2 },
    { 144, 64, 64, 64, 0, 0, 239, 464, 64, 80, 192, 0, M1 },
    { 176, 128, 64, 64, 0, 384, 250, 464, 64, 80, 192, 0, M2 },
    { 144, 128, 64, 64, 0, 0, 238, 336, 192, 416, 216, 0, M1 | M7 },
    { 448, 0, 64, 64, 0, 384, 223, 336, 192, 416, 216, 0, M2 },
    { 144, 192, 64, 64, 0, 0, 237, 192, 128, 80, 229, 0, M1 | M7 },
    { 432, 64, 64, 64, 0, 128, 65, 192, 128, 80, 229, 0, M2 },
    { 160, 0, 64, 64, 0, 0, 236, 416, 128, 400, 254, M2 | M3 | M1 | M7 | M8 | H3, M1 | M7, 63 },
    { 272, 192, 64, 64, 0, 384, 233, 416, 128, 400, 254, 0, M2, 63 },
    { 160, 64, 64, 64, 0, 0, 235, 192, 64, 416, 214, 0, M1 },
    { 64, 0, 64, 64, 0, 384, 248, 192, 64, 416, 214, 0, M2 },
    { 160, 128, 64, 64, 0, 0, 234, 240, 128, 80, 217, 0, M1 },
    { 112, 64, 64, 64, 0, 384, 227, 240, 128, 80, 217, 0, M2 },
    { 160, 192, 64, 64, 0, 0, 233, 16, 128, 432, 232, 0, M1 },
    { 256, 128, 64, 64, 0, 384, 231, 16, 128, 432, 232, 0, M2 },
    { 176, 0, 64, 64, 0, 0, 232, 80, 64, 432, 229, 0, M1 },
    { 176, 0, 64, 64, 0, 384, 249, 80, 64, 432, 229, 0, M2 },
    { 176, 64, 64, 64, 0, 192, 239, 240, 192, 80, 216, 0, M1 | M7 },
    { 224, 64, 64, 64, 0, 128, 67, 240, 192, 80, 216, 0, M2 },
    { 176, 192, 64, 64, 0, 192, 237, 384, 126, 0, 1, M2 | M1 | M7 | H3, M1, 63 },
    { 416, 64, 64, 64, 0, 384, 176, 384, 126, 0, 1, 0, M2, 63 },
    { 192, 0, 64, 64, 0, 192, 224, 448, 0, 416, 210, 0, M1 | M7 },
    { 352, 192, 64, 64, 0, 384, 252, 448, 0, 416, 210, 0, M2 },
    { 192, 160, 64, 64, 0, 192, 225, 240, 0, 80, 219, 0, M1 | M7 },
    { 112, 0, 64, 64, 0, 384, 143, 240, 0, 80, 219, 0, M2 },
    { 208, 192, 64, 64, 0, 0, 245, 80, 128, 432, 247, 0, M1 | M7 },
    { 336, 0, 64, 64, 0, 384, 156, 80, 128, 432, 247, 0, M2 },
    { 224, 0, 64, 64, 0, 0, 244, 480, 0, 432, 246, 0, M1 | M7 },
    { 272, 0, 64, 64, 0, 384, 251, 480, 0, 432, 246, 0, M2 },
    { 224, 64, 64, 64, 0, 0, 243, 80, 0, 432, 230, 0, M1 | M7 },
    { 448, 128, 64, 64, 0, 384, 221, 80, 0, 432, 230, 0, M2 },
    { 224, 128, 64, 64, 0, 0, 242, 336, 128, 416, 217, 0, M1 },
    { 336, 64, 64, 64, 0, 384, 155, 336, 128, 416, 217, 0, M2 },
    { 224, 192, 64, 64, 0, 0, 241, 480, 192, 416, 211, 0, M1 | M7 },
    { 448, 64, 64, 64, 0, 384, 222, 480, 192, 416, 211, 0, M2 },
    { 240, 0, 64, 64, 0, 0, 229, 336, 65, 32, 128, M2 | M3 | M1 | M7 | M8 | H3, M1 | M7, 63 },
    { 432, 128, 64, 64, 0, 128, 64, 336, 65, 32, 128, 0, M2, 63 },
    { 240, 64, 64, 64, 0, 0, 228, 464, 192, 80, 230, 0, M1 | M7 },
    { 208, 128, 64, 64, 0, 128, 66, 464, 192, 80, 230, 0, M2 },
    { 240, 128, 64, 64, 0, 0, 227, 448, 64, 32, 126, M2 | M3 | M1 | M7 | M8 | H3, M1 | M7, 63 },
    { 96, 64, 64, 64, 0, 384, 146, 448, 64, 32, 126, 0, M2, 63 },
    { 240, 192, 64, 64, 0, 192, 250, 432, 166, 32, 129, M2 | M1 | M7 | H3, M1, 63 },
    { 448, 192, 64, 64, 0, 384, 165, 432, 166, 32, 129, 0, M2, 63 },
    { 256, 0, 64, 64, 0, 192, 253, 256, 128, 432, 234, 0, M1 | M7 },
    { 80, 0, 64, 64, 0, 384, 151, 256, 128, 432, 234, 0, M2 },
    { 256, 64, 64, 64, 0, 192, 252, 480, 128, 432, 244, 0, M1 },
    { 128, 68, 64, 64, 0, 384, 228, 480, 128, 432, 244, 0, M2 },
    { 256, 192, 64, 64, 0, 192, 251, 192, 0, 416, 215, 0, M1 | M7 },
    { 240, 0, 64, 64, 0, 384, 229, 192, 0, 416, 215, 0, M2 },
    { 272, 0, 64, 64, 0, 192, 227, 32, 130, 32, 127, M2 | M3 | M1 | M7 | M8 | H3, M1 | M7, 63 },
    { 96, 128, 64, 64, 0, 384, 145, 32, 130, 32, 127, 0, M2, 63 },
    { 272, 192, 64, 64, 0, 0, 230, 224, 64, 80, 222, 0, M1 | M7 },
    { 80, 128, 64, 64, 0, 384, 149, 224, 64, 80, 222, 0, M2 },
    { 288, 192, 64, 64, 0, 192, 233, 384, 63, 368, 253, M2 | M3 | M1 | M7 | H3, M1, 63 },
    { 336, 128, 64, 64, 0, 384, 167, 384, 63, 368, 253, 0, M2, 63 },
    { 304, 0, 64, 64, 0, 192, 232, 368, 126, 48, 252, M2 | M3 | M1 | M7 | H3, M1, 63 },
    { 416, 0, 64, 64, 0, 384, 166, 368, 126, 48, 252, 0, M2, 63 },
    { 304, 192, 64, 64, 0, 192, 229, 320, 95, 48, 253, M2 | M3 | M1 | M7 | H3, M1, 63 },
    { 368, 64, 64, 64, 0, 384, 164, 320, 95, 48, 253, 0, M2, 63 },
    { 352, 0, 64, 64, 0, 192, 255, 464, 0, 80, 193, 0, M1 },
    { 224, 0, 64, 64, 0, 384, 230, 464, 0, 80, 193, 0, M2 },
    { 352, 64, 64, 64, 0, 192, 254, 96, 126, 48, 254, M2 | M3 | M1 | M7 | H3, M1, 63 },
    { 112, 128, 64, 64, 0, 384, 226, 96, 126, 48, 254, 0, M2, 63 },
    { 352, 128, 64, 64, 0, 0, 231, 32, 63, 48, 255, M2 | M1 | M7 | H3, M1, 63 },
    { 368, 192, 64, 64, 0, 384, 170, 32, 63, 48, 255, 0, M2, 63 },
    { 352, 192, 64, 64, 0, 192, 228, 0, 192, 80, 194, 0, M1 },
    { 272, 128, 64, 64, 0, 384, 247, 0, 192, 80, 194, 0, M2 },
    { 368, 128, 64, 64, 0, 384, 232, 0, 63, 432, 252, M2 | M1, M2, 63 },
    { 432, 0, 64, 64, 0, 384, 255, 368, 0, 16, 192, M2, M2, 63 },
    { 272, 64, 64, 64, 0, 384, 225, 304, 63, 32, 252, M2 | M3, M2, 63 },
    { 432, 192, 64, 64, 0, 384, 254, 0, 126, 112, 253, M2 | M3, M2, 63 },
    { 368, 0, 64, 64, 0, 384, 253, 416, 63, 16, 252, M2 | M3, M2, 63 },
    { 336, 192, 64, 64, 0, 384, 169, 288, 126, 432, 254, M2 | M1, M2, 63 },
    { 0, 0, 32, 31, 0, 192, 252, 64, 221, 64, 252, M2 | M3 | L9, M3 },
    { 16, 0, 64, 63, 0, 16, 255, 48, 63, 80, 252, M2 | M3 | L9, M3 },
    { 64, 126, 64, 63, 0, 80, 253, 64, 126, 80, 253, M2, M3 },
    { 352, 0, 64, 63, 0, 352, 255, 352, 0, 352, 255, M2 | L9, M3 | L9 },
    { 384, 0, 64, 63, 0, 400, 255, 384, 0, 400, 255, M2 | L9, M3 | L9 },
    { 400, 0, 64, 63, 0, 416, 255, 400, 0, 416, 255, M2 | L9, M3 | L9 },
    { 0, 0, 64, 63, 0, 0, 255, 0, 0, 0, 255, M3, L9 },
    { 16, 0, 64, 63, 0, 16, 255, 16, 0, 16, 255, M3, L9 },
    { 16, 63, 64, 63, 0, 16, 254, 416, 0, 208, 252, M3 | L9 | L7 | L17 | L21 | L6 | L16, L9 },
    { 48, 63, 64, 63, 0, 224, 254, 448, 189, 400, 253, 0, L9 },
    { 224, 189, 64, 63, 0, 16, 252, 208, 189, 272, 253, 0, L9 },
    { 296, 189, 64, 63, 0, 336, 253, 112, 126, 224, 252, M3 | L9 | L7 | L17 | L21 | L6 | L16 | L20 | L31, L9 },
    { 408, 189, 64, 63, 0, 368, 253, 80, 126, 192, 252, M3 | L9 | L7 | L17 | L21 | L6 | L16 | L20 | L31, L9 },
    { 416, 0, 64, 63, 0, 384, 255, 432, 0, 144, 252, M3 | L9 | L7 | L17 | L21 | L6 | L16, L9 },
    { 424, 189, 64, 63, 0, 384, 253, 224, 189, 256, 252, M3 | L9 | L7 | L17 | L21 | L6 | L16 | L20 | L31, L9 },
    { 432, 0, 64, 63, 0, 432, 255, 16, 63, 496, 252, M3 | L9, L9 },
    { 16, 192, 64, 64, 0, 0, 200, 272, 67, 80, 195, M1 | M7 | M8, M7, 63 },
    { 192, 64, 64, 64, 0, 0, 198, 0, 129, 80, 196, M1 | M7 | M8, M7, 63 },
    { 336, 192, 32, 32, 0, 0, 254, 432, 133, 0, 2, M1 | M7 | M8, M7 },
    { 208, 128, 64, 64, 0, 192, 155, 48, 189, 16, 192, M7 | M8, M7, 63 },
    { 48, 0, 64, 64, 0, 192, 154, 352, 189, 224, 252, M7 | M8, M7, 63 },
    { 48, 64, 64, 64, 0, 192, 153, 0, 3, 208, 128, M7 | M8, M7, 63 },
    { 104, 64, 64, 64, 0, 192, 144, 96, 193, 64, 0, M1 | M7 | M8, M7, 63 },
    { 104, 128, 64, 64, 0, 192, 143, 112, 4, 64, 1, M1 | M7 | M8, M7, 63 },
    { 104, 192, 64, 64, 0, 192, 142, 16, 193, 432, 253, M7 | M8, M7, 63 },
    { 128, 0, 64, 64, 0, 192, 141, 496, 126, 64, 2, M1 | M7 | M8, M7, 63 },
    { 128, 64, 64, 64, 0, 192, 140, 192, 192, 64, 3, M7 | M8, M7, 63 },
    { 128, 128, 64, 64, 0, 192, 139, 240, 65, 240, 64, M7 | M8, M7, 63 },
    { 128, 192, 64, 64, 0, 192, 138, 288, 130, 256, 0, M7 | M8, M7, 63 },
    { 368, 0, 64, 64, 0, 192, 244, 256, 1, 80, 252, M7 | M8, M7 | M8, 63 },
    { 368, 64, 64, 64, 0, 192, 244, 288, 193, 80, 253, M1 | M7 | M8, M7 | M8, 63 },
    { 368, 128, 64, 64, 0, 192, 137, 176, 130, 80, 254, M1 | M7 | M8, M7 | M8, 63 },
    { 368, 192, 64, 64, 0, 192, 136, 0, 66, 320, 1, M7 | M8, M7 | M8, 63 },
    { 384, 0, 64, 64, 0, 192, 135, 272, 193, 80, 255, M1 | M7 | M8, M7 | M8, 63 },
    { 384, 64, 64, 64, 0, 192, 134, 400, 190, 96, 0, M1 | M7 | M8, M7 | M8, 63 },
    { 384, 128, 64, 64, 0, 192, 132, 304, 130, 96, 1, M1 | M7 | M8, M7 | M8, 63 },
    { 384, 192, 64, 64, 0, 192, 133, 432, 63, 96, 2, M1 | M7 | M8, M7 | M8, 63 },
    { 400, 0, 64, 64, 0, 192, 132, 176, 4, 96, 3, M1 | M7 | M8, M7 | M8, 63 },
    { 400, 64, 64, 64, 0, 192, 131, 368, 190, 112, 0, M1 | M7 | M8, M7 | M8, 63 },
    { 400, 128, 64, 64, 0, 192, 130, 496, 193, 112, 1, M1 | M7 | M8, M7 | M8, 63 },
    { 400, 192, 64, 64, 0, 192, 129, 352, 63, 112, 2, M1 | M7 | M8, M7, 63 },
    { 416, 0, 64, 64, 0, 192, 128, 384, 193, 112, 3, M1 | M7 | M8, M7, 63 },
    { 176, 128, 64, 64, 0, 0, 201, 176, 67, 80, 198, M1 | M7 | M8, M7, 63 },
    { 320, 192, 64, 64, 0, 0, 199, 400, 64, 80, 199, M1 | M7 | M8, M7, 63 },
    { 288, 128, 64, 64, 0, 192, 158, 416, 63, 128, 0, M7 | M8, M7, 63 },
    { 208, 0, 64, 64, 0, 192, 157, 448, 193, 0, 0, M1 | M7 | M8, M7, 63 },
    { 208, 64, 64, 64, 0, 192, 156, 336, 2, 64, 4, M1 | M7 | M8, M7, 63 },
    { 256, 128, 64, 64, 0, 0, 202, 16, 63, 80, 200, M1 | M7 | M8, M7, 63 },
    { 32, 128, 64, 64, 0, 0, 197, 272, 130, 80, 201, M1 | M7 | M8, M7, 63 },
    { 272, 64, 64, 64, 0, 0, 196, 304, 67, 80, 202, M1 | M7 | M8, M7, 63 },
    { 304, 128, 64, 64, 0, 0, 193, 64, 193, 80, 203, M1 | M7 | M8, M7, 63 },
    { 288, 0, 64, 64, 0, 0, 192, 112, 193, 80, 204, M1 | M7 | M8, M7, 63 },
    { 288, 64, 64, 64, 0, 192, 159, 48, 63, 64, 5, M1 | M7 | M8, M7, 63 },
    { 272, 128, 64, 64, 0, 0, 195, 160, 4, 80, 205, M1 | M7 | M8, M7, 63 },
    { 304, 64, 64, 64, 0, 0, 194, 352, 126, 80, 206, M1 | M7 | M8, M7, 63 },
    { 48, 128, 64, 64, 0, 192, 152, 464, 129, 320, 2, M7 | M8, M7, 63 },
    { 64, 96, 64, 64, 0, 192, 151, 496, 4, 144, 0, M1 | M7 | M8, M7 | M8, 63 },
    { 64, 160, 64, 64, 0, 192, 150, 48, 0, 64, 6, M1 | M7 | M8, M7 | M8, 63 },
    { 88, 0, 64, 64, 0, 192, 149, 368, 0, 320, 3, M7 | M8, M7, 63 },
    { 88, 64, 64, 64, 0, 192, 148, 400, 0, 336, 0, M7 | M8, M7, 63 },
    { 88, 128, 64, 64, 0, 192, 147, 208, 129, 336, 1, M7 | M8, M7, 63 },
    { 88, 192, 64, 64, 0, 192, 146, 368, 63, 80, 197, M7, M7, 63 },
    { 104, 0, 64, 64, 0, 192, 145, 160, 193, 64, 7, M1 | M7 | M8, M7, 63 },
    { 416, 64, 64, 64, 0, 0, 255, 304, 193, 64, 8, M1 | M7 | M8, M7, 63 },
    { 416, 128, 64, 64, 0, 0, 253, 16, 0, 160, 0, M1 | M7 | M8, M7, 63 },
    { 416, 192, 64, 64, 0, 0, 252, 176, 193, 160, 1, M1 | M7 | M8, M7, 63 },
    { 432, 0, 64, 64, 0, 0, 251, 112, 130, 160, 2, M1 | M7 | M8, M7, 63 },
    { 432, 64, 64, 64, 0, 0, 250, 400, 127, 160, 3, M1 | M7 | M8, M7, 63 },
    { 432, 128, 64, 64, 0, 0, 249, 112, 67, 176, 0, M1 | M7 | M8, M7, 63 },
    { 432, 192, 64, 64, 0, 0, 248, 144, 193, 176, 1, M1 | M7 | M8, M7, 63 },
    { 448, 0, 64, 64, 0, 0, 247, 352, 0, 176, 2, M1 | M7 | M8, M7, 63 },
    { 448, 64, 64, 64, 0, 0, 246, 304, 4, 176, 3, M1 | M7 | M8, M7 | M8, 63 },
    { 448, 128, 64, 64, 0, 32, 255, 432, 0, 272, 0, M1 | M7 | M8, M7, 63 },
    { 448, 192, 64, 64, 0, 32, 254, 48, 126, 400, 253, M1 | M7 | M8, M7, 63 },
    { 464, 0, 64, 64, 0, 32, 253, 320, 193, 272, 2, M1 | M7 | M8, M7, 63 },
    { 464, 64, 64, 64, 0, 192, 236, 32, 193, 272, 3, M1 | M7 | M8, M7, 63 },
    { 464, 128, 64, 64, 0, 192, 235, 448, 127, 288, 0, M1 | M7 | M8, M7, 63 },
    { 464, 192, 64, 64, 0, 192, 234, 416, 0, 288, 1, M1 | M7 | M8, M7, 63 },
    { 480, 0, 64, 64, 0, 192, 245, 128, 193, 288, 2, M1 | M7 | M8, M7 | M8, 63 },
    { 480, 64, 64, 64, 0, 192, 244, 32, 0, 288, 3, M1 | M7 | M8, M7, 63 },
    { 480, 128, 64, 64, 0, 192, 241, 272, 4, 304, 0, M1 | M7 | M8, M7, 63 },
    { 480, 192, 64, 64, 0, 192, 240, 96, 4, 304, 1, M1 | M7 | M8, M7, 63 },
    { 496, 0, 64, 64, 0, 192, 231, 64, 130, 304, 2, M1 | M7 | M8, M7, 63 },
    { 496, 64, 64, 64, 0, 192, 230, 320, 4, 304, 3, M1 | M7 | M8, M7 | M8, 63 },
    { 496, 128, 64, 64, 0, 192, 238, 384, 0, 320, 0, M1 | M7 | M8, M7 | M8, 63 },
    { 0, 158, 64, 63, 0, 128, 253, 496, 110, 64, 253, M2 | M3, DR },
    { 16, 158, 64, 63, 0, 144, 253, 352, 63, 64, 254, M2 | M3, DR },
    { 32, 158, 64, 63, 0, 160, 253, 304, 126, 80, 254, M2 | M3, DR },
    { 64, 158, 64, 63, 0, 176, 253, 400, 95, 96, 252, M2 | M3, DR },
    { 256, 158, 64, 63, 0, 192, 253, 176, 126, 96, 253, M2 | M3, DR },
    { 424, 126, 64, 63, 0, 80, 253, 368, 63, 96, 254, M2 | M3, DR },
    { 448, 126, 64, 63, 0, 96, 253, 272, 63, 112, 252, M2 | M3, DR },
    { 464, 126, 64, 63, 0, 112, 253, 144, 126, 128, 252, M2 | M3, DR },
    { 64, 63, 96, 95, 0, 464, 254, 296, 158, 112, 252, L9 | L7 | L17 | L21 | L6 | L16 | L20, L7 | L17 | L21 },
    { 88, 126, 64, 63, 0, 256, 254, 432, 189, 176, 252, L9 | L7 | L17 | L21 | L6 | L16 | L20, L7 | L17 | L21 },
    { 104, 126, 64, 63, 0, 272, 254, 96, 126, 16, 252, L9 | L7 | L17 | L21 | L6 | L16 | L20, L7 | L17 | L21 },
    { 304, 126, 64, 63, 0, 432, 254, 448, 63, 416, 252, L9 | L7 | L17 | L21 | L6 | L16 | L20, L7 | L17 | L21 },
    { 416, 0, 64, 63, 0, 432, 255, 416, 189, 448, 252, L9 | L7 | L17 | L21 | L6 | L16 | L20, L7 | L17 | L21 },
    { 432, 0, 64, 63, 0, 496, 255, 80, 63, 384, 253, L7 | L17 | L21 | L6 | L16 | L20, L7 | L17 | L21 },
    { 448, 63, 64, 63, 0, 96, 254, 64, 63, 480, 252, L9 | L7 | L17 | L21 | L6 | L16 | L20, L7 | L17 | L21 },
    { 64, 0, 96, 96, 0, 0, 203, 128, 1, 64, 9, M7 | M8, M7 },
    { 320, 96, 96, 96, 0, 0, 204, 128, 97, 64, 10, M7 | M8, M7 },
    { 320, 0, 96, 96, 0, 0, 205, 152, 97, 64, 11, M7 | M8, M7 },
    { 496, 0, 64, 64, 0, 416, 198, 160, 126, 320, 67, M1 | M2 | M3, R2, 63 },
    { 384, 192, 64, 64, 0, 416, 199, 128, 126, 320, 68, M1 | M2 | M3, R2, 63 },
    { 304, 192, 64, 64, 0, 432, 239, 128, 63, 320, 69, M1 | M2, R2, 63 },
    { 448, 0, 64, 63, 0, 448, 255, 32, 189, 192, 49, M4 | M5 | M6, M5 },
    { 256, 0, 64, 63, 0, 256, 255, 496, 190, 192, 50, M4 | M5 | M6, M5 }
};

/* Images that stay at their places, which are free in the blocks of more rooms */
static const SharedImage copies[] =
{
    { HUBB3, M8, 80, 0, 16, 64, 432, 230, 16 },
    { HUBB3, M8, 192, 0, 16, 64, 416, 215, 16 },
    { HUBB3, M8, 208, 0, 16, 64, 80, 227, 16 },
    { HUBB3, M8, 240, 0, 16, 64, 80, 219, 16 },
    { HUBB3, M3 | M8, 448, 0, 16, 64, 416, 210, 16 },
    { HUBB3, M8, 480, 0, 16, 64, 432, 246, 16 },
    { HUBB3, M3, 192, 64, 16, 64, 416, 214, 16 },
    { HUBB3, M8, 208, 64, 16, 64, 80, 226, 16 },
    { HUBB3, M8, 224, 64, 16, 64, 80, 222, 16 },
    { HUBB3, M3 | M8, 256, 64, 16, 64, 416, 206, 16 },
    { HUBB3, M1, 416, 64, 16, 64, 432, 255, 16 },
    { HUBB3, M3 | M8, 480, 64, 16, 64, 432, 245, 16 },
    { HUBB3, M3, 16, 128, 16, 64, 432, 232, 16 },
    { HUBB3, M8, 80, 128, 16, 64, 432, 247, 16 },
    { HUBB3, M8, 192, 128, 16, 64, 80, 229, 16 },
    { HUBB3, M8, 224, 128, 16, 64, 80, 221, 16 },
    { HUBB3, M3 | M8, 256, 128, 16, 64, 432, 234, 16 },
    { HUBB3, M8, 208, 192, 16, 64, 80, 224, 16 },
    { HUBB3, M8, 240, 192, 16, 64, 80, 216, 16 },
    { HUBB3, M8, 256, 192, 16, 64, 432, 233, 16 },
    { HUBB3, M8, 336, 192, 16, 64, 416, 216, 16 },
    { HUBB3, M8, 464, 192, 16, 64, 80, 230, 16 },
    { HUBB3, M8, 480, 192, 16, 64, 416, 211, 16 },
    { LAIR31, L9, 80, 63, 16, 63, 96, 254, 16 }
};

/* --- all of it --- */

static const char *change_rooms(Drm *level, LinkRoom *room, Bank *sounds)
{
    unsigned char *const water[WATER_ROOMS] = { room[MRLOCK4].image, room[MRLOCK5].image, room[MRLOCK10].image };
    /* the arch is one plane in both rooms */
    static const short lower[3] = { -4168, -11284, -3198 }, upper[3] = { -3326, -1934, -1735 };
    Drm *d = &level[MRLOCK2], *hall = &level[MRLOCK3], *chamber = &level[LAIR9], *retail = &level[RETAIL2];
    long free;

    if (!number_trigger(d, lower, 55) || !number_trigger(hall, lower, 56) || !number_trigger(chamber, upper, 69) ||
        !link_doorway(d, 4, "mrlock1", 3) || !link_doorway(d, 55, "mrlock3", 56) || !link_doorway(hall, 56, "mrlock2", 55) ||
        !link_doorway(hall, 68, "lair9", 69) || !link_doorway(chamber, 69, "mrlock3", 68))
    {
        return "the doorways between mrlock1, mrlock2, mrlock3 and lair9 are not as expected";
    }

    if (((free = take_place(d, retail, "mrlock2", &canyon, 0, 2)) == 0) || !take_script(d, retail, 1) || !add_walk(d, retail) || !add_door(d, free, &level[LAIR7]))
    {
        return "the contents of mrlock2 are not as expected";
    }

    if (!sink_door(&level[LAIR7], 3) || !sink_door(&level[LAIR17], 0) || !sink_door(&level[LAIR21], 2) ||
        !rename_door(&level[DOOR]) || !fit_arch(&level[DOOR]))
    {
        return "the doors of lair7, lair17 and lair21 are not as expected";
    }

    if (!morlock_caves(&level[MRLOCK1], &level[MRLOCK7], &level[MRLOCK8], &level[CITY20], &level[RETAIL1], &level[RETAIL7], &level[RETAIL8]))
    {
        return "mrlock1, mrlock7, mrlock8 or city20 is not as expected";
    }

    if (!morlock_water(&level[MRLOCK4], water, &sounds[MRLOCK4], &level[NIGHTA5], &sounds[NIGHTA5]))
    {
        return "the water of mrlock4 is not as expected";
    }

    room[DOOR].image = room[LAIR17].image;      /* its textures are in the block of its room */
    room[MRLOCK1].base = room[MRLOCK2].base = room[MRLOCK7].base = room[HUBB3].image;
    room[RETAIL2].level = retail;               /* the pictures of its fireplaces move */
    room[RETAIL2].some = 1;

    if (!move_images(room, FILES, moves, COUNT(moves)))
    {
        return "the textures are not as expected";
    }

    share_images(room, copies, COUNT(copies));

    return add_fireplaces(d, retail) ? NULL : "the fireplaces of mrlock2 are not as expected";
}

const Route smokestack_route =
{
    {
        { "mrlock2", NULL, APRIL, NEW_LEVEL | NEW_BLOCK, "uw" },
        { "mrlock3", NULL, NULL, NEW_LEVEL | NEW_BLOCK, "ml" },
        { "lair9", NULL, NULL, NEW_LEVEL | NEW_BLOCK, "ml" },
        { "mrlock1", NULL, FEBRUARY, NEW_LEVEL | NEW_BLOCK, "uw" },
        { "mrlock7", NULL, FEBRUARY_16, NEW_LEVEL | NEW_BLOCK, "uw" },
        { "mrlock8", NULL, FEBRUARY_16, NEW_LEVEL | NEW_BLOCK, "uw" },
        { "hubb3", NULL, NULL, NEW_LEVEL | NEW_BLOCK },       /* its entries tell where its images are */
        { "dndoor", NEW_DOOR, NULL, NEW_LEVEL },
        { "lair7", NULL, NULL, NEW_LEVEL | NEW_BLOCK, "ml" },
        { "lair17", NULL, NULL, NEW_LEVEL | NEW_BLOCK, "ml" },
        { "lair21", NULL, NULL, NEW_LEVEL | NEW_BLOCK, "ml" },
        { "city20", NULL, NULL, NEW_LEVEL },
        { "mrlock4", NULL, NULL, NEW_LEVEL | NEW_BLOCK | NEW_SOUNDS, "ml" },
        { "mrlock5", NULL, NULL, NEW_LEVEL | NEW_BLOCK, "ml" },
        { "mrlock6", NULL, NULL, NEW_BLOCK },       /* it shows mrlock5 */
        { "mrlock10", NULL, NULL, NEW_BLOCK },      /* it shows mrlock4 */
        { "lair6", NULL, NULL, NEW_BLOCK },         /* these show the rooms beside them */
        { "lair16", NULL, NULL, NEW_BLOCK },
        { "lair20", NULL, NULL, NEW_BLOCK },
        { "lair31", NULL, NULL, NEW_BLOCK },
        { "mrlock2", NULL, NULL, READ_LEVEL | READ_BLOCK },     /* the disc's, for their contents */
        { "mrlock1", NULL, NULL, READ_LEVEL },
        { "mrlock7", NULL, NULL, READ_LEVEL },
        { "mrlock8", NULL, NULL, READ_LEVEL },
        { "nighta5", NULL, NULL, READ_LEVEL | READ_SOUNDS },
        { "ispirit", "ispirit", APRIL, NEW_LEVEL | NEW_BLOCK }      /* the Spirit Glyph's pickup, which the disc lacks */
    },
    FILES, change_rooms
};
