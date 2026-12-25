/* uncut_undercity.c: the Undercity in the Human Citadel. The test makes small
 * rooms with the doorways, textures and scripts that the builder looks for.
 * city9 has the April prototype's layout and the pipe's two rooms have
 * February's. proto_convert.c converts them. The built rooms go through the
 * game's loader (LOAD_RelocBinaryData), and the game's code crosses their
 * triggers (COLLIDE.c). A retail save of the disc's city9 goes into the built
 * one (SAVEINFO.c, INSTANCE.c). The rooms that move the camera run their events
 * (EVENT.c) on the game's camera (CAMERA.c).
 *
 * uncut_undercity_rooms.c is included, for its table of images. Each room has
 * the images that the table looks for, of random colours. */
#include "../../src/uncut_undercity_rooms.c"
#include "../common/check.h"
#include "../common/image_moves.h"
#include "../common/small_room.h"
#include "Game/CAMERA.h"
#include "Game/COLLIDE.h"
#include "Game/EVENT.h"
#include "Game/INSTANCE.h"
#include "Game/LOAD3D.h"
#include "Game/SAVEINFO.h"
#include "Game/STREAM.h"

GameTracker gameTrackerX;
long DoMainMenu;
long cameraMode;
void SAVE_Init_psx(GameTracker *gt);
long EVENT_DoTGroupAction(TGroupObject *terrainGroup, StackType *operand2);

char *MEMPACK_Malloc(unsigned long size, unsigned char type)
{
    (void)type;
    return calloc(1, size);
}

void port_daylight_restore(void)
{
}

/* --- small rooms --- */

#define DOORS       3
#define PICTURES    64                      /* the most images of one room */
enum { AS_JULY, AS_APRIL, AS_FEBRUARY };             /* the layout of a room's structs */

static const char *const unit[UNDERCITY_FILES] =
{
    "city8", "city9", "city10", "city11", "city12", "city16", "undrct1", "undrct2", "undrct3", "undrct4", "undrct5", "undrct8",
    "undrct9", "undrct10", "undrct11", "undrct12", "undrct15", "undrct16", "undrct17", "undrct20", "undrct21", "undrct22", "undrct23", "undrct24",
    "undrct25", "undrct26", "city9"
};

/* A doorway: its trigger's number (0: no signal), where it leads, and two
 * corners. The rectangle is flat in x or y, or nearly so. Its trigger faces the
 * higher side, or the lower one (`back`). */
typedef struct
{
    int num;
    const char *to;
    short low[3], high[3];
    int back;
} Door;

typedef struct
{
    int layout;
    Door door[DOORS];
    Picture picture[2];                     /* those that do not move */
} Room;

/* city10's doorways are not where the two rooms beside it have
 * theirs. */
static const Room shape[UNDERCITY_FILES] =
{
    [CITY8] = { AS_JULY, { { 1, "city1,2", { 0, 50, 0 }, { 300, 50, 400 } }, { 2, "city9,1", { 0, 0, 0 }, { 300, 0, 400 } } },
      { { 256, 0, 64, 64, 0, 208, 110, 1 << CITY8 | 1 << CITY9 }, { 272, 0, 64, 64, 0, 240, 110, 1 << CITY8 | 1 << CITY9 } } },
    [CITY9] = { AS_APRIL, { { 2, "city10,1", { 0, 900, 0 }, { 300, 900, 400 } }, { 0, NULL, { 7694, -2561, -642 }, { 8974, -2561, 629 } },
        { 3, "city10,2", { 500, 900, 0 }, { 800, 900, 400 } } } },
    [CITY10] = { AS_JULY, { { 1, "city9,2", { 70, 80, 90 }, { 370, 80, 490 }, 1 }, { 2, "city9,3", { 400, 900, 30 }, { 700, 900, 430 }, 1 },
        { 3, "city11,1", { -60, -70, -80 }, { 240, -70, 320 }, 1 } }, { { 256, 64, 64, 64, 0, 288, 110, 1 << CITY9 | 1 << CITY10 }, { 272, 0, 64, 64, 0, 240, 110, 1 << CITY9 | 1 << CITY10 } } },
    [CITY11] = { AS_JULY, { { 1, "city10,3", { 0, 2500, -500 }, { 300, 2500, -100 } }, { 0, NULL, { -660, 2342, -7144 }, { -660, 3700, -5786 } } },
      { { 256, 64, 64, 64, 0, 288, 110, 1 << CITY11 | 1 << CITY12 }, { 272, 0, 64, 64, 0, 240, 110, 1 << CITY11 | 1 << CITY12 } } },
    [CITY12] = { AS_FEBRUARY, { { 1, "city11,2", { -660, 2342, -7144 }, { -660, 3700, -5786 } }, { 98, "city16,97", { 2686, 2086, -10878 }, { 2686, 3611, -9147 } } } },
    [CITY16] = { AS_FEBRUARY, { { 97, "city12,98", { 2686, 2086, -10878 }, { 2686, 3611, -9147 } }, { 2, "undrct1,90", { 10880, -1396, -14072 }, { 10880, 1163, -12792 } } } },
    [UNDRCT1] = { AS_JULY, { { 1, "undrct2,1", { 12160, 6390, -12447 }, { 12160, 7670, -10527 }, 1 } }, { { 320, 0, 64, 64, 0, 304, 110, 1 << UNDRCT1 | 1 << CITY12 | 1 << CITY16 }, { 272, 64, 64, 64, 0, 320, 110, 1 << UNDRCT1 | 1 << CITY12 | 1 << CITY16 } } },
    [UNDRCT15] = { AS_JULY, { { 3, "undrct1,8", { 0, 900, 0 }, { 300, 900, 400 } }, { 4, "undrct1,9", { 300, 900, 0 }, { 600, 900, 400 } } } },
    [UNDRCT24] = { AS_JULY, { { 20, "undrct25,21", { 0, 0, 0 }, { 300, 0, 400 } }, { 10, "undrct17,11", { 3910, -640, 3200 }, { 5190, -640, 5120 } } },
      { { 352, 0, 64, 64, 0, 448, 110, 1 << UNDRCT24 }, { 368, 0, 64, 64, 0, 464, 110, 1 << UNDRCT24 } } },
    [UNDRCT25] = { AS_JULY, { { 21, "undrct24,20", { 0, 0, 0 }, { 300, 0, 400 } }, { 22, "city9,23", { 0, 2203, 0 }, { 1280, 2203, 1271 } } },
      { { 320, 0, 64, 64, 0, 304, 110, 1 << CITY9 | 1 << UNDRCT25 }, { 336, 0, 64, 64, 0, 320, 110, 1 << CITY9 | 1 << UNDRCT25 } } },
    [UNDRCT23] = { AS_JULY, { { 0 } }, { { 0, 128, 64, 63, 0, 416, 255, 1 << UNDRCT23 | 1 << UNDRCT26 }, { 496, 129, 64, 63, 0, 80, 254, 1 << UNDRCT23 | 1 << UNDRCT26 } } }
};

/* the doorway in the pipe, in undrct1 and in city16 */
static const Door ring[2] =
{
    { 90, "city16,2", { 7190, 6434, -12447 }, { 7320, 7708, -11167 } }, { 2, "undrct1,90", { 7830, -712, -14072 }, { 7960, 562, -12792 }, 1 }
};

/* the pictures of a room: those that stay, then those of the builder's tables. Returns their count. */
static int pictures_of(int room, Picture *list)
{
    int n = 0, i;

    for (i = 0; (i < 2) && (shape[room].picture[i].w != 0); i++)
    {
        list[n++] = shape[room].picture[i];
    }

    for (i = 0; i < COUNT(moves); i++)
    {
        const ImageMove *m = &moves[i];

        if (m->of & (1 << room))
        {
            list[n++] = (Picture){ m->x, m->y, m->w, m->h, m->mode, m->clutX, m->clutY, m->rooms };
        }
    }

    for (i = 0; i < COUNT(copies); i++)
    {
        const SharedImage *c = &copies[i];
        int mode = (c->colours == 0) ? 2 : (c->colours == 256);

        if (c->from == room)
        {
            list[n++] = (Picture){ c->x, c->y, c->w * (4 >> mode), c->h, mode, c->clutX, c->clutY, 1 << room | c->rooms };
        }
    }

    CHECK(n <= PICTURES);

    return n;
}

static Drm rooms[UNDERCITY_FILES];
static unsigned short blocks[UNDERCITY_FILES][BLOCK_H][BLOCK_W];
static int missing, cut;                /* a file that is not there, one that ends early */

/* where a field of the July build's Level and Terrain is in another layout */
static long level_at(int layout, long field)
{
    static const struct { long first, by; } moved[][2] = { [AS_APRIL] = { { 0xE8, 8 }, { 0x1000, 0 } }, [AS_FEBRUARY] = { { 0x50, 8 }, { 0xF0, 8 } } };

    if (layout != AS_JULY)
    {
        field -= ((field >= moved[layout][0].first) ? moved[layout][0].by : 0) + ((field >= moved[layout][1].first) ? moved[layout][1].by : 0);
    }

    return field;
}

static long terrain_at(int layout, long field)
{
    return ((layout == AS_JULY) || (field < 0x3C)) ? field : field + 8;
}

static int entry_size(int layout) { return (layout == AS_FEBRUARY) ? ENTRY_SIZE + 4 : ENTRY_SIZE; }

static void put_vertex(Drm *d, long vertices, int v, int x, int y, int z)
{
    long at = vertices + v * VERTEX_SIZE;

    p16(d, at, x);
    p16(d, at + 2, y);
    p16(d, at + 4, z);
    p32(d, at + 8, 0x01020300 + v);
}

static void put_face(Drm *d, long face, int a, int b, int c, int normal, int signal)
{
    p16(d, face, a);
    p16(d, face + 2, b);
    p16(d, face + 4, c);
    p16(d, face + 8, normal);
    p16(d, face + 10, signal);
}

static int flat_axis(const Door *door) { return (door->high[0] - door->low[0] < door->high[1] - door->low[1]) ? 0 : 1; }

/* two faces with four vertices, from the number `v` on */
static void put_door(Drm *d, long face, long vertices, int v, const Door *door, int signal)
{
    static const int corner[4][2] = { { 0, 0 }, { 0, 1 }, { 1, 1 }, { 1, 0 } };
    int flat = flat_axis(door), k;

    for (k = 0; k < 4; k++)
    {
        int across = corner[k][0] ? door->high[1 - flat] : door->low[1 - flat];

        put_vertex(d, vertices, v + k, flat ? across : door->low[0], flat ? door->low[1] : across,
            corner[k][1] ? door->high[2] : door->low[2]);
    }

    for (k = 0; k < 2; k++, face += FACE_SIZE)
    {
        put_face(d, face, v, v + 1 + k, v + 2 + k, (door->back ? -1 : 1) * (2 - flat), signal);
        d->body[face + 6] = 0x44;
    }
}

/* --- the wall of undrct1: 4 columns of 3 rows, in two leaves that each have a floor --- */

#define COLUMNS         4
#define WALL_VERTICES   ((COLUMNS + 1) * 4)
#define FLOOR           WALL_VERTICES       /* the first vertex of the two floors */
#define ROOM_VERTICES   (DOORS * 4 + FLOOR + 6)
#define LEAF_FACES      13

static const short wall_y[COLUMNS + 1] = { 5747, 6384, 7024, 7664, 8309 };
static const short wall_z[4] = { -12447, -11807, -11168, -10527 };

/* A leaf's faces: a column and a row, or the floor (-1). The last two faces
 * of the leaf go away with the mouth. So do two others, and a face of the upper
 * row and the floor take their places. */
static const signed char wall_faces[LEAF_FACES][2] =
{
    { 0, 1 }, { 0, 1 }, { 1, 1 }, { 1, 1 }, { 0, 0 }, { 0, 0 }, { 0, 2 }, { 0, 2 }, { 1, 2 }, { 1, 2 }, { -1, 0 }, { 1, 0 }, { 1, 0 }
};

static void put_wall(Drm *d, long list, long vertices, int v)
{
    int i, column, row;

    /* its middle bulges back from its edges, and the row over the mouth has a dip */
    for (i = 0; i < WALL_VERTICES; i++)
    {
        column = i % (COLUMNS + 1);
        row = i / (COLUMNS + 1);
        put_vertex(d, vertices, v + i, ((column % COLUMNS != 0) && ((row == 1) || (row == 2))) ? 10215 : 10240, wall_y[column],
            wall_z[row] - ((column == 2) && (row == 2)) * 10);
    }

    for (i = 0; i < 6; i++)
    {
        put_vertex(d, vertices, v + FLOOR + i, (i % 3 == 0) ? 10240 : 12160, wall_y[i / 3 * 2 + (i % 3 == 2) * 2], -12447);
    }

    for (i = 0; i < 2 * LEAF_FACES; i++)
    {
        const signed char *at = wall_faces[i % LEAF_FACES];
        int upper = (i % LEAF_FACES > 0) && (at[0] == at[-2]) && (at[1] == at[-1]);     /* the second half of a square */
        int a = (at[0] < 0) ? v + FLOOR + i / LEAF_FACES * 3 : v + at[1] * (COLUMNS + 1) + at[0] + i / LEAF_FACES * 2;

        if (at[0] < 0)
        {
            put_face(d, list + i * FACE_SIZE, a, a + 1, a + 2, 100 + i, 0);
        }
        else
        {
            put_face(d, list + i * FACE_SIZE, a, upper ? a + COLUMNS + 2 : a + 1, upper ? a + COLUMNS + 1 : a + COLUMNS + 2, 100 + i, 0);
        }
    }
}

/* a leaf with `n` faces from `face` on, and the bounds of their vertices */
static void put_leaf(Drm *d, long leaf, long face, int n, long vertices)
{
    int box[6] = { 0x7FFF, 0x7FFF, 0x7FFF, -0x7FFF, -0x7FFF, -0x7FFF }, i, k;

    for (i = 0; i < n * 3; i++)
    {
        long v = vertices + g16(d, face + i / 3 * FACE_SIZE + i % 3 * 2) * VERTEX_SIZE;

        for (k = 0; k < 3; k++)
        {
            int c = g16(d, v + k * 2);

            box[k] = (c < box[k]) ? c : box[k];
            box[3 + k] = (c > box[3 + k]) ? c : box[3 + k];
        }
    }

    point_at(d, leaf + 8, face);
    p16(d, leaf + 0xC, n);
    p16(d, leaf + 0xE, 2);
    put_bounds(d, leaf, box);
}

/* the triangle of the pipe's roof in city16 that faces out of the pipe */
static const short roof[3][3] = { { 7943, 374, -12979 }, { 7895, -75, -12792 }, { 8432, -116, -12792 } };

/* a triangle of the pipe's elbow, in front of city12's doorway to the cistern */
static const short elbow[3][3] = { { -1000, 2500, -7000 }, { -1000, 3500, -7000 }, { -2000, 3000, -6000 } };

/* the pipe's pictures have a line that undrct1's lack */
static int lines_of(int room, const Picture *p) { return p->h + (shape[room].layout == AS_FEBRUARY); }

static void make_room(int room)
{
    const Room *s = &shape[room];
    int end = (s->layout == AS_JULY) ? SIGNAL_END : 60, stream = (s->layout == AS_JULY) ? SIGNAL_STREAM : 78, i, k, doors = 0;
    int leaves = (room == UNDRCT1) ? 2 : 1, solid = (room == UNDRCT1) ? 2 * LEAF_FACES : 1, faces = solid, corners = ROOM_VERTICES;
    int size = entry_size(s->layout), pictures;
    Picture picture[PICTURES];
    Drm *d = &rooms[room];
    long t, units, signals, vertices, list, normals, entries, trees, leaf, names, intros;

#define LEVEL(f)    level_at(s->layout, offsetof(Level, f))
#define TERRAIN(f)  (t + terrain_at(s->layout, f))
    drm_free(d);
    memset(d, 0, sizeof(*d));
    append(d, sizeof(Level));
    t = append(d, sizeof(Terrain) + 8);
    point_at(d, 0, t);
    p32(d, LEVEL(streamUnitID), (s->layout == AS_FEBRUARY) ? 60 + room : hash_unit(unit[room]));

    for (i = 0; i < 4; i++)         /* where each fog ends, then where it starts */
    {
        long fog = (i == 0) ? LEVEL(fogFar) : (i == 1) ? LEVEL(spectralFogFar) : (i == 2) ? LEVEL(waterFogFar) : LEVEL(holdFogFar);

        p16(d, fog, (room == UNDRCT1) ? 8000 : 7000);
        p16(d, fog + 2, (room == UNDRCT1) ? 6000 : 5000);
    }

    signals = append(d, DOORS * 40);
    units = append(d, 4 + DOORS * PORTAL_SIZE);
    vertices = append(d, corners * VERTEX_SIZE);
    list = append(d, (solid + DOORS * 2) * FACE_SIZE);
    normals = append(d, 3 * 6);
    p16(d, normals + 6 + 2, 4096);
    p16(d, normals + 12, 4096);
    put_wall(d, (room == UNDRCT1) ? list : append(d, solid * FACE_SIZE * 2 * LEAF_FACES), vertices, DOORS * 4);

    if (room != UNDRCT1)
    {
        put_face(d, list, DOORS * 4 + FLOOR, DOORS * 4 + FLOOR + 1, DOORS * 4 + FLOOR + 2, 1, ((room == CITY16) ? 3 : 1) * size);
    }

    for (i = 0; ((room == CITY12) || (room == CITY16)) && (i < 3); i++)
    {
        const short *at = (room == CITY16) ? roof[i] : elbow[i];

        put_vertex(d, vertices, DOORS * 4 + FLOOR + i, at[0], at[1], at[2]);

        if (room == CITY16)         /* a bright spot */
        {
            p32(d, vertices + (DOORS * 4 + FLOOR + i) * VERTEX_SIZE + 8, 0x01024650);
        }
    }

    for (i = 0; (i < DOORS) && (s->door[i].high[2] != s->door[i].low[2]); i++, faces += 2)
    {
        const Door *door = &s->door[i];
        long signal = signals + doors * 40, portal = units + 4 + doors * PORTAL_SIZE;

        put_door(d, list + faces * FACE_SIZE, vertices, i * 4, door, door->num ? doors * 40 : 0xFFFF);

        if (door->num != 0)
        {
            p32(d, signal, 1);
            p32(d, signal + 4, door->num);
            p32(d, signal + 8, stream);
            p32(d, signal + 12, door->num);
            p32(d, signal + 16, 77);
            set_name16(d, signal + 20, door->to);
            p32(d, signal + 36, end);
            set_name16(d, portal, door->to);
            p32(d, portal + 0x10, door->num);
            p32(d, portal + 0x14, 77);

            for (k = 0; k < 3; k++)
            {
                p16(d, portal + 0x18 + k * 2, door->low[k]);
                p16(d, portal + 0x20 + k * 2, door->high[k]);
            }

            for (k = 0; k < 6; k++)
            {
                memcpy(d->body + portal + 0x2C + k * 8, d->body + vertices + (i * 4 + ((k % 3) ? k % 3 + k / 3 : 0)) * VERTEX_SIZE, 6);
            }

            doors++;
        }
    }

    p32(d, units, doors);
    point_at(d, LEVEL(SignalListStart), signals);
    point_at(d, LEVEL(SignalListEnd), signals + doors * 40);
    point_at(d, TERRAIN(T_SIGNALS), signals);
    point_at(d, TERRAIN(T_PORTALS), units);
    point_at(d, TERRAIN(T_VERTICES), vertices);
    p32(d, TERRAIN(T_NUMVERTICES), corners);
    point_at(d, TERRAIN(T_FACES), list);
    p32(d, TERRAIN(T_NUMFACES), faces);
    point_at(d, TERRAIN(offsetof(Terrain, normalList)), normals);
    p32(d, TERRAIN(T_NUMNORMALS), 3);

    /* the spectral realm's normals and colours, which follow the faces and the vertices */
    if ((room == UNDRCT1) || (room == UNDRCT15) || (room == CITY12) || (room == CITY16))
    {
        point_at(d, TERRAIN(T_MORPHNORMALS), append(d, faces * 2));
        point_at(d, TERRAIN(T_MORPHCOLOR), append(d, corners * 2));

        for (i = 0; i < faces; i++)
        {
            p16(d, g32(d, TERRAIN(T_MORPHNORMALS)) + i * 2, 1000 + g16(d, list + i * FACE_SIZE + 8));
        }

        for (i = 0; i < corners; i++)
        {
            p16(d, g32(d, TERRAIN(T_MORPHCOLOR)) + i * 2, 2000 + i);
        }
    }

    entries = append(d, PICTURES * size);

    pictures = pictures_of(room, picture);

    for (i = 0; i < pictures; i++)
    {
        put_picture(d->body + entries + i * size, &picture[i], lines_of(room, &picture[i]));
    }

    point_at(d, TERRAIN(T_TEXSTART), entries);
    point_at(d, TERRAIN(T_TEXEND), entries + pictures * size);

    /* the tree that shows, and the tree of the signals */
    trees = append(d, 2 * TREE_SIZE);
    leaf = append(d, (leaves + 1) * LEAF_SIZE);
    point_at(d, TERRAIN(T_TREES), trees);
    p32(d, TERRAIN(T_NUMTREES), 2);
    p16(d, trees + TREE_SIZE + 0x1A, -1);

    for (i = 0; i < 2; i++)
    {
        point_at(d, trees + i * TREE_SIZE, leaf + i * leaves * LEAF_SIZE);
        point_at(d, trees + i * TREE_SIZE + 4, leaf + i * leaves * LEAF_SIZE);
        point_at(d, trees + i * TREE_SIZE + 8, leaf + (leaves + i) * LEAF_SIZE);
    }

    for (i = 0; i < leaves; i++)
    {
        put_leaf(d, leaf + i * LEAF_SIZE, list + i * LEAF_FACES * FACE_SIZE, solid / leaves, vertices);
    }

    put_leaf(d, leaf + leaves * LEAF_SIZE, list + solid * FACE_SIZE, faces - solid, vertices);
    names = append(d, 20);
    d->body[names + ((s->layout == AS_FEBRUARY) ? 16 : 0)] = 255;
    point_at(d, LEVEL(objectNameList), names);

    if (s->layout == AS_FEBRUARY)
    {
        set_name16(d, names, "gone");
        intros = append(d, INTRO_SIZE + 4);
        set_name16(d, intros, "raziel");
        p32(d, intros + 0x14, 12);
        p32(d, LEVEL(numIntros), 1);
        point_at(d, LEVEL(introList), intros);
        p32(d, TERRAIN(offsetof(Terrain, numIntros)), 1);
        point_at(d, TERRAIN(offsetof(Terrain, introList)), intros);
    }
}

/* --- April's scenes --- */

#define SPEAKER         1       /* the objects of both events */
#define HOST            2
#define POSE(n)         OBJ(SPEAKER), ATTR(ATTR_ANIMATE), ATTR(ATTR_ANIMATION), NUM(n), SET
#define PLAYER_POSE(a)  PLAYER, ATTR(ATTR_ANIMATE), ATTR(a)

/* The number `n` stands for a line, a pose, or an animation of Raziel's. The
 * words of the result are the same, without Raziel's statements. */
static const short view[] = { DO, TIMER(4), VOICE(299), CALL(0), DONE };
static const short view_built[] = { DO, TIMER(4), VOICE(381), CALL(0), DONE };
static const short speech[] =
{
    DO, POSE(3), PLAYER_POSE(ATTR_HOSTINSTANCE), OBJ(HOST), SET, POSE(7), PLAYER_POSE(ATTR_ANIMATION), NUM(1), SET, VOICE(321),
    PLAYER_POSE(ATTR_PLAY), END, POSE(11), PLAYER, ATTR(ATTR_STARTCONTROL), END, POSE(4), DONE
};
static const short speech_built[] =
{
    DO, POSE(17), POSE(13), VOICE(417), POSE(11), PLAYER, ATTR(ATTR_STARTCONTROL), END, POSE(17), DONE
};

static long make_event(Drm *d, long list, int index, int number, const short *w, int n)
{
    long ev = append(d, sizeof(Event)), objects = append(d, 3 * 4), field = append(d, 4), code = append(d, 8);
    int i;

    point_at(d, list + 4 + index * 4, ev);
    p16(d, ev, number);
    p16(d, ev + 2, 3);
    d->body[ev + 4] = 1;
    point_at(d, ev + E_OBJECTS, objects);
    point_at(d, ev + E_CONDITIONS, append(d, 4));
    point_at(d, ev + E_ACTIONS, field);
    point_at(d, field, code);
    p16(d, code, n);
    point_at(d, code + 4, append(d, n * 2));

    for (i = 0; i < n; i++)
    {
        p16(d, g32(d, code + 4) + i * 2, w[i]);
    }

    /* its marker, one of the two worshippers, and an instance that no intro has */
    for (i = 0; i < 3; i++)
    {
        long ob = append(d, sizeof(EventInstanceObject));

        p16(d, ob, EVENT_ID_INSTANCE);
        p32(d, ob + 4, hash_unit("city9"));
        p32(d, ob + 8, (i == 2) ? 3214 : 3209 + i);
        point_at(d, objects + i * 4, ob);
    }

    return code;
}

static long scene_code[2];

/* The room puts the camera on a path of its own each time that Raziel enters. */
static void make_camera(int room)
{
    static const short enters[] = { IF, OBJ(0), ATTR(ATTR_CROSSED), END, ENDIF };
    static const short take[] = { DO, CAMERA(ATTR_SPLINE0), OBJ(1), SET, CAMERA(ATTR_MODE), NUM(4), SET, DONE };
    static const PathKey key[] = { { 20, { 0, 0, 0 } }, { 20, { 70, 0, 50 } }, { 0, { 90, 300, 60 } } };
    static const short base[3] = { 110, 220, 330 };
    Drm *d = &rooms[room];
    long intro = append(d, INTRO_SIZE), entered = append(d, 12), events = append(d, 4), unitID = hash_unit(unit[room]), ev;
    int object[2];

    put_path(d, intro, "campath", 1, 40 + room, base, key, COUNT(key));
    p32(d, offsetof(Level, numIntros), 1);
    point_at(d, offsetof(Level, introList), intro);
    p32(d, entered + 8, SIGNAL_END);
    point_at(d, offsetof(Level, startUnitMainSignal), entered);
    point_at(d, offsetof(Level, PuzzleInstances), events);
    ev = add_event(d, 1);
    object[0] = event_object(d, ev, EVENT_ID_SIGNAL, -5, unitID, 0);
    object[1] = event_object(d, ev, EVENT_ID_INSTANCE, 0, unitID, 40 + room);
    add_action(d, ev, enters, COUNT(enters), take, COUNT(take), object);
}

/* The gates' scripts. undrct17's name switches that the room does not have.
 * Event 7 of undrct1 and undrct22 names a unit that no build has. */
#define GONE_UNIT       (-28809)

static void make_gates(void)
{
    static const short full[] = { IF, OBJ(0), ATTR(ATTR_VARIABLE), 0, NUM(6), 4, END, ENDIF };      /* 4: == */
    static const short lowers[] = { DO, OBJ(1), ATTR(ATTR_VARIABLE), 0, NUM(2), SET, DONE };
    static const int gate[2][2] = { { 7, 750 }, { 6, 751 } }, water[2] = { UNDRCT1, UNDRCT22 };
    Drm *d = &rooms[UNDRCT17];
    long intros = append(d, 2 * INTRO_SIZE);
    int i, object[2];

    point_at(d, offsetof(Level, PuzzleInstances), append(d, 4));

    for (i = 0; i < 2; i++)
    {
        strcpy((char *)d->body + intros + i * INTRO_SIZE, "plswtch");
        p32(d, intros + i * INTRO_SIZE + 0x10, 2 - i);
        p32(d, intros + i * INTRO_SIZE + 0x14, 768 + i);
        event_object(d, add_event(d, gate[i][0]), EVENT_ID_INSTANCE, 0, hash_unit("undrct17"), gate[i][1]);
    }

    p32(d, g32(d, 0) + offsetof(Terrain, numIntros), 2);
    point_at(d, g32(d, 0) + offsetof(Terrain, introList), intros);

    for (i = 0; i < 2; i++)
    {
        long ev;

        d = &rooms[water[i]];
        point_at(d, offsetof(Level, PuzzleInstances), append(d, 4));
        add_event(d, 1);
        ev = add_event(d, 7);
        object[0] = event_object(d, ev, EVENT_ID_AREA, 0, GONE_UNIT, 0);
        object[1] = event_object(d, ev, EVENT_ID_EVENT, 1, hash_unit(unit[water[i]]), 0);
        add_action(d, ev, full, COUNT(full), lowers, COUNT(lowers), object);
    }
}

static void make_scenes(void)
{
    Drm *d = &rooms[CITY9];
    long intros = append(d, 2 * INTRO_SIZE), list = append(d, 3 * 4), t = g32(d, 0);

    strcpy((char *)d->body + intros, "marker");
    strcpy((char *)d->body + intros + INTRO_SIZE, "wrshp");
    p32(d, intros + 0x14, 3209);
    p32(d, intros + INTRO_SIZE + 0x14, 3210);
    p32(d, offsetof(Level, numIntros), 2);
    point_at(d, offsetof(Level, introList), intros);
    p32(d, t + offsetof(Terrain, numIntros), 2);
    point_at(d, t + offsetof(Terrain, introList), intros);
    p32(d, list, 2);
    point_at(d, offsetof(Level, PuzzleInstances), list);
    scene_code[0] = make_event(d, list, 0, -1, view, COUNT(view));
    scene_code[1] = make_event(d, list, 1, -2, speech, COUNT(speech));
}

/* The disc's objects that April's room gets: each is 100 from the last, in the disc's order. */
static const struct { const char *name; int num; long id; } citizen[] =
{
    { "vlgrc", 1, 4596 }, { "vlgra", 2, 4598 }, { "vlgra", 1, 4599 }, { "soul", 0, 4603 }, { "sluagh", 4, 4604 }, { "sluagh", 3, 4605 },
    { "sluagh", 2, 4606 }, { "sluagh", 1, 4607 }, { "flagcty", 5, 4581 }, { "flagcty", 4, 4580 }, { "flagcty", 3, 4579 }, { "flagcty", 2, 4578 },
    { "flagcty", 1, 4577 }, { "EAGGOTS", 1, 4625 }, { "EAGGOT", 1, 4626 }, { "banrcty", 2, 4576 }, { "banrcty", 1, 4575 }
};

/* the disc's city9: its objects, and event 2, which moves the seven flags */
static void make_citizens(void)
{
    static const short loaded[] = { IF, OBJ(0), ATTR(ATTR_CROSSED), NUM(1), AND, ENDIF };
    Drm *d = &rooms[DISC_CITY9];
    long intros = append(d, COUNT(citizen) * INTRO_SIZE), t = g32(d, 0), ev;
    short flags[7 * 7 + 3] = { DO };
    int i, n = 2;

    p32(d, offsetof(Level, numIntros), COUNT(citizen));
    point_at(d, offsetof(Level, introList), intros);
    p32(d, t + offsetof(Terrain, numIntros), COUNT(citizen));
    point_at(d, t + offsetof(Terrain, introList), intros);
    point_at(d, offsetof(Level, PuzzleInstances), append(d, 4));

    for (i = 0; i < COUNT(citizen); i++)
    {
        const short at[3] = { 100 * i, -100 * i, 7 };

        put_intro(d, intros + i * INTRO_SIZE, citizen[i].name, citizen[i].num, citizen[i].id, at);
    }

    ev = add_event(d, 2);
    event_object(d, ev, EVENT_ID_SIGNAL, -4, hash_unit("city9"), 0);

    for (i = 0; i < COUNT(citizen); i++)
    {
        if (strstr(citizen[i].name, "cty") != NULL)
        {
            const short move[] = { OBJ(event_object(d, ev, EVENT_ID_INSTANCE, 0, hash_unit("city9"), citizen[i].id)), ATTR(ATTR_ANIMATE), ATTR(ATTR_PLAYLOOP), 0 };

            memcpy(&flags[n], move, 6 * sizeof(short));
            n += 6;
        }
    }

    flags[n++] = DONE;
    add_action(d, ev, loaded, COUNT(loaded), flags, n, NULL);
}

/* The blocks: noise that differs in each room. Rooms of the disc that have a
 * picture at one place have the same one. */
static void make_rooms(void)
{
    Picture picture[PICTURES];
    int room, x, y;

    srand(7);
    missing = cut = -1;

    for (room = 0; room < UNDERCITY_FILES; room++)
    {
        make_room(room);

        for (y = 0; y < BLOCK_H; y++)
        {
            for (x = 0; x < BLOCK_W; x++)
            {
                blocks[room][y][x] = (unsigned short)rand();
            }
        }
    }

    for (y = 0; y < 64; y++)
    {
        memcpy(&blocks[CITY10][y][272], &blocks[CITY8][y][272], 16 * 2);
        memcpy(&blocks[CITY11][y][272], &blocks[CITY8][y][272], 16 * 2);
        memcpy(&blocks[CITY11][64 + y][256], &blocks[CITY10][64 + y][256], 16 * 2);
    }

    memcpy(&blocks[CITY10][110][240], &blocks[CITY8][110][240], 16 * 2);
    memcpy(&blocks[CITY11][110][240], &blocks[CITY8][110][240], 16 * 2);
    memcpy(&blocks[CITY11][110][288], &blocks[CITY10][110][288], 16 * 2);

    /* rooms whose picture moves together have the same one */
    for (x = 0; x < COUNT(moves); x++)
    {
        const ImageMove *m = &moves[x];
        int first = 0;

        while (!(m->of & (1 << first)))
        {
            first++;
        }

        for (room = first + 1; room < UNDERCITY_FILES; room++)
        {
            for (y = 0; (m->of & (1 << room)) && (y < m->h); y++)
            {
                memcpy(&blocks[room][m->y + y][m->x], &blocks[first][m->y + y][m->x], (size_t)((m->w + 3) / (4 >> m->mode)) * 2);
            }

            if (m->of & (1 << room))
            {
                memcpy(&blocks[room][m->clutY][m->clutX], &blocks[first][m->clutY][m->clutX], (size_t)(16 << (4 * m->mode)) * 2);
            }
        }
    }

    /* an image of 256 colours that gets 16 does not change if it has no more */
    for (room = 0; room < UNDERCITY_FILES; room++)
    {
        for (x = pictures_of(room, picture) - 1; x >= 0; x--)
        {
            for (y = 16; (picture[x].mode == 1) && (y < 256); y++)
            {
                blocks[room][picture[x].clutY][picture[x].clutX + y] = blocks[room][picture[x].clutY][picture[x].clutX + y % 16];
            }
        }
    }

    make_scenes();
    make_citizens();
    make_gates();
    make_camera(UNDRCT24);
    make_camera(UNDRCT25);
}

/* --- the builder --- */

typedef struct
{
    unsigned char *data;
    long size;
} File;

static File built[UNDERCITY_FILES][2];            /* .drm, .crm */
static int added;
static char asked[UNDERCITY_FILES][2];  /* the files that the builder reads */

/* the room of this layout, or the first one of that name for a `layout` of -1 */
static int room_of(const char *path, int layout, int *image)
{
    char name[64];
    int room;

    for (room = 0; room < UNDERCITY_FILES; room++)
    {
        for (*image = 0; *image < 2; ++*image)
        {
            area_path(unit[room], *image ? "crm" : "drm", name, sizeof(name));

            if ((strcmp(path, name) == 0) && ((layout < 0) || (layout == shape[room].layout)))
            {
                return room;
            }
        }
    }

    CHECK(!"a file of another room");
    return 0;
}

static unsigned char *read_file(void *ctx, const char *build, const char *path, long *size)
{
    int image, room = room_of(path, (build == NULL) ? AS_JULY : (strcmp(build, APRIL) == 0) ? AS_APRIL : AS_FEBRUARY, &image);
    unsigned char *file;

    CHECK(ctx == built);
    asked[room][image] = 1;

    if (missing == room * 2 + image)
    {
        return NULL;
    }

    if (!image)
    {
        return drm_save(&rooms[room], size);
    }

    *size = (cut == room) ? CRM_SIZE - 4 : CRM_SIZE;
    file = calloc(1, CRM_SIZE);
    file[29] = BLOCK_W >> 8;        /* the width and the height */
    file[33] = BLOCK_H >> 8;
    memcpy(file + CRM_HEADER, blocks[room], sizeof(blocks[room]));

    return file;
}

static void add_file(void *ctx, const char *path, const unsigned char *data, long size)
{
    int image, room = room_of(path, -1, &image);

    CHECK((ctx == built) && (built[room][image].data == NULL));
    built[room][image].data = malloc((size_t)size);
    memcpy(built[room][image].data, data, (size_t)size);
    built[room][image].size = size;
    added++;
}

static int build(char *report, size_t size)
{
    int i;

    for (i = 0; i < UNDERCITY_FILES * 2; i++)
    {
        free(built[i / 2][i % 2].data);
        built[i / 2][i % 2].data = NULL;
    }

    added = 0;

    return uncut_way(WAY_UNDERCITY, read_file, add_file, built, report, size);
}

/* a built room, loaded as the game loads a level */
static Level *load_built(int room)
{
    static intptr_t *data[UNDERCITY_FILES];

    free(data[room]);
    data[room] = malloc((size_t)built[room][0].size);
    memcpy(data[room], built[room][0].data, (size_t)built[room][0].size);
    LOAD_RelocBinaryData(data[room], built[room][0].size);

    return (Level *)data[room];
}

/* the bytes of a loaded room: its file without the list of pointers */
static long loaded_size(int room)
{
    return built[room][0].size - (*(long *)built[room][0].data + 512) / 512 * 2048;
}

/* --- checks --- */

/* Raziel crosses the rectangle of `at` from its front, or from its `back`. The
 * number of triggers that he meets, and `list` gets them. */
static int cross(Level *level, const Door *at, int back, MultiSignal **list)
{
    int flat = flat_axis(at), k;
    short from[3], to[3];

    for (k = 0; k < 3; k++)
    {
        int middle = (at->low[k] + at->high[k]) / 2 + ((k == 1 - flat) ? 60 : 0);       /* off the diagonal */
        int side = (k == flat) ? (back ? -50 : 50) : 0;

        from[k] = (short)(middle + side);
        to[k] = (short)(middle - side);
    }

    return COLLIDE_LineWithSignals(&(SVector){ from[0], from[1], from[2] }, &(SVector){ to[0], to[1], to[2] }, list, 4, level);
}

/* The portal at `index` is `door`'s. It has the corners of the two faces of its
 * trigger, the other way round if it is `turned`. Raziel meets the
 * trigger where `at` has its rectangle. */
static void check_doorway(Level *level, int index, const Door *door, const Door *at, int turned)
{
    StreamUnitPortal *portal = (StreamUnitPortal *)((long *)level->terrain->StreamUnits + 1) + index;
    int k;
    char name[16];
    TFace *face = level->terrain->faceList;
    MultiSignal *list[4];

    strcpy(name, door->to);
    *strchr(name, ',') = '\0';
    CHECK((portal->MSignalID == door->num) && (strcmp(portal->tolevelname, door->to) == 0));
    CHECK((portal->minx == at->low[0]) && (portal->miny == at->low[1]) && (portal->minz == at->low[2]));
    CHECK((portal->maxx == at->high[0]) && (portal->maxy == at->high[1]) && (portal->maxz == at->high[2]));
    CHECK(cross(level, at, door->back, list) == 1);
    CHECK((list[0]->signalNum == door->num) && (list[0]->signalList[0].id == SIGNAL_STREAM));
    CHECK(strcmp(list[0]->signalList[0].data.StreamLevel.toname, door->to) == 0);

    /* a doorway that the builder does not change keeps the fixture's ID */
    if (list[0]->signalList[0].data.StreamLevel.streamID != 77)
    {
        CHECK((portal->streamID == hash_unit(name)) && (list[0]->signalList[0].data.StreamLevel.streamID == hash_unit(name)));
    }

    while (!(face->attr & 0xC0) || ((char *)level->terrain->signals + face->textoff != (char *)list[0]))
    {
        face++;
    }

    for (k = 0; k < 6; k++)
    {
        SVector *corner = (k < 3) ? &portal->t1[turned ? 2 - k : k] : &portal->t2[turned ? 5 - k : k - 3];
        unsigned short *v = &face[k / 3].face.v0;

        CHECK(memcmp(corner, &level->terrain->vertexList[v[k % 3]].vertex, 6) == 0);
    }
}

/* the doorway leads there by the unit ID that the disc's name gives */
static void check_linked(Level *level, int index, const Door *door, const Door *at, int turned)
{
    check_doorway(level, index, door, at, turned);
    CHECK(((StreamUnitPortal *)((long *)level->terrain->StreamUnits + 1))[index].streamID != 77);
}

/* the cistern's doorway to the pipe */
static const Door cistern = { 2, "city12,1", { -660, 2342, -7144 }, { -660, 3700, -5786 } };

static void check_doorways(void)
{
    static const Door arch = { 23, "undrct25,22", { 7694, -2561, -642 }, { 8974, -2561, 629 } };
    Level *level = load_built(CITY9);
    MultiSignal *list[4];
    int i;

    scenario = "the arch";
    CHECK(*(long *)level->terrain->StreamUnits == 3);
    check_doorway(level, 0, &shape[CITY9].door[0], &shape[CITY9].door[0], 0);
    check_linked(level, 2, &arch, &arch, 0);

    scenario = "the cellar";
    level = load_built(CITY10);
    check_doorway(level, 0, &shape[CITY10].door[0], &shape[CITY9].door[0], 0);
    check_doorway(level, 1, &shape[CITY10].door[1], &shape[CITY9].door[2], 0);
    check_doorway(level, 2, &shape[CITY10].door[2], &shape[CITY11].door[0], 0);

    scenario = "the pipe";
    level = load_built(CITY11);
    CHECK(*(long *)level->terrain->StreamUnits == 2);
    check_linked(level, 1, &cistern, &cistern, 0);
    level = load_built(CITY12);
    check_linked(level, 0, &shape[CITY12].door[0], &shape[CITY12].door[0], 1);
    check_linked(level, 1, &shape[CITY12].door[1], &shape[CITY12].door[1], 1);
    level = load_built(CITY16);
    check_linked(level, 0, &shape[CITY16].door[0], &shape[CITY16].door[0], 1);
    check_linked(level, 1, &ring[1], &ring[1], 0);
    level = load_built(UNDRCT1);
    CHECK(*(long *)level->terrain->StreamUnits == 2);
    check_doorway(level, 0, &shape[UNDRCT1].door[0], &shape[UNDRCT1].door[0], 0);
    check_linked(level, 1, &ring[0], &ring[0], 0);

    scenario = "out of undrct15 to undrct1";
    level = load_built(UNDRCT15);

    for (i = 0; i < 2; i++)
    {
        Door out = shape[UNDRCT15].door[i];

        out.back = 1;
        check_doorway(level, i, &out, &out, 0);
        CHECK(cross(level, &out, 0, list) == 0);
    }

    for (i = 0; i < 4; i++)
    {
        CHECK(level->terrain->morphNormalIdx[1 + i] == -1001);
    }
}

/* where the level's four fogs start and end */
static void check_fog(Level *level, int near, int far)
{
    CHECK((level->fogNear == near) && (level->spectralFogNear == near) && (level->waterFogNear == near) && (level->holdFogNear == near));
    CHECK((level->fogFar == far) && (level->spectralFogFar == far) && (level->waterFogFar == far) && (level->holdFogFar == far));
}

/* what February's rooms need on the disc, and their fog */
static void check_pipe_rooms(void)
{
    int room;

    scenario = "the pipe's rooms";

    for (room = CITY12; room <= CITY16; room++)
    {
        Level *level = load_built(room);

        CHECK((level->streamUnitID == hash_unit(unit[room])) && (*(unsigned char *)level->objectNameList == 255));
        CHECK((level->introList[0].UniqueID == 6587 + room - CITY12) && (strcmp(level->dynamicMusicName, "ct") == 0));
    }

    /* each has the fog of the room beside it */
    check_fog(load_built(CITY12), 5000, 7000);
    check_fog(load_built(CITY16), 6000, 8000);
}

/* The triangle faces into the pipe, in both realms, and each corner keeps its
 * place in the picture. */
static void check_roof(void)
{
    static const int corner[3] = { 0, 2, 1 };
    Terrain *terrain = load_built(CITY16)->terrain;
    TFace *face = terrain->faceList;
    unsigned char *entry = (unsigned char *)terrain->StartTextureList + face->textoff;
    int k;

    scenario = "the pipe's roof";

    for (k = 0; k < 3; k++)
    {
        CHECK(memcmp(&terrain->vertexList[(&face->face.v0)[k]].vertex, roof[corner[k]], 6) == 0);
    }

    CHECK(((short)face->normal == -1) && (terrain->morphNormalIdx[0] == -1001));
    CHECK((entry[4] == entry[0] + 63) && (entry[5] == entry[1] + 62) && (entry[8] == entry[0] + 63) && (entry[9] == entry[1]));
}

/* The game's collision code finds a face of the pipe also in the room beside it,
 * `shift` away, and with the same light. A line along `axis` meets it. */
static void check_end(const char *name, int room, int pipe, const short corner[3][3], int axis, const int shift[3])
{
    Terrain *terrain = load_built(room)->terrain, *other = load_built(pipe)->terrain;
    TFace *face = &terrain->faceList[terrain->numFaces - 1], *old = other->faceList;
    int at[3][3], i, k;
    SVECTOR from, to;
    PCollideInfo there = { .newPoint = &to, .oldPoint = &from }, back = { .newPoint = &from, .oldPoint = &to };
    LCollideInfo hit;
    TFace *found;

    scenario = name;

    for (i = 0; i < 3; i++)
    {
        TVertex *v = &terrain->vertexList[(&face->face.v0)[i]], *w = &other->vertexList[(&old->face.v0)[i]];

        CHECK((v->vertex.x == w->vertex.x + shift[0]) && (v->vertex.y == w->vertex.y + shift[1]) && (v->vertex.z == w->vertex.z + shift[2]));
        CHECK(*(int *)&v->r0 == *(int *)&w->r0);

        for (k = 0; k < 3; k++)
        {
            at[i][k] = corner[i][k] + shift[k];
        }
    }

    for (i = 0; i < 3; i++)
    {
        int middle = (at[0][i] + at[1][i] + at[2][i]) / 3;

        (&from.vx)[i] = (short)(middle + ((i == axis) ? 60 : 0));
        (&to.vx)[i] = (short)(middle - ((i == axis) ? 60 : 0));
    }

    /* from the front or from the back */
    if ((found = COLLIDE_PointAndTerrainFunc(terrain, &there, 0, NULL, 0, 0, &hit)) == NULL)
    {
        found = COLLIDE_PointAndTerrainFunc(terrain, &back, 0, NULL, 0, 0, &hit);
    }

    CHECK(found == face);
}

static void check_ends(void)
{
    static const int same[3] = { 0, 0, 0 }, undercity[3] = { -640, 7146, 1625 };

    check_end("the pipe's elbow in the cistern", CITY11, CITY12, elbow, 0, same);
    check_end("the stretch of the pipe in undrct1", UNDRCT1, CITY16, roof, 2, undercity);
}

/* The light of vertex `v` of a room of the pipe, in the material realm and in
 * the spectral one (five bits for each colour). It was the vertex's number and
 * 3 and 2, and 2000 and the number. The bright spot's was 80, 70 and 2. */
static void check_light(int room, int v, int r, int g, int b, int spectral)
{
    Terrain *terrain = load_built(room)->terrain;
    TVertex *vertex = &terrain->vertexList[v];

    scenario = "the pipe's light";
    CHECK((vertex->r0 == r) && (vertex->g0 == g) && (vertex->b0 == b));
    CHECK((unsigned short)terrain->MorphColorList[v].morphColor15 == spectral);
}

/* --- the wall in undrct1 --- */

/* the faces of the tree that shows which have (y, z) inside, on the wall's plane */
static int faces_at(Terrain *terrain, int y, int z)
{
    BSPLeaf *leaf = terrain->BSPTreeArray[0].startLeaves;
    int found = 0, i, k;

    for (; leaf < terrain->BSPTreeArray[0].endLeaves; leaf++)
    {
        for (i = 0; i < leaf->numFaces; i++)
        {
            unsigned short *v = &leaf->faceList[i].face.v0;
            int left = 0, right = 0, flat = 1;

            for (k = 0; k < 3; k++)
            {
                Position *a = (Position *)&terrain->vertexList[v[k]].vertex, *b = (Position *)&terrain->vertexList[v[(k + 1) % 3]].vertex;
                long side = (long)(b->y - a->y) * (z - a->z) - (long)(b->z - a->z) * (y - a->y);

                flat = flat && (a->x == 10240);
                left += (side >= 0);
                right += (side <= 0);
            }

            found += flat && ((left == 3) || (right == 3));
        }
    }

    return found;
}

static void check_wall(void)
{
    /* the top of the pipe's end, y and z: its middle reaches the row over the mouth */
    static const short top[][2] =
    {
        { 5750, -11807 }, { 5870, -11327 }, { 6402, -11291 }, { 7024, -11178 }, { 7657, -11291 }, { 8189, -11327 }, { 8309, -11807 }
    };
    static const struct { int added, from; } light[] = { { 0, 10 }, { 5, 5 }, { 9, 14 } };     /* the arch's vertex, the wall's nearest one */
    Level *level = load_built(UNDRCT1);
    Terrain *terrain = level->terrain;
    BSPLeaf *leaf = terrain->BSPTreeArray[0].startLeaves;
    int old = ROOM_VERTICES, y, z, i, k;

    scenario = "the pipe's mouth";

    for (y = 5761; y < 8300; y += 37)
    {
        for (i = 0; y > top[i + 1][0]; i++)
        {
        }

        k = top[i][1] + (top[i + 1][1] - top[i][1]) * (y - top[i][0]) / (top[i + 1][0] - top[i][0]);

        for (z = -12440; z < -10530; z += 29)
        {
            if (abs(z - k) > 3)
            {
                CHECK((faces_at(terrain, y, z) == 0) == (z < k));
            }
        }
    }

    scenario = "the wall's faces";

    for (; leaf < terrain->BSPTreeArray[0].startLeaves + 2; leaf++)
    {
        CHECK(leaf->numFaces == 9);

        for (i = 0; i < leaf->numFaces; i++)
        {
            TFace *face = &leaf->faceList[i];

            CHECK(terrain->morphNormalIdx[face - terrain->faceList] == 1000 + face->normal);

            for (k = 0; k < 3; k++)
            {
                Position *v = (Position *)&terrain->vertexList[(&face->face.v0)[k]].vertex;

                CHECK((v->y >= leaf->box.minY) && (v->y <= leaf->box.maxY) && (v->z >= leaf->box.minZ) && (v->z <= leaf->box.maxZ));
            }
        }
    }

    /* the new trigger's two faces, before the pipe's */
    for (i = terrain->numFaces - 3; i < terrain->numFaces - 1; i++)
    {
        CHECK((terrain->faceList[i].attr == 0x44) && (terrain->faceList[i].normal == terrain->morphNormalIdx[i]));
    }

    scenario = "the wall's light";

    for (i = 0; i < old; i++)       /* this list comes after the normals, which grew */
    {
        CHECK(((short *)terrain->MorphColorList)[i] == 2000 + i);
    }

    for (i = 0; i < COUNT(light); i++)
    {
        CHECK(*(int *)&terrain->vertexList[old + light[i].added].r0 == 0x01020300 + DOORS * 4 + light[i].from);
        CHECK(((short *)terrain->MorphColorList)[old + light[i].added] == 2000 + DOORS * 4 + light[i].from);
    }
}

/* --- a save of the disc's city9 --- */

static Instance raziel;
static InstanceList instance_list;

static StreamUnit *load(int room);

static char tracked[16];                /* the object that the game loads */

/* The game starts to load an object that it has not, and for one with no file
 * it never ends. The test stops there. */
ObjectTracker *STREAM_GetObjectTracker(char *name)
{
    strcpy(tracked, name);

    return NULL;
}

/* what the game loads for a saved object with this place in the list and this UniqueID, or "" */
static const char *saved_object(StreamUnit *unit, int place, int id)
{
    SavedIntroWithIntro saved = { .introOffset = (short)place, .introUniqueID = (short)id };
    int deleted = 0;

    tracked[0] = '\0';
    CHECK((INSTANCE_IntroduceSavedInstanceWithIntro(&saved, unit, &deleted) == NULL) && !deleted);

    return tracked;
}

/* A save has an object by its place in the room's list and by its UniqueID. April's
 * list has others than the disc's. The disc's sluagh (4607) is at another place. */
static void check_saved_objects(void)
{
    StreamUnit *city9;
    int i;

    scenario = "the objects in a save of the disc's city9";
    memset(&StreamTracker, 0, sizeof(StreamTracker));
    gameTrackerX.instanceList = &instance_list;
    city9 = load(CITY9);

    for (i = -1; i < 60; i++)       /* an ID that the room does not have, also at places that the list does not have */
    {
        CHECK(*saved_object(city9, i, 4400 + i) == '\0');
    }

    CHECK((strcmp(saved_object(city9, 1, 6541), "wrshp") == 0) && (strcmp(saved_object(city9, 0, 6541), "wrshp") == 0));
    CHECK(strcmp(saved_object(city9, 12, 4607), "sluagh") == 0);
    city9->level->numIntros = 1;
    CHECK(*saved_object(city9, 1, 6541) == '\0');
}

/* The disc's enemies, villagers and flags are in April's room, each once and with the ID that a save knows. */
static void check_citizens(void)
{
    Level *level = load_built(CITY9);
    Event *flags = NULL;
    int i, k, found = 0;

    scenario = "the disc's objects in April's city9";

    for (i = 0; i < COUNT(citizen); i++)
    {
        int here = (citizen[i].id != 4599) && (strncmp(citizen[i].name, "EAGG", 4) != 0), seen = 0;      /* April has vlgra 1 */

        for (k = 0; k < level->numIntros; k++)
        {
            const Intro *it = &level->introList[k];

            if (it->UniqueID == citizen[i].id)
            {
                CHECK((strncmp(it->name, citizen[i].name, 16) == 0) && (it->intronum == ((citizen[i].id == 4598) ? 3 : citizen[i].num)));
                CHECK((it->position.x == 100 * i) || (strcmp(citizen[i].name, "soul") == 0));
                seen++;
            }
        }

        CHECK(seen == here);
    }

    for (i = 0; i < level->PuzzleInstances->numPuzzles; i++)
    {
        flags = (level->PuzzleInstances->eventInstances[i]->eventNumber == 3) ? level->PuzzleInstances->eventInstances[i] : flags;
    }

    CHECK((flags != NULL) && (flags->numActions == 1) && (flags->numInstances == 8));

    for (i = 0; i < flags->numInstances; i++)
    {
        const EventInstanceObject *it = (const EventInstanceObject *)flags->instanceList[i];

        found += (it->id == EVENT_ID_INSTANCE) && (it->introUniqueID >= 4575) && (it->introUniqueID <= 4581);
    }

    CHECK(found == 7);

    for (i = 0; i < 4; i++)         /* the game loads these with the room */
    {
        static const char *const name[] = { "sluagh", "vlgrc", "flagcty", "banrcty" };
        const char *list = (const char *)level->objectNameList;

        while ((*(const unsigned char *)list != 255) && (strcmp(list, name[i]) != 0))
        {
            list += 16;
        }

        CHECK(*(const unsigned char *)list != 255);
    }
}

/* The disc's city9 has two groups of terrain (the trench's water and another)
 * between the tree that shows and the tree of the signals. A save has them by
 * their places in that list. It must change no other data of April's room,
 * which has no such groups. */
static void check_save(void)
{
    static BSPTree group[4] = { { .ID = 0 }, { .ID = 2, .flags = 1 }, { .ID = 1, .localOffset = { 0, 0, -1613 } }, { .ID = -1 } };
    static Terrain terrain = { .numBSPTrees = 4, .BSPTreeArray = group, .UnitChangeFlags = 3 };
    static Level disc = { .terrain = &terrain, .waterZLevel = -3433 };
    static StreamUnit city9;
    Level *level = load_built(CITY9);
    BSPTree *tree = level->terrain->BSPTreeArray;
    long size = loaded_size(CITY9), i;
    char *before = malloc((size_t)size);

    scenario = "the terrain in a save of the disc's city9";
    SAVE_Init_psx(&gameTrackerX);
    city9.StreamUnitID = hash_unit("city9");
    city9.level = level;
    CHECK(SAVE_CreatedSavedLevel(city9.StreamUnitID, &disc)->numberBSPTreesSaved == 2);
    memcpy(before, level, (size_t)size);
    SAVE_UpdateLevelWithSave(&city9);

    for (i = 0; i < size; i++)
    {
        char *at = (char *)level + i;
        long k = (at - (char *)tree) / TREE_SIZE;
        int group = (at >= (char *)tree) && (k < level->terrain->numBSPTrees) && (tree[k].ID > 0);
        int water = (at >= (char *)&level->waterZLevel) && (at < (char *)(&level->waterZLevel + 1));
        int flags = (at >= (char *)&level->terrain->UnitChangeFlags) && (at < (char *)(&level->terrain->UnitChangeFlags + 1));

        CHECK((*at == before[i]) || group || water || flags);
    }

    free(before);
    CHECK((level->terrain->numBSPTrees == 4) && (tree[1].ID == 1) && (tree[2].ID == 2) && (tree[3].ID == -1));
    CHECK((tree[1].startLeaves->numFaces == 0) && (tree[1].startLeaves->flags == 2) && (tree[2].startLeaves == tree[1].startLeaves));
}

static void check_scene(Level *level, int event, const short *w, int n)
{
    ScriptPCode *code = level->PuzzleInstances->eventInstances[event]->actionList[0];

    CHECK((code->sizeOfPcodeStream == n) && (memcmp(code->data, w, (size_t)n * sizeof(*w)) == 0));
}

/* --- the camera on the paths of undrct24 and undrct25 --- */

StreamUnit *STREAM_GetStreamUnitWithID(long id)
{
    int i;

    for (i = 0; i < 16; i++)
    {
        if ((StreamTracker.StreamList[i].used == 2) && (StreamTracker.StreamList[i].StreamUnitID == id))
        {
            return &StreamTracker.StreamList[i];
        }
    }

    return NULL;
}

Level *STREAM_GetLevelWithID(long id)
{
    StreamUnit *stream = STREAM_GetStreamUnitWithID(id);

    return (stream != NULL) ? stream->level : NULL;
}

/* the fog's table, which this test does not draw with */
void LIGHT_CalcDQPTable(Level *level)
{
    (void)level;
}

/* the events of the loaded rooms, in GAMELOOP_Process's order */
static void run_events(void)
{
    int i;

    EVENT_DoProcess();

    for (i = 0; i < 16; i++)
    {
        StreamUnit *stream = &StreamTracker.StreamList[i];

        if ((stream->used == 2) && (stream->level->PuzzleInstances != NULL))
        {
            EVENT_ProcessEvents(stream->level->PuzzleInstances, stream->level);
        }
    }

    EVENT_ResetAllOneTimeVariables();
}

/* the game has 16 units. No check loads two rooms with one place */
static StreamUnit *unit_of(int room) { return &StreamTracker.StreamList[room % 16]; }

static StreamUnit *load(int room)
{
    StreamUnit *stream = unit_of(room);

    stream->level = load_built(room);
    stream->StreamUnitID = stream->level->streamUnitID;
    stream->used = 2;
    EVENT_AddStreamToInstanceList(stream);

    return stream;
}

static void give_signal(MultiSignal *signal)
{
    signal->flags |= 1;
    EVENT_AddSignalToReset(signal);
}

static int on_path_of(int room)
{
    return (theCamera.mode == 4) && (theCamera.data.Cinematic.posSpline == unit_of(room)->level->introList->multiSpline);
}

/* a game with no room, and its camera */
static void new_game(int mode)
{
    memset(&StreamTracker, 0, sizeof(StreamTracker));
    memset(&theCamera, 0, sizeof(theCamera));
    gameTrackerX.playerInstance = theCamera.focusInstance = &raziel;
    gameTrackerX.instanceList = &instance_list;
    theCamera.stack = -1;
    theCamera.mode = (short)mode;
    EVENT_Init();
}

/* Raziel goes from `room` through doorway `num` to `next`, and the game
 * unloads `room`. The camera must not stay on the path of `room`, or the game
 * would crash. It follows him again, or goes to the path of `next` if that
 * room `takes` it. */
static void check_exit(const char *name, int room, int num, int next, int takes)
{
    const Door *door = shape[room].door;
    StreamUnit *left, *entered;
    MultiSignal *list[4];

    scenario = name;
    new_game(13);
    left = load(room);
    entered = load(next);
    give_signal(left->level->startUnitMainSignal);
    run_events();
    CHECK(on_path_of(room));

    while (door->num != num)
    {
        door++;
    }

    CHECK(cross(left->level, door, door->back, list) == 1);
    give_signal(list[0]);

    if (takes)
    {
        give_signal(entered->level->startUnitMainSignal);
    }

    run_events();
    EVENT_RemoveStreamToInstanceList(left);
    left->used = 0;
    memset(left->level, 0xA5, (size_t)loaded_size(room));
    run_events();
    CHECK(takes ? on_path_of(next) : (theCamera.mode == 13));
}

/* The camera has one mode in the pipe and another one outside. The game sets
 * its own smoothness with a new mode, and keeps the script's for the same mode. */
static void check_pipe_cameras(void)
{
    static const struct { const char *name; int room; const Door *door; int before, mode, smooth; } way[] =
    {
        { "the camera into the pipe from the cistern", CITY11, &cistern, 13, 12, 40 },
        { "the camera into the pipe from undrct1", UNDRCT1, &ring[0], 13, 12, 40 },
        { "the camera out of the pipe to the cistern", CITY12, &shape[CITY12].door[0], 12, 13, 60 },
        { "the camera out of the pipe to undrct1", CITY16, &ring[1], 12, 13, 60 },
        { "the camera in the pipe, from city12", CITY12, &shape[CITY12].door[1], 12, 12, 5 },
        { "the camera in the pipe, from city16", CITY16, &shape[CITY16].door[0], 12, 12, 5 }
    };
    MultiSignal *list[4];
    int i;

    for (i = 0; i < COUNT(way); i++)
    {
        StreamUnit *left;

        scenario = way[i].name;
        new_game(way[i].before);
        theCamera.smooth = 5;
        left = load(way[i].room);
        run_events();
        CHECK((theCamera.mode == way[i].before) && (theCamera.smooth == 5));
        CHECK(cross(left->level, way[i].door, way[i].door->back, list) == 1);
        give_signal(list[0]);
        run_events();
        CHECK(theCamera.mode == way[i].mode);
        give_signal(list[0]);
        run_events();
        CHECK(theCamera.smooth == way[i].smooth);
    }
}

static Event *event_of(Level *level, int number)
{
    int i = 0;

    while (level->PuzzleInstances->eventInstances[i]->eventNumber != number)
    {
        i++;
    }

    return level->PuzzleInstances->eventInstances[i];
}

/* each switch of undrct17 opens the door beside it, and event 6 comes first */
static void check_switches(void)
{
    Level *level = load_built(UNDRCT17);

    scenario = "undrct17's switches";
    CHECK(((EventInstanceObject *)event_of(level, 6)->instanceList[0])->introUniqueID == 769);
    CHECK(((EventInstanceObject *)event_of(level, 7)->instanceList[0])->introUniqueID == 768);
}

/* undrct5's gate is shut again. The event that lowers the water in the rooms
 * beside it runs at one level (6) only. */
static void check_lower_water(void)
{
    static const int room[2] = { UNDRCT1, UNDRCT22 };
    int i;

    for (i = 0; i < 2; i++)
    {
        Event *level;

        scenario = unit[room[i]];
        memset(&StreamTracker, 0, sizeof(StreamTracker));
        EVENT_Init();
        level = event_of(load(room[i])->level, 1);
        level->eventVariables[0] = 1;
        run_events();
        CHECK(level->eventVariables[0] == 1);
        level->eventVariables[0] = 6;
        run_events();
        CHECK(level->eventVariables[0] == 2);
    }
}

/* Raziel leaves a room while its water rises. The game saves the room's height
 * of water after this call, so the water must be at its end. Then nothing
 * writes to the room's memory any more. The world moved by 500 when he went
 * through the doorway (STREAM_RelocateLevel). The water of the other room goes on. */
static void check_moving_water(void)
{
    StreamUnit *left, *other;
    TGroupObject water = { .attribute = ATTR_WATERMOVEZ, .arg = { 640, 200 } };
    int i;

    scenario = "a room that goes away while its water moves";
    memset(&StreamTracker, 0, sizeof(StreamTracker));
    EVENT_Init();
    left = load(UNDRCT1);
    other = load(CITY11);

    for (i = 0; i < 2; i++)
    {
        water.streamUnit = i ? other : left;
        water.bspTree = &water.streamUnit->level->terrain->BSPTreeArray[1];
        water.streamUnit->level->waterZLevel = -854;
        water.bspTree->localOffset.z = 40;
        water.bspTree->globalOffset.z = 40;
        EVENT_DoTGroupAction(&water, NULL);
    }

    gameTrackerX.timeMult = 4096;
    EVENT_ProcessMovingWater();
    CHECK((left->level->waterZLevel == -851) && (other->level->waterZLevel == -851));
    left->level->terrain->BSPTreeArray[0].globalOffset.z += 500;
    left->level->terrain->BSPTreeArray[1].globalOffset.z += 500;
    left->level->waterZLevel += 500;
    left->level->terrain->UnitChangeFlags = 0;
    EVENT_RemoveStreamToInstanceList(left);
    CHECK((left->level->terrain->BSPTreeArray[1].localOffset.z == 640) && (left->level->waterZLevel == 246));
    CHECK(left->level->terrain->UnitChangeFlags & 1);

    left->level->terrain->BSPTreeArray[1].localOffset.z = 7;
    EVENT_ProcessMovingWater();
    CHECK(left->level->terrain->BSPTreeArray[1].localOffset.z == 7);
    CHECK((other->level->waterZLevel == -848) && (other->level->terrain->BSPTreeArray[1].localOffset.z == 46));
}

static int uncut = 1;

int port_has_flag(const char *name)
{
    return uncut && (strcmp(name, "-uncut") == 0);
}

/* Terrain groups that move, as undrct1's five and undrct22's two do in one frame.
 * Each goes up to 640, and `back` frames later it goes down again, in `down`
 * frames. A script counts each move as done. */
static void check_moves(void)
{
    static const struct
    {
        const char *name;
        int uncut, groups, back, down, first, last;     /* where the first group and the last one end */
    } row[] =
    {
        { "eight groups in one frame", 1, 8, 0, 0, 640, 640 },
        { "water that turns round when all of it moves", 1, 8, 10, 100, 0, 0 },
        { "water that comes down faster than it went up", 1, 1, 10, 20, 0, 0 },
        { "water at its end turns round", 1, 8, 150, 100, 0, 0 },
        { "without -uncut: a sixth group", 0, 6, 0, 0, 640, 0 },
        { "without -uncut: water that comes down faster", 0, 1, 10, 20, 640, 640 }
    };
    int i, k, frame;

    for (i = 0; i < COUNT(row); i++)
    {
        BSPTree tree[8] = { { 0 } };
        Terrain terrain = { .BSPTreeArray = tree };
        Level level = { .terrain = &terrain, .waterZLevel = -854 };
        StreamUnit room = { .level = &level };

        scenario = row[i].name;
        uncut = row[i].uncut;
        EVENT_Init();
        gameTrackerX.timeMult = 4096;

        for (frame = 0; frame < 400; frame++)
        {
            for (k = 0; (k < row[i].groups) && ((frame == 0) || ((frame == row[i].back) && (row[i].down > 0))); k++)
            {
                TGroupObject move = { .attribute = (k == 0) ? ATTR_WATERMOVEZ : ATTR_MOVEZ, .arg = { frame ? 0 : 640, frame ? row[i].down : 100 } };

                move.streamUnit = &room;
                move.bspTree = &tree[k];
                EVENT_DoTGroupAction(&move, NULL);
            }

            EVENT_ProcessMovingWater();
        }

        CHECK((tree[0].localOffset.z == row[i].first) && (level.waterZLevel == -854 + row[i].first));
        CHECK(tree[row[i].groups - 1].localOffset.z == row[i].last);
    }

    uncut = 1;
}

/* a new game while water moves: nothing writes to the old room */
static void check_new_game(void)
{
    BSPTree tree[2] = { { 0 } };
    Level level = { 0 };
    StreamUnit room = { .level = &level };
    TGroupObject move = { .attribute = ATTR_MOVEZ, .streamUnit = &room, .arg = { 640, 100 } };
    int k;

    scenario = "a new game while water moves";
    EVENT_Init();

    for (k = 0; k < 2; k++)
    {
        move.bspTree = &tree[k];
        EVENT_DoTGroupAction(&move, NULL);

        if (k == 0)
        {
            EVENT_Init();
        }
    }

    EVENT_ProcessMovingWater();
    CHECK((tree[0].localOffset.z == 0) && (tree[1].localOffset.z == 6));
}

static void check_scenes(Level *level)
{
    EventInstanceObject **object = (EventInstanceObject **)level->PuzzleInstances->eventInstances[1]->instanceList;

    scenario = "the scenes";
    check_scene(level, 0, view_built, COUNT(view_built));
    check_scene(level, 1, speech_built, COUNT(speech_built));

    scenario = "the UniqueIDs";
    CHECK((level->introList[0].UniqueID == 6540) && (level->introList[1].UniqueID == 6541));
    CHECK((object[0]->introUniqueID == 6540) && (object[1]->introUniqueID == 6541) && (object[2]->introUniqueID == 3214));
    CHECK(strcmp(level->dynamicMusicName, "ct") == 0);
}

/* --- the pictures --- */

/* A picture is as before in the block of each room that shows it. The room
 * that has it is one of these. The pipe shows pictures of undrct1. */
static void check_picture(int room, int i, const Picture *p)
{
    int pipe = (shape[room].layout == AS_FEBRUARY), moved = (built[room][0].data != NULL), there, k;
    int from = pipe ? 1 << room | 1 << UNDRCT1 | ((room == CITY12) ? 1 << CITY11 | 1 << CITY10 : 0) : p->from;
    Drm *before = &rooms[room], after = { 0 };
    const unsigned char *old = before->body + g32(before, g32(before, 0) + terrain_at(shape[room].layout, T_TEXSTART)) + i * entry_size(shape[room].layout), *new = old;
    unsigned char stone[ENTRY_SIZE];

    if (moved)
    {
        CHECK(drm_load(&after, built[room][0].data, built[room][0].size));
        new = after.body + g32(&after, g32(&after, 0) + T_TEXSTART) + i * ENTRY_SIZE;
    }

    /* the roof's triangle in city16 is turned, so its last two corners changed places */
    CHECK((new[4] - new[0] == p->w - 1) && (new[5] + new[9] == 2 * new[1] + p->h - 1) && ((new[5] == new[1]) || (new[9] == new[1])));

    if (pipe)
    {
        const ImageMove *m = moves, *own;
        Picture at;

        while (!(m->of & (1 << room)) || (m->x != p->x) || (m->y != p->y))
        {
            m++;
        }

        at = (Picture){ m->toX, m->toY, p->w, p->h, 0, m->toClutX, m->toClutY, 0 };

        for (own = moves; own < moves + COUNT(moves); own++)
        {
            if ((own->rooms & (1 << room)) && (own->toX == m->toX) && (own->toY == m->toY))
            {
                at = (Picture){ own->x, own->y, p->w, p->h, 0, own->clutX, own->clutY, 0 };     /* undrct1's stone moves too */
            }
        }

        put_picture(stone, &at, p->h);
        old = stone;
    }

    for (there = 0; there < UNDERCITY_FILES; there++)
    {
        unsigned char *file = built[there][1].data;

        for (k = 0; (from & (1 << there)) && (k < p->w * p->h); k++)
        {
            CHECK(colour_at(new, file ? (unsigned short *)(file + CRM_HEADER) : blocks[there][0], k % p->w, k / p->w) ==
                  colour_at(old, blocks[pipe ? UNDRCT1 : room][0], k % p->w, k / p->w));
        }
    }

    drm_free(&after);
}

/* the rooms beside one whose pictures move */
static const struct { int room, beside; } shown[] =
{
    { CITY9, 1 << CITY8 | 1 << CITY10 | 1 << UNDRCT25 }, { UNDRCT3, 1 << UNDRCT20 | 1 << UNDRCT26 }, { UNDRCT5, 1 << UNDRCT8 | 1 << UNDRCT21 },
    { UNDRCT9, 1 << UNDRCT8 }, { UNDRCT11, 1 << UNDRCT10 | 1 << UNDRCT12 }, { UNDRCT12, 1 << UNDRCT11 }, { UNDRCT15, 1 << UNDRCT1 | 1 << UNDRCT16 }
};

/* a picture that only one room has gets its new place in the blocks of all rooms beside it */
static void check_tables(void)
{
    int i, k;

    scenario = "the rooms that show a picture";
    CHECK(COUNT(copies) == 18);     /* pictures_of has its rooms from this table, so it does not see a lost row */

    for (i = 0; i < COUNT(shown); i++)
    {
        for (k = 0; k < COUNT(moves); k++)
        {
            CHECK((moves[k].of != 1 << shown[i].room) || (moves[k].rooms == (1 << shown[i].room | shown[i].beside)));
        }
    }
}

static void check_pictures(void)
{
    Picture picture[PICTURES];
    int room, i;

    CHECK((added == 45) && (built[UNDRCT23][0].data == NULL) && (built[UNDRCT23][1].data == NULL));     /* the warp gate's room keeps its files */

    for (room = 0; room < UNDERCITY_FILES; room++)
    {
        scenario = unit[room];
        CHECK(first_clash(moves, COUNT(moves), copies, COUNT(copies), room) < 0);

        for (i = pictures_of(room, picture) - 1; i >= 0; i--)
        {
            check_picture(room, i, &picture[i]);
        }
    }
}

/* --- refusals: no file, and the reason --- */

static void check_refusal(const char *why)
{
    char report[128];

    CHECK((build(report, sizeof(report)) == 0) && (added == 0));
    CHECK(strcmp(report, why) == 0);
}

static void check_missing(void)
{
    char why[64], read[UNDERCITY_FILES][2];
    int i;

    scenario = "a missing file";
    memcpy(read, asked, sizeof(read));

    for (i = 0; i < UNDERCITY_FILES * 2; i++)
    {
        if (!read[i / 2][i % 2])
        {
            continue;
        }

        make_rooms();
        missing = i;
        snprintf(why, sizeof(why), "%s is missing or not as expected", unit[i / 2]);
        check_refusal(why);
    }
}

/* --- what each refusal spoils: `at` is an index, a field or a word --- */

static void end_early(int room, int at) { (void)at; cut = room; }

/* where a list of a room's terrain begins */
static long list_of(int room, long field)
{
    Drm *d = &rooms[room];

    return g32(d, g32(d, 0) + terrain_at(shape[room].layout, field));
}

/* signal or portal `at` of a room has another number, its vertex another x, its picture another table */
static void other_signal(int room, int at) { p32(&rooms[room], list_of(room, T_SIGNALS) + at * 40 + 4, 24); }
static void other_portal(int room, int at) { p32(&rooms[room], list_of(room, T_PORTALS) + 4 + at * PORTAL_SIZE + 0x10, 9); }
static void other_vertex(int room, int at) { p16(&rooms[room], list_of(room, T_VERTICES) + at * VERTEX_SIZE, 0); }
static void other_clut(int room, int at) { rooms[room].body[list_of(room, T_TEXSTART) + at * entry_size(shape[room].layout) + 2] ^= 1; }

static long event_at(int room, int at)
{
    Drm *d = &rooms[room];

    return g32(d, g32(d, offsetof(Level, PuzzleInstances)) + 4 + at * 4);
}

/* event `at` has another number, or its first object another UniqueID or unit */
static void other_event(int room, int at) { p16(&rooms[room], event_at(room, at), 5); }
static void other_object(int room, int at) { p32(&rooms[room], g32(&rooms[room], g32(&rooms[room], event_at(room, at) + E_OBJECTS)) + O_ID, 5); }
static void other_unit(int room, int at) { p32(&rooms[room], g32(&rooms[room], g32(&rooms[room], event_at(room, at) + E_OBJECTS)) + O_UNIT, 5); }
static void other_intro(int room, int at) { p32(&rooms[room], list_of(room, offsetof(Terrain, introList)) + at * INTRO_SIZE + 0x10, 5); }

/* the signals' faces are not the last of the list */
static void other_leaf(int room, int at)
{
    Drm *d = &rooms[room];
    long leaf = g32(d, list_of(room, T_TREES) + at * TREE_SIZE);

    p16(d, leaf + 0xC, g16(d, leaf + 0xC) - 1);
}

static void no_intros(int room, int at)
{
    int i;

    for (i = 0; i < rooms[room].count; i++)
    {
        if (rooms[room].relocs[i] == g32(&rooms[room], 0) + at)
        {
            memmove(&rooms[room].relocs[i], &rooms[room].relocs[i + 1], (size_t)(--rooms[room].count - i) * sizeof(long));
        }
    }

    p32(&rooms[room], g32(&rooms[room], 0) + at, 0);
    p32(&rooms[room], g32(&rooms[room], 0) + at - 4, 0);
}

/* the word `old` of a scene is another one */
static void other_word(int room, int scene, const short *w, int n, int old)
{
    int i;

    for (i = 0; (i < n) && (w[i] != old); i++)
    {
    }

    CHECK(i < n);
    p16(&rooms[room], g32(&rooms[room], scene_code[scene] + 4) + i * 2, 300);
}

static void other_voice(int room, int at) { other_word(room, 0, view, COUNT(view), at); }
static void other_pose(int room, int at) { other_word(room, 1, speech, COUNT(speech), at); }

int main(void)
{
    static const struct { const char *name; void (*spoil)(int room, int at); int room, at; const char *why; } refusals[] =
    {
        { "a block of city10 that ends early", end_early, CITY10, 0, "city10 is missing or not as expected" },
        { "a block of city9 that ends early", end_early, CITY9, 0, "city9 is missing or not as expected" },
        { "another picture in city9", other_clut, CITY9, 0, "the textures are not as expected" },
        { "another picture in city12", other_clut, CITY12, 0, "the textures are not as expected" },
        { "another picture in city16", other_clut, CITY16, 0, "the textures are not as expected" },
        { "another picture in undrct12", other_clut, UNDRCT12, 2, "the textures are not as expected" },
        { "another switch in event 6 of undrct17", other_object, UNDRCT17, 1, "the switches or the water's events are not as expected" },
        { "another switch in event 7 of undrct17", other_object, UNDRCT17, 0, "the switches or the water's events are not as expected" },
        { "another unit in event 7 of undrct1", other_unit, UNDRCT1, 1, "the switches or the water's events are not as expected" },
        { "another unit in event 7 of undrct22", other_unit, UNDRCT22, 1, "the switches or the water's events are not as expected" },
        { "a switch that undrct17 lacks", other_intro, UNDRCT17, 1, "the switches or the water's events are not as expected" },
        { "another doorway 1 in city10", other_portal, CITY10, 0, "the cellar's doorways are not as expected" },
        { "another doorway 2 in city10", other_portal, CITY10, 1, "the cellar's doorways are not as expected" },
        { "another doorway 3 in city10", other_portal, CITY10, 2, "the cellar's doorways are not as expected" },
        { "another doorway in undrct25", other_signal, UNDRCT25, 1, "the doorways are not as expected" },
        { "the arch at another place", other_vertex, CITY9, 5, "the doorways are not as expected" },
        { "the cistern's mouth at another place", other_vertex, CITY11, 5, "the pipe's mouths are not as expected" },
        { "another wall in undrct1", other_vertex, UNDRCT1, DOORS * 4 + 6, "the pipe's mouths are not as expected" },     /* six faces have it */
        { "another leaf in undrct1", other_leaf, UNDRCT1, 1, "the pipe's mouths are not as expected" },
        { "another event in undrct24", other_event, UNDRCT24, 0, "the camera's rooms are not as expected" },
        { "another event in undrct25", other_event, UNDRCT25, 0, "the camera's rooms are not as expected" },
        { "another doorway in undrct24", other_signal, UNDRCT24, 1, "the camera's rooms are not as expected" },
        { "another roof in city16", other_vertex, CITY16, DOORS * 4 + FLOOR + 1, "the pipe's roof is not as expected" },
        { "another portal 1 in city12", other_portal, CITY12, 0, "the pipe's portals are not as expected" },
        { "another portal 98 in city12", other_portal, CITY12, 1, "the pipe's portals are not as expected" },
        { "another portal 97 in city16", other_portal, CITY16, 0, "the pipe's portals are not as expected" },
        { "another trigger 3 in undrct15", other_signal, UNDRCT15, 0, "undrct15's doorway to undrct1 is not as expected" },
        { "another portal 4 in undrct15", other_portal, UNDRCT15, 1, "undrct15's doorway to undrct1 is not as expected" },
        { "another place of the elbow", other_vertex, CITY12, DOORS * 4 + FLOOR + 1, "the pipe's ends are not as expected" },
        { "another trigger 1 in city12", other_signal, CITY12, 0, "the pipe's doorways are not as expected" },
        { "another trigger 98 in city12", other_signal, CITY12, 1, "the pipe's doorways are not as expected" },
        { "another trigger 97 in city16", other_signal, CITY16, 0, "the pipe's doorways are not as expected" },
        { "another trigger 2 in city16", other_signal, CITY16, 1, "the pipe's mouths are not as expected" },
        { "another portal 2 in city16", other_portal, CITY16, 1, "the pipe's mouths are not as expected" },
        { "another voice", other_voice, CITY9, 299, "the scenes of April's city9 are not as expected" },
        { "another pose", other_pose, CITY9, 7, "the scenes of April's city9 are not as expected" },
        { "no event -2", other_event, CITY9, 1, "the scenes of April's city9 are not as expected" },
        { "the disc's city9 without a flag", other_intro, DISC_CITY9, 12, "the disc's city9 is not as expected" },
        { "the disc's city9 without its event", other_event, DISC_CITY9, 0, "the disc's city9 is not as expected" },
        { "no intros in city9", no_intros, CITY9, 0xC, "a prototype's room has no objects" },
        { "no intros in city12", no_intros, CITY12, 0xC, "a prototype's room has no objects" },
        { "no intros in city16", no_intros, CITY16, 0xC, "a prototype's room has no objects" }
    };
    char report[128];
    int i;

    scenario = "the report";
    make_rooms();
    CHECK((build(report, sizeof(report)) == 1) && (strcmp(report, "through the cistern and the pipe, and out by April's city9") == 0));
    gameTrackerX.gameData.asmData.MorphTime = 1000;
    check_doorways();
    check_pipe_rooms();
    check_roof();
    check_ends();
    check_light(CITY12, 0, 109, 125, 129, 22510);       /* at the cistern's rim */
    check_light(CITY16, 4, 56, 55, 53, 12274);              /* at undrct1's */
    check_light(CITY16, 0, 93, 105, 107, 19438);            /* a third of the way */
    check_light(CITY16, DOORS * 4 + FLOOR, 103, 106, 73, 13728);        /* the bright spot */
    check_wall();
    check_scenes(load_built(CITY9));
    check_exit("out of undrct25 to city9", UNDRCT25, 22, CITY9, 0);
    check_exit("out of undrct24", UNDRCT24, 10, UNDRCT1, 0);        /* in place of undrct17, which gives the camera back one time only */
    check_exit("from undrct25 to undrct24", UNDRCT25, 21, UNDRCT24, 1);
    check_pipe_cameras();
    check_tables();
    check_pictures();
    check_switches();
    check_lower_water();
    check_moving_water();
    check_moves();
    check_new_game();
    check_save();
    check_citizens();
    check_saved_objects();
    check_missing();

    for (i = 0; i < COUNT(refusals); i++)
    {
        scenario = refusals[i].name;
        make_rooms();
        refusals[i].spoil(refusals[i].room, refusals[i].at);
        check_refusal(refusals[i].why);
    }

    puts("undercity: ok");

    return 0;
}
