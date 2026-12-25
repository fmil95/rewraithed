/*
 * -uncut: the Stone Forge in Dumah's area. The February 16 prototype had it in
 * nightb7, a room of its own beside nightb5. The disc has a hall there, nightb10.
 * This file puts the forge's altar into that hall:
 *
 *  - The altar stands at the far end of the hall, in front of the energy recharger. It
 *    is a round step with a raised stone and a column of light. A wall was behind it,
 *    so its back is a copy of its front. The column goes up to the hall's ceiling.
 *  - The hall's floor ends at the step.
 *  - The scene starts as the other forges' do (fit_forge_scene). It gives the Stone
 *    Reaver (uncut_content.c).
 *  - The forge's source of the element (mstone) is there too (uncut_reaver.c).
 *
 * Called from uncut_oracle_route.c, which has the pictures.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "uncut_routes.h"
#include "uncut_script.h"

#define FIRST_ID        6670    /* UniqueIDs: nobody can kill these objects */
#define ABILITY         14      /* the Stone Reaver's */
#define PASS_THROUGH    0x2000  /* TextureFT3.attr: only the light's faces have it here */

/* nightb7's floor is at 0. Its place in the hall: the altar's middle is on the hall's axis. */
#define FLOOR           -2240
#define CEILING         2240
static const int altar_shift[3] = { 240, 225, FLOOR };
static const int back_shift[3] = { 6598, -225, FLOOR };     /* after half a turn, the back meets the front corner on corner */

/* --- the shape --- */

static const short step_low[3] = { 2280, -1095, -10 }, step_high[3] = { 3205, 645, 170 };
static const short stone_low[3] = { 3178, -960, 155 }, stone_high[3] = { 3895, 510, 355 };
static const short top_low[3] = { 2280, -1095, 161 }, top_high[3] = { 3205, 645, 161 };

/* TFace.sortPush: the game draws a face behind all that is nearer than its farthest
 * corner. Each step moves that by 16. The hall's arch is nearer to the light than
 * nightb7's walls were, and would hide parts of it. */
#define LIGHT_PUSH      -40

enum { STEP = 1, TREAD = 2, STONE = 4, LIGHT = 8 };

static int is_light(Drm *d, long face)
{
    return (g16(d, face + 10) != -1) && (g16(d, ptr(d, T(d) + T_TEXSTART) + (g16(d, face + 10) & 0xFFFF) + 10) & PASS_THROUGH);
}

/* only the parts `keep` stay in the room */
static void keep_altar(Drm *d, int keep)
{
    long tree = find_tree(d, 0), leaf = ptr(d, tree + 4), end = ptr(d, tree + 8);
    int i;

    for (; (leaf < end) && !d->bad; leaf += LEAF_SIZE)
    {
        for (i = g16(d, leaf + 0xC) - 1; (i >= 0) && !d->bad; i--)
        {
            long face = ptr(d, leaf + 8) + i * FACE_SIZE;
            int part = is_light(d, face) ? LIGHT : face_in_box(d, face, top_low, top_high) ? TREAD : face_in_box(d, face, step_low, step_high) ? STEP :
                       face_in_box(d, face, stone_low, stone_high) ? STONE : 0;

            if (part & keep)
            {
                d->body[face + 7] = (unsigned char)((part == LIGHT) ? LIGHT_PUSH : 0);
            }
            else
            {
                drop_face(d, leaf, i);
            }
        }
    }
}

/* The outer edge and the light's foot go under the floor, so no gap shows. The light's top goes to the ceiling. */
static void fit_height(Drm *d)
{
    long v = ptr(d, T(d) + T_VERTICES) + 4, i;

    for (i = 0; (i < g32(d, T(d) + T_NUMVERTICES)) && !d->bad; i++, v += VERTEX_SIZE)
    {
        if (g16(d, v) < 75)
        {
            p16(d, v, -10);
        }
        else if (g16(d, v) > 2600)
        {
            p16(d, v, CEILING - FLOOR);
        }
    }
}

/* The game cuts a triangle that goes past the camera. One from the floor to the hall's
 * ceiling is too long for that, and leaves bright splinters. So the light is in parts, one
 * above the other. Each part gets its share of the shape, the picture and the light. */
#define LIGHT_PARTS     3

static int between(int low, int high, int share)
{
    return low + (high - low) * share / LIGHT_PARTS;
}

/* The corner that is at `low` or at `high` of the whole light goes between the two */
static void put_between(Drm *d, long corner, Drm *whole, long low, long high, int share)
{
    long vertices = ptr(d, T(d) + T_VERTICES);
    int from[6], to[6], k;

    get_light(whole, low, from);
    get_light(whole, high, to);

    for (k = 0; k < 6; k++)
    {
        from[k] = between(from[k], to[k], share);
    }

    put_light(d, corner, from);

    for (k = 0; k < 6; k += 2)
    {
        p16(d, vertices + corner * VERTEX_SIZE + k, between(g16(whole, vertices + low * VERTEX_SIZE + k), g16(whole, vertices + high * VERTEX_SIZE + k), share));
    }
}

/* the light in `d` becomes part `part` of the one in `whole` */
static void cut_light(Drm *d, Drm *whole, int part)
{
    long face = ptr(d, T(d) + T_FACES), vertices = ptr(d, T(d) + T_VERTICES), i;
    int k, n;

    for (i = 0; (i < g32(d, T(d) + T_NUMFACES)) && !d->bad; i++, face += FACE_SIZE)
    {
        long entry = ptr(d, T(d) + T_TEXSTART) + (g16(d, face + 10) & 0xFFFF);

        for (k = 0; (k < 9) && is_light(d, face); k++)
        {
            long low = g16(d, face + k / 3 * 2) & 0xFFFF, high = g16(d, face + k % 3 * 2) & 0xFFFF;
            const unsigned char *foot = whole->body + entry + k / 3 * 4, *top = whole->body + entry + k % 3 * 4;

            if ((g16(whole, vertices + low * VERTEX_SIZE + 4) > 2600) || (g16(whole, vertices + high * VERTEX_SIZE + 4) <= 2600))
            {
                continue;
            }

            for (n = 0; n < 2; n++)
            {
                d->body[entry + ((n == 0) ? k / 3 : k % 3) * 4 + 1] = (unsigned char)between(foot[1], top[1], part + n);

                if (foot[0] == top[0])       /* an upright edge */
                {
                    put_between(d, (n == 0) ? low : high, whole, low, high, part + n);
                }
            }
        }
    }
}

/* --- the hall's floor --- */

/* The step's outline, a little inside it: anticlockwise from above */
#define SIDES           6
static const short outline[SIDES][2] = { { 2540, -690 }, { 3419, -854 }, { 4298, -690 }, { 4298, 690 }, { 3419, 854 }, { 2540, 690 } };

#define MOST_CORNERS    (3 + SIDES)     /* each cut adds one at most */

/* a part of a floor tile: how much of each corner of the tile is in each of its own */
typedef struct
{
    double of[MOST_CORNERS][3];
    int corners;
} Tile;

/* over 0 when corner `k` is inside the line through side `side`: its distance, times the side's length */
static double inside(const Tile *p, int k, const int tile[3][3], int side)
{
    const short *a = outline[side], *b = outline[(side + 1) % SIDES];
    double x = 0, y = 0;
    int i;

    for (i = 0; i < 3; i++)
    {
        x += p->of[k][i] * tile[i][0];
        y += p->of[k][i] * tile[i][1];
    }

    return (b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0]);
}

/* the part of `p` on one side of the line: inside for a `sign` of 1, outside for -1 */
static Tile cut_piece(const Tile *p, const int tile[3][3], int side, int sign)
{
    Tile out = { { { 0 } }, 0 };
    int k, i;

    for (k = 0; k < p->corners; k++)
    {
        int next = (k + 1) % p->corners;
        double here = inside(p, k, tile, side) * sign, there = inside(p, next, tile, side) * sign;

        if ((here >= 0) && (out.corners < MOST_CORNERS))
        {
            memcpy(out.of[out.corners++], p->of[k], sizeof(out.of[0]));
        }

        if (((here > 0) != (there > 0)) && (here != 0) && (there != 0) && (out.corners < MOST_CORNERS))
        {
            for (i = 0; i < 3; i++)
            {
                out.of[out.corners][i] = p->of[k][i] + (p->of[next][i] - p->of[k][i]) * here / (here - there);
            }

            out.corners++;
        }
    }

    return out;
}

/* the lists of `scratch`, a room that nobody needs any more, which get the pieces */
typedef struct
{
    Drm *d;
    long vertices, faces;
} Floor;

static int weigh(const double of[3], int a, int b, int c)
{
    return (int)rint(of[0] * a + of[1] * b + of[2] * c);
}

/* The piece of the hall's face `face` joins the lists, as a fan of triangles: 1, or 0 for no room or no picture */
static int add_piece(Floor *f, Drm *hall, long face, const int tile[3][3], const Tile *p)
{
    Drm *d = f->d;
    long from = ptr(hall, T(hall) + T_TEXSTART) + (g16(hall, face + 10) & 0xFFFF);
    const unsigned char *entry = hall->body + from;
    int light[3][6], k, i, n;

    if ((f->vertices + p->corners > g32(d, T(d) + T_NUMVERTICES)) || (f->faces + p->corners > g32(d, T(d) + T_NUMFACES)) ||
        ((f->faces + p->corners) * ENTRY_SIZE > ptr(d, T(d) + T_TEXEND) - ptr(d, T(d) + T_TEXSTART)) ||
        (g16(hall, face + 10) == -1) || (from + ENTRY_SIZE > ptr(hall, T(hall) + T_TEXEND)))
    {
        return 0;
    }

    for (k = 0; k < 3; k++)
    {
        get_light(hall, g16(hall, face + k * 2) & 0xFFFF, light[k]);
    }

    for (k = 0; k < p->corners; k++)
    {
        long at = ptr(d, T(d) + T_VERTICES) + (f->vertices + k) * VERTEX_SIZE;
        int own[6];

        /* the byte after the colour tells how it is drawn */
        memcpy(d->body + at, hall->body + ptr(hall, T(hall) + T_VERTICES) + (g16(hall, face) & 0xFFFF) * VERTEX_SIZE, VERTEX_SIZE);

        for (i = 0; i < 3; i++)
        {
            p16(d, at + i * 2, weigh(p->of[k], tile[0][i], tile[1][i], tile[2][i]) - altar_shift[i]);
        }

        for (i = 0; i < 6; i++)
        {
            own[i] = weigh(p->of[k], light[0][i], light[1][i], light[2][i]);
        }

        put_light(d, f->vertices + k, own);
    }

    for (n = 2; n < p->corners; n++, f->faces++)
    {
        const int corner[3] = { 0, n - 1, n };
        long at = ptr(d, T(d) + T_FACES) + f->faces * FACE_SIZE;
        unsigned char *own = d->body + ptr(d, T(d) + T_TEXSTART) + f->faces * ENTRY_SIZE;

        memcpy(own, entry, ENTRY_SIZE);

        for (k = 0; k < 3; k++)
        {
            p16(d, at + k * 2, (int)(f->vertices + corner[k]));

            for (i = 0; i < 2; i++)
            {
                own[k * 4 + i] = (unsigned char)weigh(p->of[corner[k]], entry[i], entry[4 + i], entry[8 + i]);
            }
        }

        p16(d, at + 6, g16(hall, face + 6));
        p16(d, at + 10, (int)(f->faces * ENTRY_SIZE));
    }

    f->vertices += p->corners;

    return !d->bad;
}

/* The floor ends at the step. Else it shows through the step, and a monster walks on
 * inside it. The game does not look for new ground while a monster is over the same
 * tile (PhysicsCheckGravity). The tiles that the outline cuts are in pieces after that.
 * 1, or 0 for a floor that is not as expected. */
static int cut_floor(Drm *d, Drm *scratch)
{
    static const short all[3] = { 0 }, low[3] = { -0x8000, -0x8000, FLOOR - 5 }, high[3] = { 0x7FFF, 0x7FFF, FLOOR + 5 };
    static const int box[6] = { 0 };
    long tree = find_tree(d, 0), leaf = ptr(d, tree + 4), end = ptr(d, tree + 8);
    Floor f = { scratch, 0, 0 };
    int i, k, side, room = 1;

    for (; (leaf < end) && !d->bad; leaf += LEAF_SIZE)
    {
        for (i = g16(d, leaf + 0xC) - 1; (i >= 0) && !d->bad && room; i--)
        {
            long face = ptr(d, leaf + 8) + i * FACE_SIZE;
            Tile in = { { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } }, 3 };
            Floor before = f;
            int tile[3][3];

            if (!face_in_box(d, face, low, high))
            {
                continue;
            }

            for (k = 0; k < 3; k++)
            {
                face_corner(d, face, k, tile[k]);
            }

            for (side = 0; (side < SIDES) && room; side++)
            {
                Tile out = cut_piece(&in, tile, side, -1);

                in = cut_piece(&in, tile, side, 1);
                room = (out.corners < 3) || add_piece(&f, d, face, tile, &out);
            }

            if (in.corners < 3)     /* the step does not touch it */
            {
                f = before;
            }
            else
            {
                drop_face(d, leaf, i);
            }
        }
    }

    if (!room)
    {
        return 0;
    }

    put_tree(scratch, (find_tree(scratch, 0) - ptr(scratch, T(scratch) + T_TREES)) / TREE_SIZE, 0, (int)f.faces, box, 0, 0);

    return take_group(d, scratch, 0, all, all, altar_shift);
}

static int add_altar(Drm *d, Drm *altar, Drm *back)
{
    static const short all[3] = { 0 };
    Drm whole = *altar;
    int part, done;

    keep_altar(altar, STEP | TREAD | STONE | LIGHT);
    fit_height(altar);
    keep_altar(back, STEP);     /* the raised stone has the tread of the back */
    fit_height(back);
    done = (turn_room(back) == NULL) && (turn_room(back) == NULL) && take_group(d, back, 0, all, all, back_shift) && (ptr(altar, T(altar) + T_MORPHCOLOR) != 0);
    whole.body = (unsigned char *)malloc((size_t)altar->size);

    if ((whole.body == NULL) || altar->bad)
    {
        free(whole.body);

        return 0;
    }

    memcpy(whole.body, altar->body, (size_t)altar->size);

    for (part = 0; (part < LIGHT_PARTS) && done; part++)
    {
        cut_light(altar, &whole, part);
        done = !whole.bad && take_group(d, altar, 0, all, all, altar_shift);
        keep_altar(altar, LIGHT);
    }

    free(whole.body);

    return done && cut_floor(d, altar);
}

/* --- the scene --- */

#define MARKER          9       /* the hall has 1 to 8 */

static int add_scene_objects(Drm *d, Drm *altar)
{
    static const ObjectCopy object[] =
    {
        { "marker", 1, MARKER, FIRST_ID }, { "campath", 1, 0, FIRST_ID + 1 }, { "campath", 2, 0, FIRST_ID + 2 }, { "hostfor", 0, 0, FIRST_ID + 3 },
        { "mstone", 0, 0, FIRST_ID + 4 }
    };
    long target = ptr(altar, find_intro(altar, "campath", 2) + 0x38);

    if (target == 0)
    {
        return 0;
    }

    /* the camera looks at one place, but its path also has sizes, which copy_intro does not take */
    p32(altar, target + 8, 0);

    if (!copy_objects(d, altar, object, COUNT(object), altar_shift))
    {
        return 0;
    }

    add_object_name(d, "hostfor");
    add_object_name(d, "mstone");

    return !d->bad;
}

/* a new event with the scene's objects. `index` gets their numbers. */
static long add_forge_event(Drm *d, int number, const Part *part, int parts, int *index)
{
    long ev = add_event(d, number);
    int i;

    for (i = 0; i < parts; i++)
    {
        index[i] = event_object(d, ev, part[i].type, (part[i].name == NULL) ? part[i].num : 0, g32(d, L_UNIT_ID),
                                (part[i].name == NULL) ? 0 : FIRST_ID + i);
    }

    return ev;
}

/* Event 1 waits for him at the forge, and event -1 is the scene, which has no condition */
static int add_scenes(Drm *d, Drm *altar)
{
    static const Part part[] =
    {
        { EVENT_ID_INSTANCE, "marker", 1, 0 }, { EVENT_ID_INSTANCE, "campath", 1, 1 }, { EVENT_ID_INSTANCE, "campath", 2, 2 },
        { EVENT_ID_INSTANCE, "hostfor", 0, 3 }, { EVENT_ID_EVENT, NULL, 1, 4 }, { EVENT_ID_EVENT, NULL, -1, 5 }
    };
    int index[COUNT(part)], n = 0, added;
    long ev;
    short *w;

    if (ptr(d, L_EVENTS) != 0)
    {
        return 0;
    }

    ev = add_forge_event(d, -1, part, COUNT(part), index);
    w = disc_words(altar, -1, E_ACTIONS, 0, part, COUNT(part), index, &n);
    added = add_scene(d, ev, NULL, 0, w, n);
    free(w);
    ev = add_forge_event(d, 1, part, COUNT(part), index);

    return added && add_disc_scene(d, ev, altar, 1, 0, part, COUNT(part), index, NULL, 0) && fit_forge_scene(d, ABILITY);
}

int stone_forge(Drm *d, Drm *altar, Drm *back)
{
    return add_scene_objects(d, altar) && add_scenes(d, altar) && add_altar(d, altar, back);
}
