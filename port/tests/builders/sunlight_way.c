/* uncut_sunlight_way.c: the niche behind train9's bars opens into the tunnel, the
 * tunnel leads to the lighthouse's lake, and cathy1 has a wall in the gate's place.
 * The rooms are the test's own. Only the places that the builder looks for are the
 * game's. The file is included, for its table of pictures. */
#include "../../src/uncut_sunlight_way.c"
#include "../common/check.h"
#include "../common/small_room.h"
#include "../common/image_moves.h"
#include "../common/way_rooms.h"

#define FLOORS(x, y, z) FLOOR(x, y, z), FLOOR((x) + 100, y, z), FLOOR((x) + 200, y, z), FLOOR((x) + 300, y, z), FLOOR((x) + 400, y, z), FLOOR((x) + 500, y, z)

/* the back of the niche, its floor up to the bars, the bars, and the doorway to train8 */
enum { FRONT = 12, BARS };
static const Piece4 niche_piece[] =
{
    FLOORS(-900, -3400, -1300), FLOORS(-900, -3200, -1300), QUAD(-892, -3029, -1358, -919, -2610, -1358, 360, -2610, -1358, 333, -3029, -1358),
    { UPRIGHT(-919, -2610, 360, -2610, -1358, -78), 0, NULL }, { UPRIGHT(3240, -690, 3240, 1229, 1201, 3221), 23, "train8,22" }
};

/* the first stretch, then the next one */
enum { STRETCH, NEXT = 8 };
static const Piece4 tunnel1_piece[] =
{
    QUAD(-14080, 6382, 5126, -12800, 6382, 5126, -12800, 5742, 5010, -14080, 5742, 5010), FLOORS(-14000, 6000, 5500), FLOOR(-14000, 6100, 5500),
    QUAD(-14080, 5742, 5010, -12800, 5742, 5010, -12800, 5102, 4789, -14080, 5102, 4789), FLOORS(-14000, 5300, 5500), FLOOR(-14000, 5400, 5500),
    { UPRIGHT(-12800, 6382, -14080, 6382, 5126, 6406), 25, "train9,24" }, { UPRIGHT(-11924, 746, -11117, 2024, 2563, 3678), 73, "fill5,74" }
};

/* its end at the lake: a floor, a side, and the roof, whose top is over the doorway */
enum { BED, SIDE, ROOF };
static const Piece4 tunnel2_piece[] =
{
    QUAD(-6131, -1436, 0, -6944, -1350, 123, -6453, 329, 123, -5677, -18, 0), QUAD(-6131, -1436, 0, -6944, -1350, 123, -6944, -1350, 763, -6261, -1508, 832),
    QUAD(-6261, -1508, 832, -6934, -1313, 1238, -6453, 329, 763, -6113, -628, 981), FLOORS(-9000, 0, 1000), FLOORS(-9000, 200, 1000),
    { UPRIGHT(-11924, 746, -11117, 2024, 2563, 3678), 74, "train10,73" }, { UPRIGHT(-6261, -1508, -5677, -18, 0, 832), 75, "fill1,76" }
};
static const Piece4 lake_piece[] =
{
    QUAD(-5123, -1602, -8736, -5118, -1610, -7904, -4963, -822, -7755, -4750, -176, -7906), QUAD(-5123, -1602, -8736, -4750, -176, -8736, -3901, 240, -8736, -4466, -1422, -8806),
    { UPRIGHT(-5444, -2100, -4705, -71, -8736, -7616), LAKE_DOORWAY, "cathy73,18" }
};

/* the front of the gate and its back, and a wall that February has with the same picture */
#define SHEET(x0, y0, x1, y1)   { UPRIGHT(x0, y0, x1, y1, 0, 640), 0, NULL }, { UPRIGHT(x0, y0, x1, y1, 640, 1280), 0, NULL }
enum { GATE_FRONT, GATE_BACK = 4, OTHER_WALL = 8, CATHEDRAL_PIECES = 11 };
static const Piece4 gate_piece[CATHEDRAL_PIECES] =
{
    SHEET(7755, -9272, 7589, -9891), SHEET(7589, -9891, 7424, -10509), SHEET(7589, -9891, 7755, -9272), SHEET(7424, -10509, 7589, -9891),
    { UPRIGHT(0, 0, 100, 0, 0, 100), 0, NULL }, { UPRIGHT(-10880, -14720, -10880, -12160, 2115, 4035), 11, "cathy2,12" }, { UPRIGHT(11000, -6300, 13600, -6300, -739, 1499), GATE_DOORWAY, "cathy71,13" }
};
static const Piece4 february_piece[] = { SHEET(7755, -9271, 7590, -9891), SHEET(7589, -9891, 7424, -10508), { UPRIGHT(0, 0, 100, 0, 0, 100), 0, NULL } };
static const Piece4 water_piece[] = { FLOOR(0, 0, 0) };

static const SmallObject niche_object[] =
{
    { "healthu", 1, 3923, { -285, -3075, -1019 }, 0 }, { "marker", 101, 3924, { 49, -3257, -1357 }, 0 }, { "raziel", 1, 3932, { 2269, 239, 1222 }, 0 }
};
static const SmallObject start_object[] = { { "raziel", 1, 3207, { -13458, 6280, 5128 }, 0 } };
static const SmallObject gate_object[] = { { "soul", 1, 1500, { 1, 2, 3 }, 0 }, { "wportal", 1, 1499, { 9030, -10063, -639 }, 0 }, { "raziel", 0, 1503, { 4, 5, 6 }, 0 } };

static const SmallRoom plan[FILES] =
{
    [TRAIN9] = { "train9", 0, niche_piece, COUNT(niche_piece), niche_object, COUNT(niche_object), 2, 0 },
    [TRAIN10] = { "train10", 0, tunnel1_piece, COUNT(tunnel1_piece), start_object, 1, 0, 0 },
    [FILL5] = { "fill5", 0, tunnel2_piece, COUNT(tunnel2_piece), start_object, 1, 0, 0 },
    [FILL1] = { "fill1", 0, lake_piece, COUNT(lake_piece), NULL, 0, 0, 0 },
    [CATHY1] = { "cathy1", 0, gate_piece, CATHEDRAL_PIECES, gate_object, COUNT(gate_object), 0, 0 },
    [FEBRUARY_CATHY1] = { "cathy1", 0, february_piece, COUNT(february_piece), NULL, 0, 0, 0 },
    [CATHY72] = { "cathy72", 0, water_piece, 1, NULL, 0, 0, 0 }
};

#define OWN_WORD        (100 * BLOCK_W + BLOCK_W - 1)   /* no picture is there */

static void make_rooms(void)
{
    static const Picture stone = { 0, 0, 64, 64, 0, 432, 0, 0 };
    /* a corner at the new doorway and one behind it move in the spectral realm */
    static const short moving[] = { 7, 8, 9, NEXT * 4, -14080, 5742, 5010, 5, 6, 7, NEXT * 4 + 2, -12800, 5102, 4789, 0, 0, 0, -1, 0, 0, 0 };
    Drm *gate = &level[CATHY1], *tunnel = &level[TRAIN10], *water = &level[CATHY72];
    long list;
    int i;

    empty_rooms(&sunlight_way_route);
    list = append(tunnel, sizeof(moving));
    point_at(tunnel, T(tunnel) + T_MORPHDIFF, list);

    for (i = 0; i < COUNT(moving); i++)
    {
        p16(tunnel, list + i * 2, moving[i]);
    }

    for (i = 0; i < CATHEDRAL_PIECES; i++)
    {
        put_picture(entry_at(gate, i), &stone, 64);
    }

    for (i = GATE_FRONT; i < OTHER_WALL; i++)
    {
        p16(gate, ptr(gate, T(gate) + T_TEXSTART) + i * ENTRY_SIZE + 10, 0x1010);
        p16(gate, ptr(gate, T(gate) + T_FACES) + i * 2 * FACE_SIZE + 6, 0x10);
        p16(gate, ptr(gate, T(gate) + T_FACES) + (i * 2 + 1) * FACE_SIZE + 6, 0x12);
    }

    paint(TRAIN9, 0);
    paint(TRAIN10, 0);
    paint(FILL5, 0);
    paint(FEBRUARY_CATHY1, 0);
    p32(water, offsetof(Level, fogFar), 3000 << 16 | 7000);
    p32(water, offsetof(Level, holdFogFar), 3100 << 16 | 7100);
    p32(water, offsetof(Level, unitFlags), 5);
    p32(water, offsetof(Level, backColorR), 0x141E28);
    p32(water, offsetof(Level, specturalColorR), 0x3C2800);
    add_object_name(tunnel, "force");       /* the disc does not have April's objects */

    for (i = 0; i < FILES; i++)     /* the block of each room has a word of its own */
    {
        ((unsigned short *)(room[i].image + CRM_HEADER))[OWN_WORD] = (unsigned short)(1000 + i);
    }
}

static int is_at(Drm *d, long v, int x, int y, int z)
{
    long at = ptr(d, T(d) + T_VERTICES) + v * VERTEX_SIZE;

    return (g16(d, at) == x) && (g16(d, at + 2) == y) && (g16(d, at + 4) == z);
}

static int light_of(Drm *d, long v)
{
    return d->body[ptr(d, T(d) + T_VERTICES) + v * VERTEX_SIZE + 8];
}

/* the low corner of a doorway's portal, and one of its trigger */
static int doorway_at(Drm *d, int num, int x, int y, int z)
{
    long portal = ptr(d, T(d) + T_PORTALS) + 4, face = signal_face(d, num);
    int k, at[3], found = 0;

    while (g32(d, portal + 0x10) != num)
    {
        portal += PORTAL_SIZE;
    }

    for (k = 0; k < 6; k++)
    {
        corner(d, face + (k / 3) * FACE_SIZE, k % 3, at);
        found |= (at[0] == x) && (at[1] == y) && (at[2] == z);
    }

    return found && (g16(d, portal + 0x18) == x) && (g16(d, portal + 0x1A) == y) && (g16(d, portal + 0x1C) == z);
}

static void test_bars(void)
{
    static const short back_low[3] = { -920, -3470, -1360 }, back_high[3] = { 362, -3029, -200 };
    static const short stretch_low[3] = { -920, -3670, -1480 }, stretch_high[3] = { 362, -3029, -78 };
    static const short tunnel_low[3] = { -14081, 5742, 5000 }, tunnel_high[3] = { -12799, 6400, 6410 };
    Drm *d = &level[TRAIN9], *tunnel = &level[TRAIN10];
    long list;

    scenario = "the niche is open, and the first stretch of the tunnel is in the same room";
    make_rooms();
    CHECK(faces_in(d, back_low, back_high) == 24);
    CHECK((change_rooms(level, room, NULL) == NULL) && !d->bad && !tunnel->bad);
    CHECK((faces_in(d, stretch_low, stretch_high) == 16) && (faces_in(tunnel, tunnel_low, tunnel_high) == 0));

    scenario = "the bars stay";
    CHECK((face_of(d, &niche_piece[BARS], 0) != 0) && (face_of(d, &niche_piece[BARS], 1) != 0));

    scenario = "the floor meets the tunnel's, with its light";
    CHECK(is_at(d, FRONT * 4, -919, -3029, -1359) && is_at(d, FRONT * 4 + 3, 361, -3029, -1359) && is_at(d, FRONT * 4 + 1, -919, -2610, -1358));
    CHECK((light_of(d, FRONT * 4) == TRAIN10 * 10) && (light_of(d, FRONT * 4 + 3) == TRAIN10 * 10 + 1) && (light_of(d, FRONT * 4 + 1) == FRONT * 4 + 1));

    scenario = "the doorway is behind the stretch, on both sides";
    CHECK(leads(d, BARS_DOORWAY, "train10,25") && leads(tunnel, 25, "train9,24") && leads(d, 23, "train8,22"));
    CHECK(doorway_at(d, BARS_DOORWAY, -919, -3669, -1475) && doorway_at(tunnel, 25, -14080, 5742, 5010));

    scenario = "the tunnel's corners at the doorway do not move in the spectral realm";
    list = ptr(tunnel, T(tunnel) + T_MORPHDIFF);
    CHECK((g16(tunnel, list) == 0) && (g16(tunnel, list + 2) == 0) && (g16(tunnel, list + 4) == 0) && (g16(tunnel, list + 6) == NEXT * 4) && (g16(tunnel, list + 8) == -14080));
    CHECK((g16(tunnel, list + 14) == 5) && (g16(tunnel, list + 16) == 6) && (g16(tunnel, list + 18) == 7));

    scenario = "the upgrade is where it was, and its scene stands on the tunnel's floor";
    {
        long upgrade = find_intro(d, "healthu", 1), marker = find_intro(d, "marker", 101);

        CHECK((g32(d, upgrade + 0x14) == 3923) && (g16(d, upgrade + 0x22) == -3075) && (g16(d, upgrade + 0x24) == -1019));
        CHECK((g32(d, marker + 0x14) == 3924) && (g16(d, marker + 0x20) == 49) && (g16(d, marker + 0x24) == -1399));
    }
}

static void test_objects(void)
{
    Drm *d = &level[TRAIN9], *gate = &level[CATHY1];
    long it = find_intro(d, "wportal", 1), old = ptr(gate, T(gate) + 0x0C) + INTRO_SIZE;
    int i;

    scenario = "the Cathedral's portal is behind the bars, with a number that no save has";
    CHECK((it != 0) && (g32(d, it + 0x14) == 6662) && (g16(d, it + 0x20) == -279) && (g16(d, it + 0x22) == -3400) && has_object(d, "wportal"));
    CHECK((g32(d, T(d) + 0x08) == 4) && (it == ptr(d, T(d) + 0x0C) + 3 * INTRO_SIZE));

    scenario = "a marker has its place in cathy1";
    CHECK((find_intro(gate, "wportal", 1) == 0) && (old == find_intro(gate, "marker", 1)) && (g32(gate, old + 0x14) == 6661) && (g32(gate, T(gate) + 0x08) == 3));

    scenario = "the tunnel's rooms are under water like the disc's, and load only what the disc has";

    for (i = TRAIN10; i <= FILL5; i++)
    {
        Drm *r = &level[i];

        CHECK((g32(r, offsetof(Level, fogFar)) == (3000 << 16 | 7000)) && (g32(r, offsetof(Level, holdFogFar)) == (3100 << 16 | 7100)));
        CHECK((g32(r, offsetof(Level, unitFlags)) == 5) && (g32(r, offsetof(Level, backColorR)) == 0x141E28) && (g32(r, offsetof(Level, specturalColorR)) == 0x3C2800));
        CHECK(has_object(r, "waterfx") && !has_object(r, "force") && (g32(r, find_intro(r, "raziel", 1) + 0x14) == 6659 + i - TRAIN10));
    }

    scenario = "a start in the tunnel is behind the first stretch";
    CHECK(g16(&level[TRAIN10], find_intro(&level[TRAIN10], "raziel", 1) + 0x22) == 5511);
}

static void test_lake(void)
{
    Drm *d = &level[FILL5];

    scenario = "the tunnel ends at the lake's own opening, with its light";
    CHECK(leads(d, 75, "fill1,76") && leads(&level[FILL1], LAKE_DOORWAY, "fill5,75") && doorway_at(d, 75, -6452, -1935, 1));
    CHECK(is_at(d, BED * 4, -6131, -1437, 1) && is_at(d, BED * 4 + 3, -5758, -11, 1) && is_at(d, SIDE * 4 + 3, -6126, -1445, 833));
    CHECK(is_at(d, ROOF * 4 + 3, -5971, -657, 982));            /* the top of the arch is not in April's doorway */
    CHECK(is_at(d, BED * 4 + 1, -6944, -1350, 123) && (light_of(d, BED * 4) == FILL1 * 10) && (light_of(d, BED * 4 + 1) == FILL5 * 10 + 1));
}

static void test_gate(void)
{
    static const short low[3] = { 7400, -10520, -10 }, high[3] = { 7800, -9200, 1300 };
    Drm *d = &level[CATHY1];
    int i;

    scenario = "cathy1 has a wall that nobody can pass, on one side";
    CHECK(faces_in(d, low, high) == 8);

    for (i = 0; i < 8; i++)
    {
        long face = face_of(d, &gate_piece[GATE_FRONT + i / 2], i % 2);
        Tex x;

        read_tex(entry_of_face(d, face), &x);
        CHECK((x.x0 == moves[0].toX) && (x.y0 == moves[0].toY) && (x.clutX == moves[0].toClutX) && (x.clutY == moves[0].toClutY));
        CHECK((g16(d, face + 6) & 0xFF) == ((i % 2) ? 2 : 0));
        CHECK(!(g16(d, ptr(d, T(d) + T_TEXSTART) + (g16(d, face + 10) & 0xFFFF) + 10) & 0x1000));
    }

    scenario = "no doorway is behind it, and the rest of the room stays";
    CHECK((signal_face(d, GATE_DOORWAY) == 0) && (g32(d, ptr(d, T(d) + T_PORTALS)) == 1) && leads(d, 11, "cathy2,12"));
    CHECK(entry_of_face(d, face_of(d, &gate_piece[OTHER_WALL], 0)) == entry_at(d, OTHER_WALL));
}

static void test_pictures(void)
{
    static const struct { int file, starts_as; } base[] = { { TRAIN10, TRAIN9 }, { FILL5, FILL1 }, { TRAIN8, TRAIN8 } };
    int i;

    test_blocks();

    scenario = "a new block starts as that of the room beside it";

    for (i = 0; i < COUNT(base); i++)
    {
        CHECK(((unsigned short *)(room[base[i].file].image + CRM_HEADER))[OWN_WORD] == 1000 + base[i].starts_as);
    }
}

/* --- rooms that are not as expected --- */

static void smaller_niche(void) { move_corner(TRAIN9, 0, -1000); }
static void wide_niche(void) { move_corner(TRAIN9, FRONT, -800); p16(&level[TRAIN9], ptr(&level[TRAIN9], T(&level[TRAIN9]) + T_VERTICES) + (FRONT * 4 + 3) * VERTEX_SIZE, 200); }
static void dark_tunnel(void) { cut_pointer(&level[TRAIN10], T(&level[TRAIN10]) + T_MORPHCOLOR); }
static void no_tunnel(void) { other_number(TRAIN10, 25); }
static void other_stretch(void) { move_corner(TRAIN10, STRETCH + 1, -15000); }
static void no_lake(void) { other_number(FILL1, LAKE_DOORWAY); }
static void no_start(void) { cut_pointer(&level[FILL5], T(&level[FILL5]) + 0x0C); }
static void no_scene(void) { rename_object(TRAIN9, "marker", 101); }
static void no_portal(void) { rename_object(CATHY1, "wportal", 1); }
static void other_wall(void) { move_corner(FEBRUARY_CATHY1, 0, 7750); }
static void open_gate(void) { p16(&level[CATHY1], ptr(&level[CATHY1], T(&level[CATHY1]) + T_FACES) + GATE_BACK * 2 * FACE_SIZE + 6, 0); }
static void no_gate_doorway(void) { other_number(CATHY1, GATE_DOORWAY); }
static void other_picture(void) { entry_at(&level[FILL5], ROOF)[1] = 200; entry_at(&level[FILL5], ROOF)[2]++; }

static void odd_end(void) { p32(&level[CATHY1], T(&level[CATHY1]) + T_TEXEND, level[CATHY1].size - 1); }

static void test_refusals(void)
{
    static const struct { const char *name; void (*spoil)(void); const char *why; } row[] =
    {
        { "a niche with another back", smaller_niche, "niche of train9" }, { "a niche whose walls are not at the tunnel's", wide_niche, "niche of train9" },
        { "a tunnel without light", dark_tunnel, "niche of train9" }, { "a tunnel without its doorway", no_tunnel, "niche of train9" },
        { "a tunnel with another first stretch", other_stretch, "niche of train9" }, { "a lake without the doorway", no_lake, "fill1" },
        { "a tunnel without a start", no_start, "no start" }, { "a train9 without the scene's marker", no_scene, "scene of train9" },
        { "a cathy1 without the portal", no_portal, "portal of cathy1" }, { "a February wall of another shape", other_wall, "gate of cathy1" },
        { "a gate with one side less", open_gate, "gate of cathy1" }, { "a gate without a doorway", no_gate_doorway, "gate of cathy1" },
        { "a tunnel with another picture", other_picture, "textures" }, { "a room whose list of pictures ends at an odd place", odd_end, "gate of cathy1" }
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
    test_bars();
    test_objects();
    test_lake();
    test_gate();
    test_pictures();
    test_refusals();
    free_rooms();
    puts("PASS sunlight way");

    return 0;
}
