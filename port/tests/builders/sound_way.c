/* uncut_sound_way.c: the tomb opens into the tunnel, the tunnel leads to the
 * glyph's shaft, and cathy52 has no window. The rooms are the test's own. Only
 * the places that the builder looks for are the game's. The file is included, for
 * its table of pictures. */
#include "../../src/uncut_sound_way.c"
#include "../common/check.h"
#include "../common/small_room.h"
#include "../common/image_moves.h"
#include "../common/way_rooms.h"

#define PANEL(x)        { UPRIGHT(x, -24000, (x) + 100, -24000, 0, 100), 0, NULL }

/* The tomb: the rock, eight pieces of wall that get the frame, the frame of the
 * other doorway, a wall, the floor before the opening, and the dead trigger. */
enum { ROCK, FRAME = ROCK + 4, OTHER_FRAME = FRAME + 8, WALL, THRESHOLD, TOMB_DOOR, TOMB_PIECES };

static const Piece4 tomb_piece[TOMB_PIECES] =
{
    { UPRIGHT(1806, -23459, 2350, -22842, 0, 640), 0, NULL }, { UPRIGHT(2350, -22842, 2894, -22224, 0, 640), 0, NULL },
    { UPRIGHT(1782, -23413, 2353, -22838, 640, 1281), 0, NULL }, { UPRIGHT(2353, -22838, 2910, -22231, 640, 1281), 0, NULL },
    PANEL(1200), PANEL(1400), PANEL(1600), PANEL(1800), PANEL(2000), PANEL(2200), PANEL(2400), PANEL(2600), PANEL(-5000), PANEL(2800),
    QUAD(1571, -22730, 0, 1806, -23459, 0, 2350, -22842, 0, 2136, -22088, 0),
    { UPRIGHT(1806, -23459, 2904, -22224, 0, 1281), TOMB_DOORWAY, NULL }
};

/* April's has no rock. Its corners are up to 2 off, and its threshold goes further back. */
#define APRIL_PANEL(x)  { UPRIGHT((x) + 2, -23999, (x) + 99, -24000, 0, 98), 0, NULL }
static const Piece4 april_piece[] =
{
    APRIL_PANEL(1200), APRIL_PANEL(1400), APRIL_PANEL(1600), APRIL_PANEL(1800), APRIL_PANEL(2000), APRIL_PANEL(2200), APRIL_PANEL(2400), APRIL_PANEL(2600),
    APRIL_PANEL(-5000), APRIL_PANEL(2800),
    QUAD(1571, -22730, 0, 1806, -23459, 0, 2381, -22871, 0, 2136, -22088, 0)
};

/* The tunnel starts 7984, 33347 and 1320 from the tomb. Its bend is 2440 inside. */
static const Piece4 tunnel1_piece[] =
{
    QUAD(9790, 9888, 1320, 11200, 8700, 1320, 11900, 9500, 1320, 10365, 10476, 1320), FLOOR(14000, 9000, 1320),
    { UPRIGHT(10888, 11123, 9790, 9888, 1320, 2601), 31, "tompil3,30" }, { UPRIGHT(15700, 11300, 17200, 11300, 1343, 2623), 32, "soundg2,33" }
};
static const Piece4 tunnel2_piece[] =
{
    FLOOR(18000, 12000, 2065), FLOOR(18500, 11500, 2065), FLOOR(19000, 11000, 2065),
    { UPRIGHT(14600, 13600, 16100, 13600, 2065, 3345), 33, "soundg1,32" }, { UPRIGHT(20400, 10000, 20400, 11280, 2040, 3320), 34, "soundg3,35" }
};
static const Piece4 shaft_piece[] = { FLOOR(-9000, 0, -1230), { UPRIGHT(-9850, -537, -9850, 742, -1230, 50), SHAFT_DOORWAY, "soundg6,91" } };

/* the hall's floor, a ledge that is almost as high as the pool, and April's pool */
#define ROW(x, y, z, n) FLOOR(-3000 + (x), (y) + 18000 - (n) * 200, 9900 + (z)), FLOOR(-2000 + (x), (y) + 18000 - (n) * 200, 9900 + (z)), \
    FLOOR(-1000 + (x), (y) + 18000 - (n) * 200, 9900 + (z)), FLOOR(-500 + (x), (y) + 18000 - (n) * 200, 9900 + (z))
#define HALL(x, y, z)   ROW(x, y, z, 0), ROW(x, y, z, 1), ROW(x, y, z, 2), ROW(x, y, z, 3)
#define WATER(i)        FLOOR(-4700 + (i) * 200, 20000, POOL_Z)
enum { HALL_PIECES = 16, LEDGE = HALL_PIECES, POOL, POOL_PIECES = POOL_FACES / 2 };

static const Piece4 april_hall_piece[] =
{
    HALL(0, 0, 0), FLOOR(-2000, 20000, POOL_Z + 1),
    WATER(0), WATER(1), WATER(2), WATER(3), WATER(4), WATER(5), WATER(6), WATER(7), WATER(8), WATER(9), WATER(10), WATER(11), WATER(12), WATER(13)
};
static const Piece4 disc_hall_piece[] = { HALL(2959, -22138, -11160), FLOOR(959, -2138, POOL_Z + 1 - 11160) };

static const SmallObject start_object[] = { { "raziel", 1, 2673, { 1, 2, 3 }, 0 } };
static const SmallObject april_hall_object[] = { { "raziel", 0, 3528, { -2703, 18712, 9914 }, 0 } };
static const SmallObject disc_hall_object[] =
{
    { "wallcr", 1, 4296, { 1294, -4135, -1284 }, 0 }, { "soul", 0, 4297, { -1465, -6369, -1022 }, 0 }, { "sluagh", 2, 4298, { -1385, -4298, -1230 }, 0 },
    { "sluagh", 1, 4299, { -1073, -3618, -1230 }, 0 }, { "scwindw", 1, 4295, { 27, -681, 565 }, 0 }, { "raziel", 1, 4300, { 255, -3426, -1246 }, 0 }
};

static const SmallRoom plan[FILES] =
{
    [TOMPIL3] = { "tompil3", 0, tomb_piece, COUNT(tomb_piece), NULL, 0, 0, 0 },
    [SOUNDG1] = { "soundg1", 0, tunnel1_piece, COUNT(tunnel1_piece), start_object, 1, 0, 0 },
    [SOUNDG2] = { "soundg2", 0, tunnel2_piece, COUNT(tunnel2_piece), start_object, 1, 0, 0 },
    [SOUNDG3] = { "soundg3", 0, shaft_piece, COUNT(shaft_piece), NULL, 0, 0, 0 },
    [CATHY52] = { "cathy52", 0, april_hall_piece, COUNT(april_hall_piece), april_hall_object, 1, 0, 0 },
    [APRIL_TOMB] = { "tompil3", 0, april_piece, COUNT(april_piece), NULL, 0, 0, 0 },
    [DISC_CATHY52] = { "cathy52", 0, disc_hall_piece, COUNT(disc_hall_piece), disc_hall_object, COUNT(disc_hall_object), 2, 0 }
};

static void make_rooms(void)
{
    static const Picture stone = { 0, 0, 64, 64, 0, 432, 0, 0 };
    Drm *tomb = &level[TOMPIL3], *hall = &level[CATHY52];
    long door, moving;
    int i;

    empty_rooms(&sound_way_route);

    /* the disc's tomb: a trigger with no signal and no portal, and the frame of the other doorway */
    door = signal_face(tomb, TOMB_DOORWAY);
    p16(tomb, door + 10, -1);
    p16(tomb, door + FACE_SIZE + 10, -1);
    p32(tomb, ptr(tomb, T(tomb) + T_PORTALS), 0);

    for (i = 0; i < TOMB_PIECES; i++)
    {
        put_picture(entry_at(tomb, i), &stone, 64);
    }

    {
        Picture p = { moves[1].toX, moves[1].toY, 64, 64, 0, moves[1].toClutX, moves[1].toClutY, 0 };

        put_picture(entry_at(tomb, OTHER_FRAME), &p, 64);
    }

    for (i = SOUNDG1; i < FILES; i++)
    {
        if (plan[i].name != NULL)
        {
            paint(i, (i == SOUNDG2) ? COUNT(tunnel1_piece) : 0);        /* the tunnel's second room goes on where the first one ends */
        }
    }

    put_picture(entry_at(&level[APRIL_TOMB], 9), &stone, 64);       /* a wall as the disc's, and the floor */
    put_picture(entry_at(&level[APRIL_TOMB], 10), &stone, 64);

    moving = append(hall, 8);
    p32(hall, moving, 1);
    point_at(hall, T(hall) + T_ANIMATED, moving);
    p32(&level[DISC_CATHY52], offsetof(Level, fogFar), 6000 << 16 | 8500);
    p32(&level[DISC_CATHY52], offsetof(Level, holdFogFar), 6100 << 16 | 8600);
    p32(tomb, offsetof(Level, fogFar), 5000 << 16 | 10000);
    add_object_name(&level[SOUNDG1], "healthu");      /* the disc does not have April's objects */
    add_object_name(&level[SOUNDG2], "healthu");

    for (i = 0; i < FILES; i++)     /* the block of each room has a word of its own */
    {
        ((unsigned short *)(room[i].image + CRM_HEADER))[BLOCK_W - 1] = (unsigned short)(1000 + i);
    }
}

static void test_tomb(void)
{
    static const short low[3] = { 1770, -23500, -10 }, high[3] = { 2940, -22190, 1300 };
    static const short all_low[3] = { 1000, -26000, -10 }, all_high[3] = { 7000, -22000, 10 };
    Drm *d = &level[TOMPIL3];
    int i, k, at[3];

    scenario = "the rock is gone, and the opening leads to the tunnel";
    make_rooms();
    CHECK(faces_in(d, low, high) == 8);
    CHECK((change_rooms(level, room, NULL) == NULL) && !d->bad);
    CHECK((faces_in(d, low, high) == 0) && leads(d, TOMB_DOORWAY, "soundg1,31"));

    scenario = "the wall round it has April's frame, from the disc's own pictures";

    for (i = 0; i < 16; i++)
    {
        const ImageMove *m = &moves[(i / 2) % FRAME_PICTURES];
        unsigned char *entry = entry_of_face(d, face_of(d, &tomb_piece[FRAME + i / 2], i % 2));
        Tex x;

        read_tex(entry, &x);
        CHECK((x.x0 == m->toX) && (x.y0 == m->toY) && (x.clutX == m->toClutX) && (x.clutY == m->toClutY));

        for (k = 0; k < 3; k++)     /* each corner has its part of the picture */
        {
            unsigned char *april = entry_at(&level[APRIL_TOMB], i / 2);

            CHECK((entry[k * 4] == april[k * 4]) && (entry[k * 4 + 1] == april[k * 4 + 1]));
        }
    }

    scenario = "the other doorway's frame and the wall stay";
    CHECK((entry_of_face(d, face_of(d, &tomb_piece[OTHER_FRAME], 0)) == entry_at(d, OTHER_FRAME)) && (entry_of_face(d, face_of(d, &tomb_piece[WALL], 1)) == entry_at(d, WALL)));

    scenario = "the floor meets the tunnel's, with its light";

    for (k = 0; k < 3; k++)
    {
        at[k] = g16(d, ptr(d, T(d) + T_VERTICES) + (THRESHOLD * 4 + 2) * VERTEX_SIZE + k * 2);
    }

    CHECK((at[0] == 2381) && (at[1] == -22871) && (at[2] == 0));
    {
        long lit = ptr(d, T(d) + T_VERTICES), first = THRESHOLD * 4;

        CHECK(d->body[lit + (first + 1) * VERTEX_SIZE + 8] == SOUNDG1 * 10 + 0);        /* the tunnel's low corner, not its trigger's */
        CHECK((g16(d, ptr(d, T(d) + T_MORPHCOLOR) + (first + 1) * 2) & 31) == 0);
        CHECK(d->body[lit + (first + 2) * VERTEX_SIZE + 8] == SOUNDG1 * 10 + 3);
        CHECK(d->body[lit + first * VERTEX_SIZE + 8] == TOMPIL3 * 10 + first);          /* it is not at the opening */
    }

    scenario = "the tomb has the tunnel's first stretch, up to the bend";
    CHECK(faces_in(d, all_low, all_high) == 2 + 2);
    CHECK(g32(&level[SOUNDG1], offsetof(Level, fogFar)) == (5000 << 16 | 10000));     /* both show it, so with one fog */
}

static void test_tunnel(void)
{
    int i;

    scenario = "the tunnel leads to the shaft and back";
    /* April's other doorways have the right names already */
    CHECK(leads(&level[SOUNDG2], 34, "soundg3,90") && leads(&level[SOUNDG3], SHAFT_DOORWAY, "soundg2,34"));

    scenario = "its rooms have a start with a number of their own, and load no objects";

    for (i = SOUNDG1; i <= SOUNDG2; i++)
    {
        Drm *d = &level[i];

        CHECK((g32(d, find_intro(d, "raziel", 1) + 0x14) == 6656 + i - SOUNDG1) && (d->body[ptr(d, 0x8C)] == 255));
    }
}

static void test_hall(void)
{
    static const short low[3] = { -4800, 19000, 9500 }, high[3] = { 0, 22000, 9593 }, ledge[3] = { 0, 22000, 9594 };
    Drm *d = &level[CATHY52];
    long it;
    int i, v;

    scenario = "cathy52 has the disc's enemies on their places, and no window";
    CHECK((g32(d, T(d) + 0x08) == 6) && has_object(d, "sluagh") && has_object(d, "wallcr") && !has_object(d, "scwindw") && (find_intro(d, "scwindw", 1) == 0));

    for (i = 0; i < 4; i++)
    {
        const SmallObject *o = &disc_hall_object[i];

        it = ptr(d, T(d) + 0x0C) + i * INTRO_SIZE;
        CHECK((it == find_intro(d, o->name, o->num)) && (g32(d, it + 0x14) == o->id));      /* a save knows it by both */
        CHECK((g16(d, it + 0x20) == o->at[0] - 2959) && (g16(d, it + 0x22) == o->at[1] + 22138) && (g16(d, it + 0x24) == o->at[2] + 11160));
    }

    it = find_intro(d, "raziel", 0);
    CHECK((g32(d, it + 0x14) == 4300) && (g16(d, it + 0x20) == -2703));
    CHECK(g32(d, find_intro(d, "marker", 1) + 0x14) == 6658);

    scenario = "an old save finds the disc's groups";
    CHECK((g32(d, T(d) + T_NUMTREES) == 4) && (g16(d, find_tree(d, 1) + 0x1A) == 1) && (find_tree(d, 2) != 0) && (signal_leaf(d) != 0));

    scenario = "the pit is dry";
    CHECK((faces_in(d, low, high) == 0) && (faces_in(d, low, ledge) == 2) && (g32(d, ptr(d, T(d) + T_ANIMATED)) == 0));

    scenario = "it has the disc's light and fog";

    for (v = 0; v < HALL_PIECES * 4; v++)
    {
        CHECK(d->body[ptr(d, T(d) + T_VERTICES) + v * VERTEX_SIZE + 8] == DISC_CATHY52 * 10 + v);
    }

    CHECK((g32(d, offsetof(Level, fogFar)) == (6000 << 16 | 8500)) && (g32(d, offsetof(Level, holdFogFar)) == (6100 << 16 | 8600)));
}

static void test_pictures(void)
{
    static const struct { int file, starts_as; } base[] = { { SOUNDG1, TOMPIL3 }, { SOUNDG2, SOUNDG3 }, { CATHY52, DISC_CATHY52 }, { TOMPIL4, TOMPIL4 } };
    int i, r;

    test_blocks();

    scenario = "a new block starts as that of the room beside it";

    for (i = 0; i < COUNT(base); i++)
    {
        CHECK(((unsigned short *)(room[base[i].file].image + CRM_HEADER))[BLOCK_W - 1] == 1000 + base[i].starts_as);
    }
}

/* --- rooms that are not as expected --- */

static void no_rock(void) { move_corner(TOMPIL3, ROCK, 1700); }
static void signal_there(void) { p16(&level[TOMPIL3], ptr(&level[TOMPIL3], T(&level[TOMPIL3]) + T_FACES) + TOMB_DOOR * 2 * FACE_SIZE + 10, 0); }
static void other_wall(void) { move_corner(TOMPIL3, FRAME + 3, 1805); }
static void no_frame(void) { memset(entry_at(&level[APRIL_TOMB], 2), 0, ENTRY_SIZE); memset(entry_at(&level[APRIL_TOMB], 6), 0, ENTRY_SIZE); }
static void no_shaft(void) { other_number(SOUNDG3, SHAFT_DOORWAY); }
static void no_start(void) { cut_pointer(&level[SOUNDG2], T(&level[SOUNDG2]) + 0x0C); }
static void other_pool(void) { move_corner(CATHY52, POOL + 2, -9000); }
static void still_pool(void) { cut_pointer(&level[CATHY52], T(&level[CATHY52]) + T_ANIMATED); }
static void no_enemy(void) { rename_object(DISC_CATHY52, "sluagh", 2); }
static void other_start(void) { rename_object(DISC_CATHY52, "raziel", 1); }
static void no_light(void) { cut_pointer(&level[DISC_CATHY52], T(&level[DISC_CATHY52]) + T_MORPHCOLOR); }
static void dark_tunnel(void) { cut_pointer(&level[SOUNDG1], T(&level[SOUNDG1]) + T_MORPHCOLOR); }

static void odd_end(void) { p32(&level[TOMPIL3], T(&level[TOMPIL3]) + T_TEXEND, level[TOMPIL3].size - 1); }

static void test_refusals(void)
{
    static const struct { const char *name; void (*spoil)(void); const char *why; } row[] =
    {
        { "a tomb without all of the rock", no_rock, "doorway of tompil3" }, { "a tomb whose trigger has a signal", signal_there, "doorway of tompil3" },
        { "a tomb with another wall", other_wall, "frame of tompil3" }, { "an April tomb without a picture", no_frame, "textures" },
        { "a tunnel without light", dark_tunnel, "light of tompil3" },
        { "a room whose list of pictures ends at an odd place", odd_end, "frame of tompil3" }, { "a shaft with another doorway", no_shaft, "soundg3" },
        { "a tunnel without a start", no_start, "no start" }, { "a hall with a smaller pool", other_pool, "cathy52" },
        { "a hall whose pool does not move", still_pool, "cathy52" }, { "a disc's hall without an enemy", no_enemy, "cathy52" },
        { "a disc's hall without a start", other_start, "cathy52" }, { "a disc's hall without light", no_light, "cathy52" }
    };
    int i;

    for (i = 0; i < COUNT(row); i++)
    {
        const char *why;

        scenario = row[i].name;
        make_rooms();
        row[i].spoil();
        why = change_rooms(level, room, NULL);
        CHECK((why != NULL) && (strstr(why, row[i].why) != NULL));
    }
}

int main(void)
{
    test_tomb();
    test_tunnel();
    test_hall();
    test_pictures();
    test_refusals();
    free_rooms();
    puts("PASS sound way");

    return 0;
}
