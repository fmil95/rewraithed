/*
 * -uncut: the first way to the Sunlight Glyph. In the prototypes up to April a
 * flooded tunnel starts at the bottom of train9's pool, behind a door (February)
 * or iron bars (April). It ends at the bottom of the lighthouse's lake (fill1).
 * The retail game has a niche with a health upgrade behind the bars. Its way to the
 * lake is a gate in the Cathedral (cathy1).
 *
 *  - The back of train9's niche goes, and the tunnel starts there. The retail
 *    game's bars stay. Raziel phases through them in the spectral realm.
 *  - The tunnel, train10 and fill5, is April's. Its first stretch is in train9,
 *    with the upgrade and its scene. Behind them is cathy1's portal to the
 *    material realm, where he can swim.
 *  - cathy1 has February's wall in the gate's place.
 *
 * Called from uncut_routes.c.
 */
#include <string.h>

#include "uncut_routes.h"
#include "uncut_script.h"

enum { TRAIN9, TRAIN10, FILL5, FILL1, CATHY1, TRAIN8, TRAIN11, FEBRUARY_CATHY1, CATHY72, FILES };

#define BARS_DOORWAY    24      /* train9's, as in April */
#define LAKE_DOORWAY    76      /* fill1's. In the retail game it leads to cathy73 */
#define GATE_DOORWAY    12      /* cathy1's */

/* Nobody can kill these, so they need no place in the save's list of the dead */
enum
{
    TUNNEL_ID = 6659,           /* UniqueIDs: the start markers of train10 and fill5 */
    GATE_ID = 6661,             /* a marker in the place of cathy1's portal */
    PORTAL_ID                   /* A save has cathy1's portal by its number, and would keep it from this room */
};

/* --- the doorways --- */

#define NICHE_FACES     24
#define NICHE_FAR       30      /* the niche's corners are up to this much away from the tunnel's */
#define STRETCH_END     5742    /* the first stretch of train10 ends here, 640 further and 116 lower */
#define STRETCH_FACES   16
#define LAKE_FAR        150     /* the lake's corners, from April's */

static const short train10_shift[3] = { 13161, -9411, -6485 };     /* from train10 to its place at train9 */
static const short fill1_shift[3] = { -1008, 165, 8737 };          /* from fill1 to its place at fill5 */

/* The niche is behind the plane of the bars. The tunnel starts where the niche
 * still has its width: no face of the front crosses that line. The upgrade is just
 * behind it. Raziel would take it in the doorway, and its scene needs him in the
 * same room before that. So the first stretch goes over to this room, and the
 * doorway is behind the stretch. */
static int open_niche(Drm *d, Drm *tunnel)
{
    static const short low[3] = { -920, -3470, -1360 }, high[3] = { 362, -3029, -78 };
    static const short corner[4][3] = { { -919, -3029, -1359 }, { -919, -3029, -79 }, { 361, -3029, -79 }, { 361, -3029, -1359 } };
    static const short stretch_low[3] = { -14081, STRETCH_END, 5009 }, stretch_high[3] = { -12799, 6383, 6407 };
    static const short end[3] = { -13440, STRETCH_END, 5010 }, to_bars[3] = { 0, 1, 0 };
    static const short behind[3] = { 13161, -9411 - 640, -6485 - 116 }, back[3] = { -13161, 9411, 6485 };

    if ((drop_faces(d, low, high) != NICHE_FACES) || !add_trigger(d, corner, BARS_DOORWAY) || !link_doorway(d, BARS_DOORWAY, "train10", 25) ||
        !fit_rim(d, BARS_DOORWAY, tunnel, train10_shift, NICHE_FAR) || !join_light(d, BARS_DOORWAY, tunnel, 25, NICHE_FAR) ||
        !copy_part(d, BARS_DOORWAY, tunnel, 25, end, to_bars) || (drop_faces(tunnel, stretch_low, stretch_high) != STRETCH_FACES) ||
        !fit_doorway(d, BARS_DOORWAY, BARS_DOORWAY, tunnel, 25, behind) || !fit_doorway(tunnel, 25, 25, d, BARS_DOORWAY, back))
    {
        return 0;
    }

    hold_rim(tunnel, 25, RIM_SLACK);

    return 1;
}

/* The retail game's opening is wider and higher than April's. The top of the
 * arch is in it only after fit_doorway, so the corners go in two steps. */
static int open_lake(Drm *d, Drm *lake)
{
    return fit_rim(d, 75, lake, fill1_shift, LAKE_FAR) && fit_doorway(d, 75, 75, lake, LAKE_DOORWAY, fill1_shift) &&
        fit_rim(d, 75, lake, fill1_shift, LAKE_FAR) && join_light(d, 75, lake, LAKE_DOORWAY, LAKE_FAR) &&
        link_doorway(lake, LAKE_DOORWAY, "fill5", 75);
}

/* --- the objects --- */

/* cathy1's portal goes to the bars, and a marker, which nothing shows, has its place */
static int move_portal(Drm *d, Drm *cathedral)
{
    static const ObjectCopy portal = { "wportal", 1, 0, PORTAL_ID, { -279, -3400, -1427 } };
    long old = find_intro(cathedral, "wportal", 1);
    short place[3];

    if (!copy_objects(d, cathedral, &portal, 1, NULL))
    {
        return 0;
    }

    add_object_name(d, "wportal");
    memcpy(place, cathedral->body + old + 0x20, sizeof(place));
    put_intro(cathedral, old, "marker", 1, GATE_ID, place);

    return !d->bad;
}

/* 1, or 0 for no such object */
static int put_object(Drm *d, const char *name, int num, const short at[3])
{
    long it = find_intro(d, name, num);
    int k;

    for (k = 0; (k < 3) && (it != 0); k++)
    {
        p16(d, it + 0x20 + k * 2, at[k]);
    }

    return it != 0;
}

/* --- textures --- */

#define T8              (1 << TRAIN8)
#define T9              (1 << TRAIN9)
#define T10             (1 << TRAIN10)
#define T11             (1 << TRAIN11)
#define F1              (1 << FILL1)
#define F5              (1 << FILL5)

/* No block gets the first four. The first is February's wall, which cathy1's block
 * has. No face shows the others. */
static const ImageMove moves[] =
{
    { 224, 64, 64, 64, 0, 0, 254, 464, 192, 416, 207, 0, 1 << FEBRUARY_CATHY1 },
    { 392, 179, 16, 16, 0, 464, 146, 392, 179, 464, 146, 0, T10 },
    { 464, 192, 64, 64, 0, 288, 132, 464, 192, 288, 132, 0, T10 },
    { 0, 64, 64, 64, 0, 384, 178, 0, 64, 384, 178, 0, F5 },
    { 80, 0, 64, 64, 0, 384, 146, 144, 0, 176, 252, F1 | F5 | T8 | T9 | T10 | T11, F5 | T10, 63 },
    { 96, 0, 64, 64, 0, 384, 162, 304, 0, 160, 254, F1 | F5 | T10, F5, 63 },
    { 96, 64, 64, 64, 0, 464, 148, 112, 0, 160, 252, F1 | F5 | T10, F5, 63 },
    { 144, 64, 64, 64, 0, 464, 145, 336, 63, 144, 254, F1 | F5 | T9 | T10, F5 | T10, 63 },
    { 160, 64, 64, 64, 0, 464, 149, 144, 189, 144, 252, F1 | F5 | T10, F5, 63 },
    { 432, 64, 64, 64, 0, 384, 149, 160, 63, 176, 254, F1 | F5 | T8 | T9 | T10 | T11, F5 | T10, 63 },
    { 464, 64, 64, 64, 0, 384, 149, 144, 63, 176, 253, F1 | F5 | T9 | T10, F5 | T10, 63 },
    { 80, 128, 64, 64, 0, 384, 163, 176, 189, 80, 253, F1 | F5 | T10, F5, 63 },
    { 96, 128, 64, 64, 0, 384, 161, 496, 192, 80, 254, F1 | F5 | T10, F5, 63 },
    { 144, 128, 64, 64, 0, 464, 144, 336, 0, 144, 255, F1 | F5 | T9 | T10, F5 | T10, 63 },
    { 432, 128, 64, 64, 0, 384, 150, 352, 0, 80, 252, F1 | F5 | T9 | T10, F5 | T10, 63 },
    { 64, 192, 64, 64, 0, 384, 147, 160, 189, 160, 253, F1 | F5 | T10, F5, 63 },
    { 80, 192, 64, 64, 0, 464, 147, 176, 126, 96, 253, F1 | F5 | T10, F5, 63 },
    { 96, 192, 64, 64, 0, 384, 160, 144, 126, 96, 255, F1 | F5 | T10, F5, 63 },
    { 160, 192, 64, 64, 0, 464, 150, 160, 126, 80, 255, F1 | F5 | T10, F5, 63 },
    { 480, 192, 64, 64, 0, 384, 152, 160, 0, 160, 255, F1 | F5 | T10, F5, 63 },
    { 304, 0, 64, 64, 0, 416, 196, 224, 0, 208, 252, T8 | T9 | T10 | T11, T9, 63 },
    { 336, 0, 64, 64, 0, 432, 233, 192, 189, 224, 253, T8 | T9 | T10 | T11, T9, 63 },
    { 352, 0, 64, 64, 0, 80, 195, 32, 126, 368, 254, T8 | T9 | T10 | T11, T9, 63 },
    { 336, 64, 64, 64, 0, 416, 195, 0, 63, 496, 255, T8 | T9 | T10 | T11, T9, 63 },
    { 160, 128, 64, 64, 0, 416, 218, 320, 0, 224, 252, T8 | T9 | T10 | T11, T9, 63 },
    { 336, 128, 64, 64, 0, 416, 197, 208, 189, 192, 252, T8 | T9 | T10 | T11, T9, 63 },
    { 160, 192, 64, 64, 0, 432, 241, 224, 126, 224, 254, T8 | T9 | T10 | T11, T9, 63 },
    { 96, 0, 64, 64, 0, 384, 250, 176, 0, 416, 252, F5 | T9 | T10, T10, 63 },
    { 96, 64, 64, 64, 0, 384, 254, 32, 0, 368, 253, F5 | T9 | T10, T10, 63 },
    { 160, 64, 64, 64, 0, 384, 251, 496, 0, 176, 255, F5 | T9 | T10, T10, 63 },
    { 80, 128, 64, 64, 0, 384, 148, 368, 189, 320, 252, F5 | T9 | T10, T10, 63 },
    { 96, 128, 64, 64, 0, 384, 177, 320, 126, 192, 254, F5 | T8 | T9 | T10 | T11, T10, 63 },
    { 224, 128, 64, 64, 0, 384, 147, 0, 0, 192, 253, F5 | T9 | T10, T10, 63 },
    { 80, 192, 64, 64, 0, 384, 253, 176, 63, 368, 252, F5 | T9 | T10, T10, 63 },
    { 96, 192, 64, 64, 0, 384, 255, 0, 126, 320, 253, F5 | T8 | T9 | T10 | T11, T10, 63 },
    { 160, 192, 64, 64, 0, 384, 252, 368, 126, 96, 254, F5 | T9 | T10, T10, 63 },
    { 352, 192, 64, 64, 0, 384, 152, 384, 0, 432, 252, F5 | T8 | T9 | T10 | T11, T10, 63 }
};

/* --- cathy1 --- */

#define GATE            0x10    /* TFace.attr: all faces of the gate have it, and no others */
#define GATE_PICTURE    0x1000  /* TextureFT3.attr: Raziel can phase through */
#define GATE_FACES      8       /* on each side */

/* the front of the gate becomes February's wall, and its back goes: 1, or 0 */
static int close_gate(Drm *d, Drm *february)
{
    static const short low[3] = { 7424, -10509, 0 }, high[3] = { 7755, -9272, 1280 };
    long tree, leaf, end;
    int back = 0, i;

    take_pictures(d, february, moves, 1, low, high);
    tree = ptr(d, T(d) + T_TREES);
    end = ptr(d, tree + 8);

    /* February's picture is no gate's. So the faces that still have one are the back. */
    for (leaf = ptr(d, tree + 4); (leaf < end) && !d->bad; leaf += LEAF_SIZE)
    {
        for (i = g16(d, leaf + 0xC) - 1; (i >= 0) && !d->bad; i--)
        {
            long face = ptr(d, leaf + 8) + i * FACE_SIZE, entry = ptr(d, T(d) + T_TEXSTART) + (g16(d, face + 10) & 0xFFFF);

            if (!(g16(d, face + 6) & GATE))
            {
                continue;
            }

            if (g16(d, entry + 10) & GATE_PICTURE)
            {
                drop_face(d, leaf, i);
                back++;
            }
            else
            {
                p16(d, face + 6, g16(d, face + 6) & ~GATE);
            }
        }
    }

    return (back == GATE_FACES) && close_doorway(d, GATE_DOORWAY);
}

/* --- all of it --- */

/* NULL, or what is not as expected */
static const char *change_rooms(Drm *level, LinkRoom *room, Bank *sounds)
{
    static const char *const objects[] = { "waterfx" };
    static const short scene[3] = { 49, -3257, -1399 }, start[3] = { -13440, 5511, 4931 };
    int i;

    (void)sounds;

    room[FEBRUARY_CATHY1].level = &level[FEBRUARY_CATHY1];      /* its picture moves */
    room[FEBRUARY_CATHY1].some = 1;
    room[TRAIN10].base = room[TRAIN9].image;
    room[FILL5].base = room[FILL1].image;

    if (!move_images(room, FILES, moves, COUNT(moves)))
    {
        return "the textures are not as expected";
    }

    if (!open_niche(&level[TRAIN9], &level[TRAIN10]))
    {
        return "the niche of train9 is not as expected";
    }

    if (!open_lake(&level[FILL5], &level[FILL1]))
    {
        return "the doorway of fill1 is not as expected";
    }

    for (i = TRAIN10; i <= FILL5; i++)
    {
        take_water(&level[i], &level[CATHY72]);
        name_objects(&level[i], objects, COUNT(objects));

        if (!renumber_intros(&level[i], TUNNEL_ID + i - TRAIN10))
        {
            return "a room of the tunnel has no start";
        }
    }

    /* the floor is lower than the niche's, and train10 starts behind the first stretch */
    if (!put_object(&level[TRAIN9], "marker", 101, scene) || !put_object(&level[TRAIN10], "raziel", 1, start) ||
        !move_portal(&level[TRAIN9], &level[CATHY1]))
    {
        return "the scene of train9 or the portal of cathy1 is not as expected";
    }

    if (!close_gate(&level[CATHY1], &level[FEBRUARY_CATHY1]))
    {
        return "the gate of cathy1 is not as expected";
    }

    return NULL;
}

const Route sunlight_way_route =
{
    {
        { "train9", NULL, NULL, NEW_LEVEL | NEW_BLOCK },
        { "train10", NULL, APRIL, NEW_LEVEL | NEW_BLOCK, "uw" },
        { "fill5", NULL, APRIL, NEW_LEVEL | NEW_BLOCK, "ml" },
        { "fill1", NULL, NULL, NEW_LEVEL | NEW_BLOCK },
        { "cathy1", NULL, NULL, NEW_LEVEL },
        { "train8", NULL, NULL, NEW_BLOCK },
        { "train11", NULL, NULL, NEW_BLOCK },
        { "cathy1", NULL, FEBRUARY_16, READ_LEVEL | READ_BLOCK },
        { "cathy72", NULL, NULL, READ_LEVEL }
    },
    FILES, change_rooms
};
