/* uncut_force_altar.c: aluka40 is only a pipe. The turned and flooded out15 is behind
 * it, with a script that a shot starts. out5 has rock in the gate's place. The rooms are the test's own. Only the places that the builder looks for are the
 * game's. The file is included, for its table of pictures. */
#include "../../src/uncut_force_altar.c"
#include "../common/check.h"
#include "../common/small_room.h"
#include "../common/image_moves.h"
#include "../common/way_rooms.h"

/* the pipe: its floor and its roof from the hall on, a piece further away, the doorway to aluka7, and before them the hall */
enum { HALL_PIECES = HALL_FACES / 2, PIPE_FLOOR = HALL_PIECES, PIPE_ROOF, PIPE_FAR, PIPE_PIECES = PIPE_FAR + 2 };
static Piece4 pipe_piece[PIPE_PIECES] =
{
    [PIPE_FLOOR] = QUAD(7570, 1410, 0, 7570, 3330, 0, 8210, 3330, 0, 8210, 1410, 0),
    [PIPE_ROOF] = QUAD(7570, 2370, 2240, 7570, 1538, 1759, 8210, 1538, 1759, 8210, 2370, 2240),
    [PIPE_FAR] = QUAD(8210, 1410, 0, 8210, 3330, 0, 9000, 3330, 0, 9000, 1410, 0),
    { UPRIGHT(14311, 1389, 14311, 3309, 3360, 5280), 53, "aluka7,63" }
};

/* the altar's floor and its arch, both at the doorway, and three pictures */
enum { ALTAR_FLOOR, ALTAR_ARCH };
static const Piece4 altar_piece[] =
{
    QUAD(5019, 1098, 0, 6939, 1098, 0, 6939, 2000, 0, 5019, 2000, 0), QUAD(5979, 1098, 1919, 5339, 1098, 1599, 5339, 1400, 1599, 5979, 1400, 1919), FLOOR(5000, 5000, 0),
    { UPRIGHT(6939, 1098, 5019, 1098, 0, 1942), ALTAR_DOORWAY, "out14,4" }
};

/* a wall that February has too, the rock on both sides of the gate, a floor outside the box, and the gate */
enum { SAME_WALL, GATE_LEFT, GATE_RIGHT, FAR_FLOOR };
#define GATE                { UPRIGHT(7614, 5478, 9534, 5478, -4716, -3436), 0, NULL }
static const Piece4 gate_piece[] =
{
    { UPRIGHT(6300, 5000, 7600, 5000, -4700, -3400), 0, NULL }, { UPRIGHT(7600, 5000, 7614, 5400, -4700, -3400), 0, NULL }, { UPRIGHT(9500, 5700, 9900, 5700, -4700, -3400), 0, NULL },
    FLOOR(0, 0, 0), GATE, GATE, GATE, GATE, GATE, GATE, GATE, GATE, GATE, GATE, { UPRIGHT(7943, 6597, 9222, 6597, -4742, -3462), GATE_DOORWAY, "out14,1" }, { UPRIGHT(-434, -1062, 305, -17, -1196, 723), 30, "out6,31" }
};

/* The same in February's place, which is at (9360, 1399, -1363). The wall's corners are 1 off. The rock begins at them. */
#define F(x, y, z)          { (x) + 9360, (y) + 1399, (z) - 1363 }
#define OUTSIDE(n)          FLOOR(20000 + (n) * 200, 0, 0)
enum { ROCK = 1 };
static const Piece4 february_piece[] =
{
    { { F(6300, 5001, -4700), F(7601, 5000, -4700), F(7601, 5000, -3400), F(6300, 5001, -3400) }, 0, NULL },
    { { F(7601, 5000, -4700), F(9520, 5480, -4700), F(9520, 5480, -3400), F(7601, 5000, -3400) }, 0, NULL },
    OUTSIDE(0), OUTSIDE(1), OUTSIDE(2), OUTSIDE(3), OUTSIDE(4), OUTSIDE(5), OUTSIDE(6), OUTSIDE(7), OUTSIDE(8), OUTSIDE(9), OUTSIDE(10)
};
static const Piece4 water_piece[] = { FLOOR(0, 0, 0) };

static const SmallObject hall_object[] = { { "sluagh", 1, 2596, { 867, 2422, 0 }, 0 }, { "eaggotu", 0, 2598, { -515, 2391, 3549 }, 0 }, { "wportal", 0, 2590, { 6930, 2370, 0 }, 0 } };
static const SmallObject altar_object[] =
{
    { "obelisk", 1, 2461, { 5979, 2725, 0 }, 1 }, { "obelisk", 2, 2462, { 7648, 5591, 0 }, 1 }, { "obelisk", 3, 2463, { 4309, 5590, 0 }, 1 },
    { "mobelis", 1, 2476, { 5978, 2404, 0 }, 0 }, { "mobelis", 2, 2480, { 7931, 5746, 0 }, 0 }, { "mobelis", 3, 2484, { 4028, 5746, 0 }, 0 },
    { "gforce", 1, 2473, { 5981, 4630, 4037 }, 0 }, { "gforce", 2, 2475, { 5982, 4629, 345 }, 0 }, { "gforce", 3, 2488, { 5982, 4629, 1272 }, 0 }, { "eaggotr", 1, 2498, { 5978, 5684, 0 }, 0 }
};

static const SmallRoom plan[FILES] =
{
    [ALUKA40] = { "aluka40", 0, pipe_piece, PIPE_PIECES, hall_object, COUNT(hall_object), 0, 0 },
    [OUT15] = { "out15", 0, altar_piece, COUNT(altar_piece), altar_object, COUNT(altar_object), 5, 0 },
    [OUT5] = { "out5", 0, gate_piece, COUNT(gate_piece), NULL, 0, 6, 0 },
    [ALUKA7] = { "aluka7", 0, water_piece, 1, NULL, 0, 0, 0 },
    [FEBRUARY_OUT5] = { "out5", 0, february_piece, COUNT(february_piece), NULL, 0, 0, 0 }
};

/* Event 1 starts obelisk n when he pushes handle n. Its objects: itself, then the handle and the obelisk of each */
static void push_script(Drm *d)
{
    long ev = add_event(d, 1), unit = g32(d, L_UNIT_ID);
    int i;

    event_object(d, ev, EVENT_ID_EVENT, 1, unit, 0);

    for (i = 0; i < 3; i++)
    {
        short handle = (short)event_object(d, ev, EVENT_ID_INSTANCE, 0, unit, altar_object[3 + i].id), obelisk = (short)event_object(d, ev, EVENT_ID_INSTANCE, 0, unit, altar_object[i].id);
        const short condition[] = { IF, VARIABLE(0, (short)i), NUM(0), AND, PLAYER, ATTR(ATTR_MATERIAL), END, OBJ(handle), ATTR(ATTR_INTERACTED), END, ENDIF };
        const short action[] =
        {
            DO, PLAYER, ATTR(ATTR_STOPCONTROL), END, PLAYER, ATTR(ATTR_SETPOSITION), OBJ(handle), ATTR(ATTR_POSITION), SET, PLAYER, ATTR(ATTR_SETROTATION), OBJ(handle), ATTR(ATTR_ROTATION), SET,
            TIMER(20), PLAYER, ATTR(ATTR_SETACTION), NUM(1), SET, OBJ(obelisk), ATTR(ATTR_HIDE), END, DONE
        };

        add_action(d, ev, condition, COUNT(condition), action, COUNT(action), NULL);
    }
}

/* a corner that moves in the spectral realm: how far, its number, its place */
static long moving_corners(Drm *d)
{
    static const short moving[] = { 7, 8, 9, PIPE_ROOF * 4, 7570, 2370, 2240, 5, 6, 7, PIPE_ROOF * 4 + 2, 8210, 1538, 1759, 0, 0, 0, -1, 0, 0, 0 };
    long list = append(d, sizeof(moving));
    int i;

    point_at(d, T(d) + T_MORPHDIFF, list);

    for (i = 0; i < COUNT(moving); i++)
    {
        p16(d, list + i * 2, moving[i]);
    }

    return list;
}

static void make_rooms(void)
{
    Drm *pipe = &level[ALUKA40], *altar = &level[OUT15], *water = &level[ALUKA7];
    unsigned short *block;
    long list, picture, sounds;
    int i;

    for (i = 0; i < HALL_PIECES; i++)
    {
        pipe_piece[i] = (Piece4)FLOOR((i % 70) * 100, (i / 70) * 100, 0);
    }

    empty_rooms(&force_altar_route);
    paint(OUT15, 0);
    paint(FEBRUARY_OUT5, 0);
    moving_corners(pipe);
    push_script(altar);
    p32(altar, L_UNIT_FLAGS, 0x200);
    p32(altar, 0xF4, 0);

    /* the picture that moves, and two sounds */
    list = append(altar, 8);
    picture = append(altar, ANI_SIZE);
    point_at(altar, T(altar) + T_ANIMATED, list);
    p32(altar, list, 1);
    point_at(altar, list + 4, picture);
    p16(altar, picture, 928);
    p16(altar, picture + 2, 192);
    p16(altar, picture + 8, 768);
    p16(altar, picture + 10, 94);
    sounds = append(altar, 2 * SFXMKR_SIZE);
    p32(altar, L_SOUNDS, 2);
    point_at(altar, L_SOUNDS + 4, sounds);

    for (i = 0; i < 6; i++)
    {
        static const short at[6] = { 5987, 4617, 447, 5981, 4627, 1 };

        p16(altar, sounds + (i / 3) * SFXMKR_SIZE + 0x14 + (i % 3) * 2, at[i]);
    }

    block = (unsigned short *)(room[OUT15].image + CRM_HEADER);
    block[64 * BLOCK_W + 96] = 1234;            /* the first and the last word of what it shows */
    block[190 * BLOCK_W + 175] = 5678;
    ((unsigned short *)(room[ALUKA40].image + CRM_HEADER))[100 * BLOCK_W + BLOCK_W - 1] = 4321;

    p32(water, offsetof(Level, fogFar), 3000 << 16 | 7000);
    p32(water, L_UNIT_FLAGS, 1);
    p32(water, offsetof(Level, backColorR), 0x141E28);
}

static int is_at(Drm *d, long v, int x, int y, int z)
{
    long at = ptr(d, T(d) + T_VERTICES) + v * VERTEX_SIZE;

    return (g16(d, at) == x) && (g16(d, at + 2) == y) && (g16(d, at + 4) == z);
}

/* The light of a corner, or -1 when its two copies are not the same (8 bits for each colour, and 5 bits in rgb15). A shift brings the second one back. */
static int light_of(Drm *d, long v)
{
    long at = ptr(d, T(d) + T_VERTICES) + v * VERTEX_SIZE;

    return ((g16(d, at + 6) & 0x3FF) == ((d->body[at + 8] >> 3) | ((d->body[at + 9] >> 3) << 5))) ? d->body[at + 8] : -1;
}

static int stands_at(Drm *d, const char *name, int num, long id, int x, int y, int z)
{
    long it = find_intro(d, name, num);

    return (it != 0) && (g32(d, it + 0x14) == id) && (g16(d, it + 0x20) == x) && (g16(d, it + 0x22) == y) && (g16(d, it + 0x24) == z);
}

static void test_pipe(void)
{
    static const short low[3] = { -0x8000, -0x8000, -0x8000 }, high[3] = { 7571, 0x7FFF, 0x7FFF };
    Drm *d = &level[ALUKA40];
    long list;

    scenario = "only the pipe is left, with nothing of the hall in it";
    make_rooms();
    CHECK((change_rooms(level, room, NULL) == NULL) && !d->bad && !level[OUT15].bad && !level[OUT5].bad);
    CHECK((faces_in(d, low, high) == 0) && (face_of(d, &pipe_piece[PIPE_FAR], 0) != 0) && (g32(d, T(d) + 0x08) == 0) && (g32(d, offsetof(Level, numIntros)) == 0));
    CHECK(has_object(d, "waterfx") && !has_object(d, "sluagh"));

    scenario = "the pipe meets the altar's arch, with its light";
    CHECK(leads(d, PIPE_DOORWAY, "out15,3") && leads(&level[OUT15], ALTAR_DOORWAY, "aluka40,54") && leads(d, 53, "aluka7,63"));
    CHECK(is_at(d, PIPE_FLOOR * 4, 7570, 1410, 0) && is_at(d, PIPE_ROOF * 4, 7570, 2370, 1919) && is_at(d, PIPE_ROOF * 4 + 1, 7570, 1730, 1599) && is_at(d, PIPE_ROOF * 4 + 2, 8210, 1538, 1759));
    CHECK((light_of(d, PIPE_FLOOR * 4) == OUT15 * 10 + ALTAR_FLOOR * 4) && (light_of(d, PIPE_ROOF * 4) == OUT15 * 10 + ALTAR_ARCH * 4));

    scenario = "the arch does not move in the spectral realm, and the rest of the pipe does";
    list = ptr(d, T(d) + T_MORPHDIFF);
    CHECK((g16(d, list) == 0) && (g16(d, list + 2) == 0) && (g16(d, list + 4) == 0) && (g16(d, list + 6) == PIPE_ROOF * 4));
    CHECK((g16(d, list + 8) == 7570) && (g16(d, list + 10) == 2370) && (g16(d, list + 12) == 1919));
    CHECK((g16(d, list + 14) == 5) && (g16(d, list + 22) == 8210) && (g16(d, list + 26) == 1759));
}

static void test_turn(void)
{
    Drm *d = &level[OUT15];
    long portal = ptr(d, T(d) + T_PORTALS) + 4, path = ptr(d, find_intro(d, "obelisk", 1) + 0x38), key = ptr(d, ptr(d, path)), turns = ptr(d, ptr(d, path + 4)), sounds = ptr(d, L_SOUNDS + 4);

    scenario = "the altar is turned by a quarter, with its doorway, its objects and their paths";
    CHECK(is_at(d, ALTAR_FLOOR * 4, -1098, 5019, 0) && is_at(d, ALTAR_ARCH * 4, -1098, 5979, 1919));
    CHECK((g16(d, portal + 0x18) == -1098) && (g16(d, portal + 0x1A) == 5019) && (g16(d, portal + 0x20) == -1098) && (g16(d, portal + 0x22) == 6939));
    CHECK(stands_at(d, "obelisk", 1, 2461, -2725, 5979, 0) && (g16(d, find_intro(d, "obelisk", 1) + 0x1C) == 1024));
    CHECK((g16(d, key + 2) == -2725) && (g16(d, key + 4) == 5979) && (g16(d, key + 6) == 0));

    scenario = "an obelisk falls to the turned side";     /* its keys have 101, 102, 103, 104 as the turn */
    CHECK((g16(d, turns) == 100) && (g16(d, turns + 2) == -102) && (g16(d, turns + 4) == 101) && (g16(d, turns + 6) == 103) && (g16(d, turns + 8) == 104));
    CHECK((g16(d, turns + 20) == 110) && (g16(d, turns + 22) == -112) && (g16(d, turns + 24) == 111));

    scenario = "its sounds come from the turned places";
    CHECK((g16(d, sounds + 0x14) == -4617) && (g16(d, sounds + 0x16) == 5987) && (g16(d, sounds + 0x18) == 447));
    CHECK((g16(d, sounds + SFXMKR_SIZE + 0x14) == -4627) && (g16(d, sounds + SFXMKR_SIZE + 0x16) == 5981));

    scenario = "it is under water like aluka7, and still a glyph's room";
    CHECK((g32(d, L_UNIT_FLAGS) == 0x201) && (g32(d, offsetof(Level, fogFar)) == (3000 << 16 | 7000)) && (g32(d, offsetof(Level, backColorR)) == 0x141E28));
}

static void test_objects(void)
{
    Drm *d = &level[OUT15];
    int i;

    scenario = "what a save has at its old place gets a new number, and the obelisks keep theirs";

    for (i = 0; i < 3; i++)
    {
        CHECK(g32(d, find_intro(d, "obelisk", i + 1) + 0x14) == 2461 + i);
        CHECK(g32(d, find_intro(d, "mobelis", i + 1) + 0x14) == 6663 + i);
        CHECK(g32(d, find_intro(d, "gforce", i + 1) + 0x14) == 6666 + i);
    }

    CHECK(stands_at(d, "eaggotr", 1, 6669, -5684, 5978, 0));

    scenario = "the hall's upgrade and portal are in the altar, with their numbers";
    CHECK(stands_at(d, "eaggotu", 0, 2598, -7100, 3600, 0) && stands_at(d, "wportal", 0, 2590, -7100, 8360, 0) && (g32(d, T(d) + 0x08) == 12));
    CHECK(has_object(d, "eaggotu") && has_object(d, "wportal") && has_object(d, "waterfx") && !has_object(d, "sluagh"));
}

static void test_script(void)
{
    Drm *d = &level[OUT15];
    long ev = find_event(d, 1);
    int i;

    for (i = 0; i < 3; i++)
    {
        const short obelisk = (short)(2 + i * 2);
        const short condition[] = { IF, VARIABLE(0, (short)i), NUM(0), AND, PLAYER, ATTR(ATTR_MATERIAL), END, OBJ(obelisk), ATTR(ATTR_FORCED), NUM(1), AND, ENDIF };
        const short action[] = { DO, PLAYER, ATTR(ATTR_STOPCONTROL), END, TIMER(20), OBJ(obelisk), ATTR(ATTR_HIDE), END, DONE };
        short w[64];

        scenario = "a shot starts the obelisk, and he stays where he is";
        CHECK((words_of(d, 1, E_CONDITIONS, i, w, 64) == COUNT(condition)) && (memcmp(w, condition, sizeof(condition)) == 0));
        CHECK((words_of(d, 1, E_ACTIONS, i, w, 64) == COUNT(action)) && (memcmp(w, action, sizeof(action)) == 0));

        scenario = "the script knows the handle by its new number";
        CHECK(g32(d, ptr(d, ptr(d, ev + E_OBJECTS) + (1 + i * 2) * 4) + O_ID) == 6663 + i);
    }
}

static void test_wall(void)
{
    static const Piece4 rock = { { { 7600, 5000, -4700 }, { 9520, 5480, -4700 }, { 9520, 5480, -3400 }, { 7600, 5000, -3400 } }, 0, NULL };
    static const short low[3] = { 6200, 4500, -4900 }, high[3] = { 10600, 6700, -2100 };
    Drm *d = &level[OUT5];
    long face, corner_v;
    Tex x;
    int half;

    scenario = "February's rock is in the gate's place, and what both have stays";
    CHECK((faces_in(d, low, high) == 4) && (face_of(d, &gate_piece[SAME_WALL], 0) == ptr(d, T(d) + T_FACES)) && (face_of(d, &gate_piece[FAR_FLOOR], 1) != 0));

    for (half = 0; half < 2; half++)
    {
        scenario = "the rock starts exactly at the wall's corners, with their light and its own picture";
        face = face_of(d, &rock, half);     /* February's corners are 1 off */
        corner_v = g16(d, face);
        CHECK(light_of(d, corner_v) == OUT5 * 10 + SAME_WALL * 4 + 1);
        CHECK(light_of(d, g16(d, face + 2)) == OUT5 * 10 + GATE_RIGHT * 4 + half * 3);        /* the gate's corner is nearer */
        read_tex(entry_of_face(d, face), &x);
        CHECK((x.x0 == moves[3 + ROCK].toX) && (x.y0 == moves[3 + ROCK].toY) && (x.clutX == moves[3 + ROCK].toClutX) && (x.clutY == moves[3 + ROCK].toClutY));
        CHECK(abs(g16(d, face + 8)) > 1);       /* its normal is not one of the room's old ones */
    }

    scenario = "no doorway is behind it";
    CHECK((signal_face(d, GATE_DOORWAY) == 0) && (g32(d, ptr(d, T(d) + T_PORTALS)) == 1) && leads(d, 30, "out6,31"));
}

static void test_pictures(void)
{
    Drm *d = &level[OUT15];
    const unsigned short *block = (const unsigned short *)(room[ALUKA40].image + CRM_HEADER);
    long picture = ptr(d, ptr(d, T(d) + T_ANIMATED) + 4);

    test_blocks();

    scenario = "the pipe and the altar have one block, with the pipe's own pictures";
    CHECK((memcmp(room[ALUKA40].image, room[OUT15].image, CRM_SIZE) == 0) && (block[100 * BLOCK_W + BLOCK_W - 1] == 4321));

    scenario = "the picture that moves is written to its new place, and what it shows is there";
    CHECK((g16(d, picture) == moves[0].toX + BLOCK_W) && (g16(d, picture + 2) == moves[0].toY) && (g16(d, picture + 8) == moves[0].toClutX + BLOCK_W) && (g16(d, picture + 10) == moves[0].toClutY));
    CHECK((block[64 * BLOCK_W + 96] == 1234) && (block[190 * BLOCK_W + 175] == 5678));
}

/* --- rooms that are not as expected --- */

static void smaller_hall(void) { p16(&level[ALUKA40], ptr(&level[ALUKA40], T(&level[ALUKA40]) + T_VERTICES), 7600); }
static void wide_pipe(void) { int k; for (k = 0; k < 2; k++) { p16(&level[ALUKA40], ptr(&level[ALUKA40], T(&level[ALUKA40]) + T_VERTICES) + ((PIPE_FLOOR + k) * 4) * VERTEX_SIZE + 4, 5000); p16(&level[ALUKA40], ptr(&level[ALUKA40], T(&level[ALUKA40]) + T_VERTICES) + ((PIPE_FLOOR + k) * 4 + 1) * VERTEX_SIZE + 4, 5000); } }
static void no_altar_doorway(void) { other_number(OUT15, ALTAR_DOORWAY); }
static void no_obelisk(void) { rename_object(OUT15, "obelisk", 2); }
static void no_handle(void) { rename_object(OUT15, "mobelis", 3); }
static void no_ray(void) { rename_object(OUT15, "gforce", 2); }
static void no_upgrade(void) { rename_object(ALUKA40, "eaggotu", 0); }
static void no_script(void) { p16(&level[OUT15], find_event(&level[OUT15], 1), 7); }
static void other_script(void) { short w[64]; int n = words_of(&level[OUT15], 1, E_ACTIONS, 2, w, 64); w[4] = PLAYER; w[6] = ATTR_HIDE; set_script(&level[OUT15], find_event(&level[OUT15], 1), E_ACTIONS, 2, w, n); }
static void spot_light(void) { p32(&level[OUT15], 0x10, 1); }
static void no_moving_picture(void) { cut_pointer(&level[OUT15], T(&level[OUT15]) + T_ANIMATED); }
static void other_moving_picture(void) { p16(&level[OUT15], ptr(&level[OUT15], ptr(&level[OUT15], T(&level[OUT15]) + T_ANIMATED) + 4) + 2, 128); }
static void other_picture(void) { entry_at(&level[FEBRUARY_OUT5], 5)[1] = 200; entry_at(&level[FEBRUARY_OUT5], 5)[2]++; }
static void no_gate_doorway(void) { other_number(OUT5, GATE_DOORWAY); }
static void no_rock(void) { int k; for (k = 0; k < 4; k++) { p16(&level[FEBRUARY_OUT5], ptr(&level[FEBRUARY_OUT5], T(&level[FEBRUARY_OUT5]) + T_VERTICES) + (ROCK * 4 + k) * VERTEX_SIZE, 0); } }
static void smaller_gate(void) { p16(&level[OUT5], ptr(&level[OUT5], T(&level[OUT5]) + T_VERTICES) + (FAR_FLOOR + 1) * 4 * VERTEX_SIZE + 2, 5000); }
static void dark_gate(void) { cut_pointer(&level[OUT5], T(&level[OUT5]) + T_MORPHCOLOR); }

static void test_refusals(void)
{
    static const struct { const char *name; void (*spoil)(void); const char *why; } row[] =
    {
        { "a hall with a face less", smaller_hall, "pipe in aluka40" }, { "a pipe whose end is far from the arch", wide_pipe, "pipe in aluka40" },
        { "an altar without its doorway", no_altar_doorway, "pipe in aluka40" }, { "an altar with two obelisks", no_obelisk, "altar in out15" },
        { "an altar with two handles", no_handle, "altar in out15" }, { "an altar with two rays", no_ray, "altar in out15" }, { "a hall without the upgrade", no_upgrade, "altar in out15" },
        { "an altar without its script", no_script, "altar in out15" }, { "an altar whose script has him stay", other_script, "altar in out15" },
        { "an altar with a spot light", spot_light, "altar in out15" }, { "an altar without the picture that moves", no_moving_picture, "textures" },
        { "an altar with another picture that moves", other_moving_picture, "textures" }, { "a February wall with another picture", other_picture, "textures" },
        { "an out5 without the doorway", no_gate_doorway, "gate of out5" }, { "a February out5 without the rock", no_rock, "gate of out5" }, { "an out5 without light", dark_gate, "gate of out5" },
        { "a gate with other faces", smaller_gate, "gate of out5" }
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
    test_pipe();
    test_turn();
    test_objects();
    test_script();
    test_wall();
    test_pictures();
    test_refusals();
    free_rooms();
    puts("PASS force altar");

    return 0;
}
