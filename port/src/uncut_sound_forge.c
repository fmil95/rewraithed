/*
 * -uncut: the Sound Forge in the Silenced Cathedral. In the April prototype an
 * opening high in the web tower (cathy42) leads through a passage (cathy43) to the
 * forge (cathy44). The retail game has a wall there and neither of the two rooms.
 *
 *  - The wall in front of the old doorway gets an opening, and a short passage goes
 *    from it to the doorway. Raziel glides to it from the ledge beside cathy40.
 *  - cathy43 and cathy44 are April's. The passage has iron bars, which he can phase
 *    through in the spectral realm. Two of its doorways lead to rooms that are gone.
 *  - The forge has its scripts in April, but not three of the scene's objects. They
 *    are February 16's. The scene gives the Sound Reaver (uncut_content.c).
 *
 * Called from uncut_routes.c.
 */
#include <string.h>

#include "uncut_routes.h"
#include "uncut_script.h"

enum { CATHY42, CATHY43, CATHY44, CATHY40, CATHY45, FEBRUARY_CATHY44, FILES };

#define FIRST_ID        6675    /* UniqueIDs: nobody can kill these objects. cathy44's six, then the start of cathy43 */
#define OBJECTS         6
#define ABILITY         17      /* the Sound Reaver's */

#define TOWER_DOORWAY   76      /* as in April */
#define PASSAGE_DOORWAY 78
#define FORGE_DOORWAY   79

/* --- the opening --- */

#define WALL_CORNERS    12      /* the wall in front of the doorway: three rows of four */
#define WALL_FACES      12
#define RIM_CORNERS     22      /* cathy43's edge round the doorway */
#define ARCH            5       /* the first of them that is as high as the opening. Two in a row from there on */
#define ROWS            8
#define TOP             (ROWS * 3)

static const short passage_shift[3] = { -7243, -20102, -8395 };     /* from cathy43 to its place at cathy42 */

/* the places of pictures in cathy42's block */
#define STONE           48, 192
#define DARK_STONE      80, 128
#define WEB             192, 192
#define THIN_WEB        464, 192
#define HOLES           208, 64
#define LEAVES          32, 128
#define WEB_WALL        192, 0
#define SPIRAL          256, 0

/* The wall's corners (0 to 11), then those of the doorway: the floor's three, the sides'
 * two, and the ceiling's three. Corner 8 is the far one of the wall's upper row: it is 1
 * lower than 9 to 11. In order: the floor, the side at cathy40, the other side, the
 * ceiling. */
static const Quad passage[] =
{
    { { 0, 1, 13, 12 }, STONE }, { { 1, 2, 14, 13 }, DARK_STONE }, { { 2, 3, 14, 14 }, STONE },
    { { 0, 12, 15, 4 }, WEB }, { { 4, 15, 17, 9 }, HOLES },
    { { 14, 3, 7, 16 }, WEB }, { { 16, 7, 8, 19 }, HOLES },
    { { 17, 18, 10, 9 }, THIN_WEB }, { { 18, 11, 10, 10 }, THIN_WEB }, { { 18, 19, 8, 11 }, THIN_WEB }
};

/* cathy43 is as high as the old doorway, so a wall closes it above the passage. It has
 * rows of two pictures from side to side, up to the top corner. */
static int close_arch(Drm *d, const short (*rim)[3], const short middle[2])
{
    static const short picture[ROWS][2] = { { LEAVES }, { LEAVES }, { LEAVES }, { WEB_WALL }, { WEB_WALL }, { SPIRAL }, { SPIRAL }, { SPIRAL } };
    short corner[TOP + 1][3];
    Quad quad[ROWS * 2];
    int i;

    for (i = 0; i < TOP; i++)
    {
        memcpy(corner[i], rim[ARCH + i / 3 * 2 + (i % 3 == 2)], sizeof(corner[i]));

        if (i % 3 == 1)
        {
            memcpy(corner[i], middle, 2 * sizeof(middle[0]));
        }
    }

    memcpy(corner[TOP], rim[RIM_CORNERS - 1], sizeof(corner[TOP]));

    for (i = 0; i < ROWS * 2; i++)
    {
        int right = i / 2 * 3 + 2 - i % 2;

        quad[i] = (Quad){ { right, right - 1, MIN(right + 2, TOP), MIN(right + 3, TOP) }, picture[i / 2][0], picture[i / 2][1] };
    }

    return add_quads(d, corner, COUNT(corner), quad, COUNT(quad));
}

/* 1, or 0 for a wall or a doorway that is not as expected */
static int open_tower(Drm *d, Drm *beyond)
{
    static const short low[3] = { -6210, -3205, 2555 }, high[3] = { -5750, -1565, 3845 };
    static const short rim_low[3] = { 425, 16775, 10950 }, rim_high[3] = { 1035, 18270, 14800 };
    static const unsigned char from[4][2] = { { 1, 0 }, { 0, 0 }, { 0, 2 }, { 1, 2 } };     /* the corners of `side` that give x and y, and z */
    short rim[RIM_CORNERS][3], opening[WALL_CORNERS + ARCH + 3][3], corner[4][3], middle[2];
    long face = signal_face(beyond, PASSAGE_DOORWAY);
    int side[3][3], i, k;

    if ((face == 0) || (list_corners(d, low, high, opening, WALL_CORNERS) != WALL_CORNERS) || (list_corners(beyond, rim_low, rim_high, rim, RIM_CORNERS) != RIM_CORNERS))
    {
        return 0;
    }

    for (k = 0; k < 2; k++)
    {
        middle[k] = (short)((rim[ARCH][k] + rim[ARCH + 1][k]) / 2);
    }

    memcpy(opening[WALL_CORNERS], rim, (ARCH + 2) * sizeof(rim[0]));
    memcpy(opening[WALL_CORNERS + ARCH + 2], rim[ARCH + 1], sizeof(rim[0]));
    memcpy(opening[WALL_CORNERS + ARCH + 1], middle, sizeof(middle));

    for (i = WALL_CORNERS; i < COUNT(opening); i++)
    {
        for (k = 0; k < 3; k++)
        {
            opening[i][k] += passage_shift[k];
        }
    }

    /* the tower's doorway has the shape of cathy43's */
    for (i = 0; i < 3; i++)
    {
        face_corner(beyond, face, i, side[i]);
    }

    for (i = 0; i < 4 * 3; i++)
    {
        k = i % 3;
        corner[i / 3][k] = (short)(side[from[i / 3][k == 2]][k] + passage_shift[k]);
    }

    return add_trigger(d, corner, TOWER_DOORWAY) && link_doorway(d, TOWER_DOORWAY, "cathy43", PASSAGE_DOORWAY) &&
        (drop_faces(d, low, high) == WALL_FACES) && add_quads(d, opening, COUNT(opening), passage, COUNT(passage)) &&
        close_doorway(beyond, 105) && close_doorway(beyond, 106) && close_arch(beyond, rim, middle);
}

/* --- the rooms behind it --- */

#define JOINT_REACH     40      /* corners this near to a doorway belong to it */

/* cathy43 is twice as bright as the rooms on both its sides. The lower sides of its ledges
 * are black in the spectral realm. They get a little of its colour. 1, or 0. */
static int fit_light(Drm *d, Drm *tower, Drm *forge)
{
    static const int least[3] = { 1, 4, 4 };
    long v;
    int light[6], k;

    for (v = 0; (v < g32(d, T(d) + T_NUMVERTICES)) && !d->bad; v++)
    {
        get_light(d, v, light);

        for (k = 0; k < 3; k++)
        {
            light[3 + k] = MAX(light[3 + k], least[k]);
            light[k] /= 2;
        }

        put_light(d, v, light);
    }

    return join_light(d, PASSAGE_DOORWAY, tower, TOWER_DOORWAY, JOINT_REACH) && join_light(d, FORGE_DOORWAY, forge, 80, JOINT_REACH);
}

#define TO_BARS         1200    /* all corners up to the bars are this near to the tower's doorway */

/* When the camera is behind him on the ledge, it is in cathy40, and the game draws only the
 * tower from there. So the tower also has the passage up to its bars. These corners do not
 * move in the spectral realm, as the tower's do not move with them. Those at the forge's
 * doorway stay for the same reason. 1, or 0. */
static int copy_stretch(Drm *tower, Drm *d)
{
    static const short bars[3] = { -160, 16303, 10955 }, to_tower[3] = { 927, 374, 0 };

    hold_rim(d, PASSAGE_DOORWAY, TO_BARS);
    hold_rim(d, FORGE_DOORWAY, JOINT_REACH);

    return copy_part(tower, TOWER_DOORWAY, d, PASSAGE_DOORWAY, bars, to_tower);
}

/* The objects of February's scene have the UniqueIDs that April's scripts name. Then all get new ones. 1, or 0. */
static int add_objects(Drm *d, Drm *february)
{
    static const ObjectCopy object[] = { { "marker", 1, 0, 3587 }, { "campath", 1, 0, 3588 }, { "hostfor", 0, 0, 3590 } };
    static const char *const names[] = { "hostfor", "msound" };

    if (!copy_objects(d, february, object, COUNT(object), NULL))
    {
        return 0;
    }

    name_objects(d, names, COUNT(names));

    return (g32(d, T(d) + 0x08) == OBJECTS) && renumber_intros(d, FIRST_ID);
}

/* --- textures --- */

#define TOWER           (1 << CATHY42 | 1 << CATHY40 | 1 << CATHY45)     /* the rooms that show it */
#define C43             (1 << CATHY43)
#define C44             (1 << CATHY44)

/* cathy42's block has all pictures of cathy43 but the bars */
static const ImageMove moves[] =
{
    { 32, 0, 64, 64, 0, 384, 180, 192, 64, 80, 228, 0, C43 },
    { 48, 0, 64, 64, 0, 384, 174, 272, 0, 416, 211, 0, C43 },
    { 64, 0, 64, 64, 0, 384, 194, 256, 64, 80, 208, 0, C43 },
    { 224, 0, 64, 64, 0, 384, 198, 256, 128, 80, 207, 0, C43 },
    { 288, 0, 64, 64, 0, 384, 253, 288, 192, 416, 202, 0, C43 },
    { 304, 0, 64, 64, 0, 384, 165, 288, 0, 416, 205, 0, C43 },
    { 400, 0, 64, 64, 0, 384, 247, 320, 128, 80, 202, 0, C43 },
    { 496, 0, 64, 64, 0, 384, 190, 32, 192, 80, 214, 0, C43 },
    { 0, 64, 64, 64, 0, 384, 187, 192, 0, 80, 229, 0, C43 },
    { 16, 64, 64, 64, 0, 384, 183, 272, 128, 416, 209, 0, C43 },
    { 32, 64, 64, 64, 0, 384, 179, 48, 128, 80, 195, 0, C43 },
    { 48, 64, 64, 64, 0, 384, 173, 272, 64, 416, 210, 0, C43 },
    { 176, 64, 64, 64, 0, 384, 195, 256, 0, 80, 209, 0, C43 },
    { 288, 64, 64, 64, 0, 384, 252, 288, 64, 416, 204, 0, C43 },
    { 304, 64, 64, 64, 0, 384, 170, 272, 192, 416, 208, 0, C43 },
    { 384, 64, 64, 64, 0, 384, 248, 320, 192, 80, 201, 0, C43 },
    { 400, 64, 64, 64, 0, 384, 246, 320, 64, 80, 203, 0, C43 },
    { 16, 128, 64, 64, 0, 384, 182, 32, 128, 80, 215, 0, C43 },
    { 32, 128, 64, 64, 0, 384, 176, 96, 192, 80, 204, 0, C43 },
    { 48, 128, 64, 64, 0, 384, 255, 96, 128, 416, 254, 0, C43 },
    { 224, 128, 64, 64, 0, 384, 192, 64, 64, 80, 212, 0, C43 },
    { 288, 128, 64, 64, 0, 384, 167, 96, 64, 416, 255, 0, C43 },
    { 112, 129, 64, 64, 0, 384, 193, 64, 0, 80, 213, 0, C43 },
    { 16, 192, 64, 64, 0, 384, 181, 256, 192, 416, 212, 0, C43 },
    { 32, 192, 64, 64, 0, 384, 175, 48, 64, 80, 196, 0, C43 },
    { 48, 192, 64, 64, 0, 384, 254, 96, 0, 416, 201, 0, C43 },
    { 176, 192, 64, 64, 0, 384, 196, 64, 128, 80, 211, 0, C43 },
    { 208, 192, 64, 64, 0, 384, 197, 64, 192, 80, 210, 0, C43 },
    { 272, 192, 64, 64, 0, 384, 243, 0, 0, 80, 200, 0, C43 },
    { 288, 192, 64, 64, 0, 384, 166, 288, 128, 416, 203, 0, C43 },
    { 432, 192, 64, 64, 0, 384, 178, 352, 128, 416, 253, 0, C43 | C44 },
    { 480, 64, 64, 64, 0, 384, 158, 112, 192, 80, 255, TOWER | C43 | C44, C43, 63 },
    { 0, 0, 64, 64, 0, 384, 199, 32, 0, 112, 255, C43 | C44, C44, 63 },
    { 16, 0, 64, 64, 0, 384, 232, 48, 0, 144, 255, C43 | C44, C44, 63 },
    { 208, 0, 64, 64, 0, 384, 204, 80, 0, 160, 255, C43 | C44, C44, 63 },
    { 256, 0, 64, 64, 0, 384, 191, 112, 0, 176, 255, C43 | C44, C44, 63 },
    { 320, 0, 64, 64, 0, 384, 241, 112, 63, 240, 255, C43 | C44, C44, 63 },
    { 384, 0, 64, 64, 0, 384, 205, 112, 126, 304, 255, C43 | C44, C44, 63 },
    { 416, 0, 64, 64, 0, 384, 228, 128, 0, 368, 255, C43 | C44, C44, 63 },
    { 256, 64, 64, 64, 0, 384, 184, 128, 63, 80, 254, C43 | C44, C44, 63 },
    { 320, 64, 64, 64, 0, 384, 142, 128, 126, 144, 254, C43 | C44, C44, 63 },
    { 416, 64, 64, 64, 0, 384, 251, 144, 0, 160, 254, C43 | C44, C44, 63 },
    { 496, 64, 64, 64, 0, 384, 231, 144, 63, 176, 254, C43 | C44, C44, 63 },
    { 0, 128, 64, 64, 0, 384, 201, 144, 126, 240, 254, C43 | C44, C44, 63 },
    { 256, 128, 64, 64, 0, 384, 156, 144, 189, 304, 254, C43 | C44, C44, 63 },
    { 320, 128, 64, 64, 0, 384, 239, 160, 0, 368, 254, C43 | C44, C44, 63 },
    { 416, 128, 64, 64, 0, 384, 250, 160, 63, 80, 253, C43 | C44, C44, 63 },
    { 496, 128, 64, 64, 0, 384, 230, 160, 126, 144, 253, C43 | C44, C44, 63 },
    { 0, 192, 64, 64, 0, 384, 200, 160, 189, 160, 253, C43 | C44, C44, 63 },
    { 224, 192, 64, 64, 0, 384, 203, 176, 64, 176, 253, C43 | C44, C44, 63 },
    { 240, 192, 64, 64, 0, 384, 202, 176, 127, 240, 253, C43 | C44, C44, 63 },
    { 256, 192, 64, 64, 0, 384, 189, 176, 190, 304, 253, C43 | C44, C44, 63 },
    { 416, 192, 64, 64, 0, 384, 249, 240, 128, 368, 253, C43 | C44, C44, 63 },
    { 496, 192, 64, 64, 0, 384, 229, 304, 0, 80, 252, C43 | C44, C44, 63 }
};

/* --- all of it --- */

/* NULL, or what is not as expected */
static const char *change_rooms(Drm *level, LinkRoom *room, Bank *sounds)
{
    Drm *passage_room = &level[CATHY43], *forge = &level[CATHY44];

    (void)sounds;

    room[CATHY43].base = room[CATHY42].image;
    room[CATHY44].base = room[CATHY42].image;

    if (!move_images(room, FILES, moves, COUNT(moves)))
    {
        return "the textures of cathy43 or cathy44 are not as expected";
    }

    if (!open_tower(&level[CATHY42], passage_room))
    {
        return "the wall of cathy42 or the doorway of cathy43 is not as expected";
    }

    if (!fit_light(passage_room, &level[CATHY42], forge))
    {
        return "the light of cathy43 is not as expected";
    }

    if (!copy_stretch(&level[CATHY42], passage_room))
    {
        return "the passage of cathy43 is not as expected";
    }

    take_fog(passage_room, &level[CATHY42]);
    take_fog(forge, &level[CATHY42]);
    name_objects(passage_room, NULL, 0);
    p32(forge, L_UNIT_FLAGS, g32(forge, L_UNIT_FLAGS) | FLAG_FORGE);

    if (!add_objects(forge, &level[FEBRUARY_CATHY44]) || !renumber_intros(passage_room, FIRST_ID + OBJECTS) || !fit_forge_scene(forge, ABILITY))
    {
        return "the contents of cathy44 are not as expected";
    }

    return NULL;
}

const Route sound_forge_route =
{
    {
        { "cathy42", NULL, NULL, NEW_LEVEL | NEW_BLOCK },
        { "cathy43", NULL, APRIL, NEW_LEVEL | NEW_BLOCK, "wc" },
        { "cathy44", NULL, APRIL, NEW_LEVEL | NEW_BLOCK, "al" },
        { "cathy40", NULL, NULL, NEW_BLOCK },
        { "cathy45", NULL, NULL, NEW_BLOCK },
        { "cathy44", NULL, FEBRUARY_16, READ_LEVEL }
    },
    FILES, change_rooms
};
