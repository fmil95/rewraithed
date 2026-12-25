/* uncut_stone_forge.c: the altar of the prototype's room stands in the disc's hall,
 * with its back, its light, its scene and the objects of that scene. The rooms are the
 * test's own. Only the places that the builder looks for are the game's. */
#include "../common/check.h"
#include "../common/small_room.h"
#include "../common/forge_scene.h"
#include "uncut_routes.h"

#include <math.h>

#define QUAD(ax, ay, az, bx, by, bz, cx, cy, cz, dx, dy, dz)  { { { ax, ay, az }, { bx, by, bz }, { cx, cy, cz }, { dx, dy, dz } }, 0, NULL }

/* the prototype's altar: the step's outer edge and its tread, the raised stone, the light, and the room round it */
enum { EDGE, TREAD, STONE, BEAM, FLOOR, WALL, OTHERS, ALTAR_PIECES = OTHERS + 20 };
static const Piece4 altar_piece[ALTAR_PIECES] =
{
    [EDGE] = QUAD(2300, -1000, 0, 2300, 600, 0, 2400, 600, 160, 2400, -1000, 160), [TREAD] = QUAD(2400, -1000, 161, 2400, 600, 161, 3200, 600, 161, 3200, -1000, 161),
    [STONE] = QUAD(3200, -900, 161, 3200, 500, 161, 3300, 500, 350, 3300, -900, 350), [BEAM] = QUAD(3000, -600, 70, 3000, 0, 70, 3300, 0, 2673, 3300, -300, 2673),
    [FLOOR] = QUAD(0, 0, 0, 1000, 0, 0, 1000, 1000, 0, 0, 1000, 0), [WALL] = QUAD(3500, -2000, 0, 3500, -1500, 0, 3500, -1500, 2700, 3500, -2000, 2700)
    /* the others are nothing: the room is as large as the floor's pieces need */
};
/* the floor under the altar, beside it, a wall that goes through it, and a gallery above it */
static const Piece4 hall_piece[] =
{
    QUAD(0, 0, -2240, 5000, 0, -2240, 5000, 1000, -2240, 0, 1000, -2240), QUAD(0, 1000, -2240, 5000, 1000, -2240, 5000, 1900, -2240, 0, 1900, -2240),
    QUAD(3000, 0, -2240, 3000, 500, -2240, 3000, 500, 0, 3000, 0, 0), QUAD(3000, 0, 1000, 3500, 0, 1000, 3500, 500, 1000, 3000, 500, 1000)
};

static const SmallObject altar_object[] =
{
    { "raziel", 0, 70, { 0 }, 0 }, { "marker", 1, 71, { 2700, -200, 161 }, 0 }, { "campath", 1, 72, { 1000, -900, 700 }, 1 }, { "campath", 2, 73, { 2700, -200, 800 }, 1 },
    { "hostfor", 0, 74, { 2700, -210, 161 }, 0 }, { "mstone", 0, 75, { 3000, -100, 161 }, 0 }
};
static const SmallObject hall_object[] = { { "marker", 1, 5860, { 10, 20, 30 }, 0 }, { "eaggotr", 0, 5863, { 40, 50, 60 }, 0 } };

static const SmallRoom altar_plan = { "nightb7", 0, altar_piece, ALTAR_PIECES, altar_object, COUNT(altar_object), 0, 0 };
static const SmallRoom hall_plan = { "nightb10", 0, hall_piece, COUNT(hall_piece), hall_object, COUNT(hall_object), 2, 0 };

static Drm hall, altar, back;

/* what the builder has to find by itself */
#define FIRST_ID    6670
static const ForgeIds old_ids = { 71, 72, 73, 74 }, new_ids = { FIRST_ID, FIRST_ID + 1, FIRST_ID + 2, FIRST_ID + 3 };
#define PASS        0x2000      /* TextureFT3.attr */
#define HALL_CODE   52          /* how a corner is drawn: plain, and through each other */
#define LIGHT_CODE  54

/* The second half of the light has an entry of its own, that of the wall. Each corner has its place in the picture. */
static void light_pictures(Drm *d)
{
    static const unsigned char second[3][2] = { { 0, 63 }, { 63, 0 }, { 0, 0 } };
    long faces = ptr(d, T(d) + T_FACES), entry = ptr(d, T(d) + T_TEXSTART) + WALL * ENTRY_SIZE;
    int k;

    p16(d, faces + (BEAM * 2 + 1) * FACE_SIZE + 10, WALL * ENTRY_SIZE);
    p16(d, faces + WALL * 2 * FACE_SIZE + 10, FLOOR * ENTRY_SIZE);
    p16(d, faces + (WALL * 2 + 1) * FACE_SIZE + 10, FLOOR * ENTRY_SIZE);
    p16(d, entry + 10, PASS);
    p16(d, ptr(d, T(d) + T_TEXSTART) + BEAM * ENTRY_SIZE + 10, PASS);

    for (k = 0; k < 3; k++)
    {
        d->body[entry + k * 4] = second[k][0];
        d->body[entry + k * 4 + 1] = second[k][1];
    }
}

/* each corner of the hall has a light of its own, and is drawn in the plain way */
static void light_hall(Drm *d)
{
    long v;

    point_at(d, T(d) + T_MORPHCOLOR, append(d, COUNT(hall_piece) * 4 * 2));

    p16(d, ptr(d, T(d) + T_TEXSTART) + 2, 0x1234);      /* the floor's colours and page */
    p16(d, ptr(d, T(d) + T_TEXSTART) + 6, 13);

    for (v = 0; v < COUNT(hall_piece) * 4; v++)
    {
        const int one[6] = { 20 + (int)v * 25, 0, 0, 0, 0, (int)v * 4 };

        put_light(d, v, (v < 8) ? one : (const int[6]){ 0 });
        d->body[ptr(d, T(d) + T_VERTICES) + v * VERTEX_SIZE + 11] = HALL_CODE;
    }
}

static void make_rooms(void)
{
    Drm *const copy[] = { &altar, &back };
    int i, k;

    drm_free(&hall);
    small_room(&hall, &hall_plan);
    light_hall(&hall);

    for (i = 0; i < 2; i++)
    {
        long v;

        drm_free(copy[i]);
        small_room(copy[i], &altar_plan);
        add_forge(copy[i], &old_ids, 14);
        light_pictures(copy[i]);

        point_at(copy[i], T(copy[i]) + T_MORPHCOLOR, append(copy[i], ALTAR_PIECES * 4 * 2));

        for (v = 0; v < ALTAR_PIECES * 4; v++)      /* each corner has a light of its own */
        {
            const int one[6] = { 100 + (int)v, 0, 0, (int)v, 0, 0 }, foot[6] = { 30, 0, 0, 0, 0, 3 }, top[6] = { 120, 0, 0, 0, 0, 30 };

            put_light(copy[i], v, (v / 4 != BEAM) ? one : (v % 4 < 2) ? foot : top);
            copy[i]->body[ptr(copy[i], T(copy[i]) + T_VERTICES) + v * VERTEX_SIZE + 11] = LIGHT_CODE;
        }

        for (k = 0; k < 2; k++)     /* the target's path also has sizes, as in the prototype */
        {
            long path = ptr(copy[i], find_intro(copy[i], "campath", 2) + 0x38);

            point_at(copy[i], path + 8, ptr(copy[i], path + 4));
        }
    }
}

/* --- the shape --- */

/* the faces of the hall's first group with these corners, in this order: the depth in `push` and the first corner's light in `light` */
static int faces_at(const Piece4 *piece, int *push, int *light)
{
    long tree = find_tree(&hall, 0), leaf;
    int found = 0, i, half;

    for (leaf = ptr(&hall, tree + 4); leaf < ptr(&hall, tree + 8); leaf += LEAF_SIZE)
    {
        for (i = 0; i < g16(&hall, leaf + 0xC); i++)
        {
            long face = ptr(&hall, leaf + 8) + i * FACE_SIZE;

            for (half = 0; half < 2; half++)
            {
                int same = 1, at[3], c, k;

                for (c = 0; c < 3; c++)
                {
                    corner(&hall, face, c, at);

                    for (k = 0; k < 3; k++)
                    {
                        same = same && (at[k] == piece->at[(c == 0) ? 0 : c + half][k]);
                    }
                }

                if (same)
                {
                    *push = (signed char)hall.body[face + 7];
                    *light = hall.body[ptr(&hall, T(&hall) + T_VERTICES) + g16(&hall, face) * VERTEX_SIZE + 8];
                    found++;
                }
            }
        }
    }

    return found;
}

static int faces_drawn(void)
{
    long tree = find_tree(&hall, 0), leaf;
    int n = 0;

    for (leaf = ptr(&hall, tree + 4); leaf < ptr(&hall, tree + 8); leaf += LEAF_SIZE)
    {
        n += g16(&hall, leaf + 0xC);
    }

    return n;
}

/* Each corner of the light has the row of the picture and the spectral light of its height. Returns the faces */
static int light_goes_on(void)
{
    static const int height[4] = { -2250, -754, 743, 2240 }, row[4] = { 63, 42, 21, 0 }, blue[4] = { 3, 12, 21, 30 };
    long face = ptr(&hall, T(&hall) + T_FACES), i;
    int faces = 0, k, n, at[3], got[6];

    for (i = 0; i < g32(&hall, T(&hall) + T_NUMFACES); i++, face += FACE_SIZE)
    {
        for (k = 0; (k < 3) && ((signed char)hall.body[face + 7] == -40); k++)
        {
            corner(&hall, face, k, at);

            for (n = 0; (n < 3) && (height[n] != at[2]); n++)
            {
            }

            get_light(&hall, g16(&hall, face + k * 2) & 0xFFFF, got);
            CHECK((height[n] == at[2]) && (got[5] == blue[n]) && (hall.body[ptr(&hall, T(&hall) + T_TEXSTART) + (g16(&hall, face + 10) & 0xFFFF) + k * 4 + 1] == row[n]));
            faces += (k == 0);
        }
    }

    return faces;
}

static long corner_at(Drm *d, long face, int k) { return ptr(d, T(d) + T_VERTICES) + (g16(d, face + k * 2) & 0xFFFF) * VERTEX_SIZE; }

/* Is (x, y) in the floor's face? `of` gets how much of each corner is there. */
static int covers(Drm *d, long face, int x, int y, double of[3])
{
    int at[3][3], k;
    double all;

    for (k = 0; k < 3; k++)
    {
        corner(d, face, k, at[k]);

        if (at[k][2] != -2240)
        {
            return 0;
        }
    }

    all = (double)(at[1][0] - at[0][0]) * (at[2][1] - at[0][1]) - (double)(at[1][1] - at[0][1]) * (at[2][0] - at[0][0]);

    for (k = 0; k < 3; k++)
    {
        const int *a = at[(k + 1) % 3], *b = at[(k + 2) % 3];

        of[k] = ((double)(b[0] - a[0]) * (y - a[1]) - (double)(b[1] - a[1]) * (x - a[0])) / all;
    }

    return (all > 0) && (of[0] >= 0) && (of[1] >= 0) && (of[2] >= 0);
}

static int floor_pieces(void)
{
    long face = ptr(&hall, T(&hall) + T_FACES), i;
    int n = 0, at[3], k, level;

    for (i = COUNT(hall_piece) * 2; i < g32(&hall, T(&hall) + T_NUMFACES); i++)
    {
        for (k = 0, level = 1; k < 3; k++)
        {
            corner(&hall, face + i * FACE_SIZE, k, at);
            level = level && (at[2] == -2240);
        }

        n += level;
    }

    return n;
}

/* The floor at (x, y): one face as in the old hall, or none under the step */
static void floor_at(int x, int y)
{
    static const short step[6][2] = { { 2540, -690 }, { 3419, -854 }, { 4298, -690 }, { 4298, 690 }, { 3419, 854 }, { 2540, 690 } };
    long face = ptr(&hall, T(&hall) + T_FACES), tree = find_tree(&hall, 0), leaf, old = 0;
    double of[3], was[3];
    int under = 1, found = 0, i, k;
    Drm before;

    for (i = 0; i < 6; i++)
    {
        const short *a = step[i], *b = step[(i + 1) % 6];
        double far = ((double)(b[0] - a[0]) * (y - a[1]) - (double)(b[1] - a[1]) * (x - a[0])) / 900;

        under = under && (far > 0);

        if (fabs(far) < 2)
        {
            return;         /* on the edge */
        }
    }

    small_room(&before, &hall_plan);
    light_hall(&before);

    for (i = 0; i < 4; i++)
    {
        old = covers(&before, ptr(&before, T(&before) + T_FACES) + i * FACE_SIZE, x, y, was) ? ptr(&before, T(&before) + T_FACES) + i * FACE_SIZE : old;
        i = (old != 0) ? 4 : i;
    }

    for (leaf = ptr(&hall, tree + 4); leaf < ptr(&hall, tree + 8); leaf += LEAF_SIZE)
    {
        for (i = 0; i < g16(&hall, leaf + 0xC); i++)
        {
            int light[2] = { 0 }, blue[2] = { 0 }, row[2][2] = { { 0 } }, got[6];

            face = ptr(&hall, leaf + 8) + i * FACE_SIZE;

            if (!covers(&hall, face, x, y, of))
            {
                continue;
            }

            found++;

            for (k = 0; k < 3; k++)
            {
                const unsigned char *e = hall.body + ptr(&hall, T(&hall) + T_TEXSTART) + (g16(&hall, face + 10) & 0xFFFF) + k * 4;
                const unsigned char *o = before.body + ptr(&before, T(&before) + T_TEXSTART) + (g16(&before, old + 10) & 0xFFFF) + k * 4;

                CHECK((hall.body[corner_at(&hall, face, k) + 11] == HALL_CODE) && (g16(&hall, (e - hall.body) + 2) == g16(&before, (o - before.body) + 2)));
                light[0] += (int)(of[k] * 100 * hall.body[corner_at(&hall, face, k) + 8]);
                light[1] += (int)(was[k] * 100 * before.body[corner_at(&before, old, k) + 8]);
                get_light(&hall, g16(&hall, face + k * 2) & 0xFFFF, got);
                blue[0] += (int)(of[k] * 100 * got[5]);
                get_light(&before, g16(&before, old + k * 2) & 0xFFFF, got);
                blue[1] += (int)(was[k] * 100 * got[5]);
                row[0][0] += (int)(of[k] * 100 * e[0]);
                row[0][1] += (int)(of[k] * 100 * e[1]);
                row[1][0] += (int)(was[k] * 100 * o[0]);
                row[1][1] += (int)(was[k] * 100 * o[1]);
            }

            CHECK((abs(light[0] - light[1]) < 150) && (abs(blue[0] - blue[1]) < 150) && (abs(row[0][0] - row[1][0]) < 150) && (abs(row[0][1] - row[1][1]) < 150));
        }
    }

    CHECK((old != 0) && (found == !under));
    drm_free(&before);
}

static void test_shape(void)
{
    /* (240, 225, -2240) from their old places. What was at the floor is 10 under it. The light goes to the hall's ceiling, in three parts */
    static const struct { const char *name; Piece4 at; int push, light; } part[] =
    {
        { "the step's edge goes into the floor", QUAD(2540, -775, -2250, 2540, 825, -2250, 2640, 825, -2080, 2640, -775, -2080), 0, 100 + EDGE * 4 },
        { "the tread is on the step", QUAD(2640, -775, -2079, 2640, 825, -2079, 3440, 825, -2079, 3440, -775, -2079), 0, 100 + TREAD * 4 },
        { "the stone is behind it", QUAD(3440, -675, -2079, 3440, 725, -2079, 3540, 725, -1890, 3540, -675, -1890), 0, 100 + STONE * 4 },
        { "the light starts in the floor, and nothing hides it", QUAD(3240, -375, -2250, 3240, 225, -2250, 3340, 225, -754, 3340, -275, -754), -40, 30 },
        { "its second part starts where the first one ends", QUAD(3340, -275, -754, 3340, 225, -754, 3440, 225, 743, 3440, -175, 743), -40, 60 },
        { "its last part ends at the ceiling", QUAD(3440, -175, 743, 3440, 225, 743, 3540, 225, 2240, 3540, -75, 2240), -40, 90 },
        { "the back is the front after half a turn", QUAD(4298, 775, -2250, 4298, -825, -2250, 4198, -825, -2080, 4198, 775, -2080), 0, 100 + EDGE * 4 }
    };
    int i, push = 0, light = 0;

    make_rooms();
    scenario = "the altar joins the hall";
    CHECK(stone_forge(&hall, &altar, &back) && !hall.bad);

    for (i = 0; i < COUNT(part); i++)
    {
        scenario = part[i].name;
        CHECK((faces_at(&part[i].at, &push, &light) == 2) && (push == part[i].push) && (light == part[i].light));
    }

    scenario = "nothing else of the old room comes along, and the hall keeps its own";
    CHECK(faces_drawn() == (COUNT(hall_piece) - 1 + COUNT(part)) * 2 + floor_pieces());
    CHECK(g32(&hall, T(&hall) + T_NUMTREES) == hall_plan.groups + 2);       /* a save has a record of each */

    for (i = 1; i < COUNT(hall_piece); i++)
    {
        CHECK((faces_at(&hall_piece[i], &push, &light) == 2) && (push == 0));
    }

    scenario = "the floor ends at the step, and looks as before outside it";

    for (i = 0; i < 40 * 20; i++)
    {
        floor_at(37 + (i % 40) * 125, 11 + (i / 40) * 97);      /* also over the tile that the step does not touch */
    }

    scenario = "the light's picture and its spectral light go on from part to part";
    CHECK(light_goes_on() == 6);
}

/* --- the objects --- */

static void test_objects(void)
{
    static const struct { const char *name; int num, x, y, z; } object[] =
    {
        { "marker", 9, 2940, 25, -2079 }, { "campath", 1, 1240, -675, -1540 }, { "campath", 2, 2940, 25, -1440 }, { "hostfor", 0, 2940, 15, -2079 }, { "mstone", 0, 3240, 125, -2079 }
    };
    long it, path, key;
    int i;

    scenario = "the scene's objects are at the altar, with new UniqueIDs";
    CHECK((g32(&hall, T(&hall) + 0x08) == COUNT(hall_object) + COUNT(object)) && (g32(&hall, offsetof(Level, numIntros)) == COUNT(hall_object) + COUNT(object)));

    for (i = 0; i < COUNT(object); i++)
    {
        it = find_intro(&hall, object[i].name, object[i].num);
        CHECK((it != 0) && (g32(&hall, it + 0x14) == FIRST_ID + i));
        CHECK((g16(&hall, it + 0x20) == object[i].x) && (g16(&hall, it + 0x22) == object[i].y) && (g16(&hall, it + 0x24) == object[i].z));
    }

    CHECK((g32(&hall, find_intro(&hall, "marker", 1) + 0x14) == 5860) && (g32(&hall, find_intro(&hall, "eaggotr", 0) + 0x14) == 5863));
    CHECK(has_object(&hall, "hostfor") && has_object(&hall, "mstone"));

    scenario = "the path that the camera looks at has no sizes any more";
    path = ptr(&hall, find_intro(&hall, "campath", 2) + 0x38);
    key = ptr(&hall, ptr(&hall, path));
    CHECK((ptr(&hall, path + 8) == 0) && (g16(&hall, key + 2) == 2940) && (g16(&hall, key + 4) == 25) && (g16(&hall, key + 6) == -1440));

    scenario = "its own path keeps its turns";
    path = ptr(&hall, find_intro(&hall, "campath", 1) + 0x38);
    CHECK((ptr(&hall, path + 4) != 0) && (g16(&hall, ptr(&hall, ptr(&hall, path)) + 2) == 1240));
}

/* --- rooms that are not as expected --- */

static void rename_object(const char *name, int num) { p32(&altar, find_intro(&altar, name, num) + 0x10, 9); }
static void no_marker(void) { rename_object("marker", 1); }
static void no_camera(void) { rename_object("campath", 1); }
static void no_target(void) { rename_object("campath", 2); }
static void no_host(void) { rename_object("hostfor", 0); }
static void no_source(void) { rename_object("mstone", 0); }
static void no_path(void) { cut_pointer(&altar, find_intro(&altar, "campath", 2) + 0x38); }
static void no_scene(void) { p16(&altar, find_event(&altar, -1), 7); }
static void no_start(void) { p16(&altar, find_event(&altar, 1), 7); }
static void hall_script(void) { add_event(&hall, 3); }
static void no_group(void) { p16(&hall, find_tree(&hall, 0) + 0x1A, 9); }
static void no_light(void) { cut_pointer(&altar, T(&altar) + T_MORPHCOLOR); }
static void light_in_back(void) { p32(&back, 0x10, 1); }

static void no_step(Drm *d)
{
    long v = ptr(d, T(d) + T_VERTICES);
    int i;

    for (i = 0; i < (BEAM + 1) * 4; i++)
    {
        p16(d, v + i * VERTEX_SIZE, 100);
    }

    p16(d, ptr(d, T(d) + T_TEXSTART) + BEAM * ENTRY_SIZE + 10, 0);
    p16(d, ptr(d, T(d) + T_TEXSTART) + WALL * ENTRY_SIZE + 10, 0);
}

static void no_floor(void)
{
    int v;

    for (v = 0; v < COUNT(hall_piece) * 4; v++)
    {
        p16(&hall, ptr(&hall, T(&hall) + T_VERTICES) + v * VERTEX_SIZE + 4, v);
    }
}

static void small_altar(void) { p32(&altar, T(&altar) + T_NUMVERTICES, OTHERS * 4); }
static void bare_floor(void) { p16(&hall, ptr(&hall, T(&hall) + T_FACES) + 10, -1); }
static void lost_picture(void) { p16(&hall, ptr(&hall, T(&hall) + T_FACES) + 10, 0xF000); }

static void no_front(void) { no_step(&altar); }
static void no_back(void) { no_step(&back); }

static void test_refusals(void)
{
    static const struct { const char *name; void (*spoil)(void); } row[] =
    {
        { "no marker", no_marker }, { "no camera", no_camera }, { "no target", no_target }, { "no host", no_host }, { "no source of the element", no_source }, { "a target without a path", no_path },
        { "no scene", no_scene }, { "no event that starts it", no_start }, { "a hall with a script", hall_script }, { "a hall without its first group", no_group }, { "a hall with another floor", no_floor },
        { "a floor without a picture", bare_floor }, { "a floor whose picture is not in the list", lost_picture }, { "an altar room too small for the floor", small_altar },
        { "a back that cannot turn", light_in_back }, { "an altar without its shape", no_front }, { "a back without its shape", no_back },
        { "an altar without the light of the spectral realm", no_light }
    };
    int i;

    for (i = 0; i < COUNT(row); i++)
    {
        scenario = row[i].name;
        make_rooms();
        row[i].spoil();
        CHECK(!stone_forge(&hall, &altar, &back));
    }
}

int main(void)
{
    test_shape();
    test_objects();
    check_forge(&hall, &new_ids, 14);
    test_refusals();
    drm_free(&hall);
    drm_free(&altar);
    drm_free(&back);
    puts("PASS stone forge");

    return 0;
}
