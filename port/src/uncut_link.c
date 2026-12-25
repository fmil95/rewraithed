/*
 * -uncut: a way between two rooms that their data no longer has. The doorways
 * get their stream portals and signals. Both rooms show the right textures
 * through them.
 *
 * The game draws a room only inside its doorway, and only beside the room that
 * Raziel is in. A part that is seen from elsewhere also goes into the other room.
 *
 * Video memory holds the textures of one room (the .crm of the room that
 * Raziel is in). The rooms next to it are drawn from the same block, so it
 * must have their images where their texture entries look. Rooms that were
 * not converted as neighbours (lost_levels.c) do not have this.
 *
 * Called from the level builders (uncut_*.c), which change copies of the rooms at
 * start-up.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lost_levels.h"
#include "uncut_link.h"
#include "uncut_script.h"

#define L_MUSIC         0xF4    /* Level.dynamicMusicName */

static int normal_index(Drm *d, const double n[3]);
static void set_normal(Drm *d, long index);
static void fit_bounds(Drm *d, long leaf);

/* --- doorways --- */

long signal_face(Drm *d, int num)
{
    long faces = ptr(d, T(d) + T_FACES), signals = ptr(d, T(d) + T_SIGNALS), i;

    for (i = 0; (i < g32(d, T(d) + T_NUMFACES) - 1) && !d->bad; i++)
    {
        long f = faces + i * FACE_SIZE;
        long off = g16(d, f + 10) & 0xFFFF;

        if ((g16(d, f + 6) & 0xC0) && (off != 0xFFFF) && (g16(d, signals + off + 4) == num))
        {
            return f;
        }
    }

    return 0;
}

int add_signal(Drm *d, int num, int stream)
{
    long end = ptr(d, 0xD4);

    if (end == 0)
    {
        d->bad = 1;         /* a room with no signal list */
        return 0;
    }

    insert(d, end, stream ? 40 : 12);
    p16(d, end + 4, num);

    if (stream)
    {
        p32(d, end, 1);
        p32(d, end + 8, SIGNAL_STREAM);
        p32(d, end + 12, num);
    }

    p32(d, end + (stream ? 36 : 8), SIGNAL_END);

    return (int)(end - ptr(d, T(d) + T_SIGNALS));
}

/* the portal of doorway `num`, or 0 */
static long find_portal(Drm *d, int num)
{
    long units = ptr(d, T(d) + T_PORTALS), i;

    for (i = 0; (i < g32(d, units)) && !d->bad; i++)
    {
        if (g32(d, units + 4 + i * PORTAL_SIZE + 0x10) == num)
        {
            return units + 4 + i * PORTAL_SIZE;
        }
    }

    return 0;
}

/* the portal gets the number and the shape of the trigger `num` */
static void shape_portal(Drm *d, long portal, int num)
{
    long face = signal_face(d, num), vertices = ptr(d, T(d) + T_VERTICES);
    int low[3] = { 0x7FFF, 0x7FFF, 0x7FFF }, high[3] = { -0x8000, -0x8000, -0x8000 }, i, k;

    p32(d, portal + 0x10, num);

    /* the two triangles at 0x2C and 0x44, three corners of 8 bytes each */
    for (i = 0; i < 6; i++)
    {
        long v = vertices + (g16(d, face + (i / 3) * FACE_SIZE + (i % 3) * 2) & 0xFFFF) * VERTEX_SIZE;

        for (k = 0; k < 3; k++)
        {
            int c = g16(d, v + k * 2);

            p16(d, portal + 0x2C + i * 8 + k * 2, c);
            low[k] = (c < low[k]) ? c : low[k];
            high[k] = (c > high[k]) ? c : high[k];
        }
    }

    for (k = 0; k < 3; k++)
    {
        p16(d, portal + 0x18 + k * 2, low[k]);
        p16(d, portal + 0x20 + k * 2, high[k]);
    }
}

/* a new portal with the shape of the trigger's two faces */
static long add_portal(Drm *d, int num)
{
    long units = ptr(d, T(d) + T_PORTALS), count = g32(d, units), portal = units + 4 + count * PORTAL_SIZE;

    insert(d, portal, PORTAL_SIZE);
    p32(d, units, count + 1);
    shape_portal(d, portal, num);

    return portal;
}

int link_doorway(Drm *d, int num, const char *target, int there)
{
    long face = signal_face(d, num), portal, signal;
    char name[16];
    int off;

    if ((ptr(d, T(d) + T_PORTALS) == 0) || (face == 0) || (g16(d, face + 10) != g16(d, face + FACE_SIZE + 10)))
    {
        return 0;
    }

    snprintf(name, sizeof(name), "%s,%d", target, there);

    if ((portal = find_portal(d, num)) == 0)
    {
        portal = add_portal(d, num);
    }

    set_name16(d, portal, name);
    p32(d, portal + 0x14, hash_unit(target));
    face = signal_face(d, num);
    signal = ptr(d, T(d) + T_SIGNALS) + (g16(d, face + 10) & 0xFFFF);

    if (g32(d, signal + 8) != SIGNAL_STREAM)
    {
        off = add_signal(d, num, 1);
        face = signal_face(d, num);
        p16(d, face + 10, off);
        p16(d, face + FACE_SIZE + 10, off);
        signal = ptr(d, T(d) + T_SIGNALS) + off;
    }

    p32(d, signal + 16, hash_unit(target));
    set_name16(d, signal + 20, name);

    return !d->bad;
}

int close_doorway(Drm *d, int num)
{
    long units = ptr(d, T(d) + T_PORTALS), portal = find_portal(d, num), face, last;

    if ((portal == 0) || (signal_face(d, num) == 0))
    {
        return 0;
    }

    while (((face = signal_face(d, num)) != 0) && !d->bad)
    {
        p16(d, face + 10, -1);
        p16(d, face + FACE_SIZE + 10, -1);
    }

    last = units + 4 + (g32(d, units) - 1) * PORTAL_SIZE;
    memmove(d->body + portal, d->body + portal + PORTAL_SIZE, (size_t)(last - portal));
    memset(d->body + last, 0, PORTAL_SIZE);
    p32(d, units, g32(d, units) - 1);

    return !d->bad;
}

int number_trigger(Drm *d, const short corner[3], int num)
{
    long i;
    int k, off;

    for (i = 0; (i < g32(d, T(d) + T_NUMFACES) - 1) && !d->bad; i++)
    {
        long f = ptr(d, T(d) + T_FACES) + i * FACE_SIZE;

        for (k = 0; (k < 3) && (g16(d, f + 6) & 0xC0) && (g16(d, f + 10) == -1) && (g16(d, f + FACE_SIZE + 10) == -1); k++)
        {
            long v = ptr(d, T(d) + T_VERTICES) + (g16(d, f + k * 2) & 0xFFFF) * VERTEX_SIZE;

            if ((g16(d, v) == corner[0]) && (g16(d, v + 2) == corner[1]) && (g16(d, v + 4) == corner[2]))
            {
                off = add_signal(d, num, 1);
                f = ptr(d, T(d) + T_FACES) + i * FACE_SIZE;
                p16(d, f + 10, off);
                p16(d, f + FACE_SIZE + 10, off);

                return !d->bad;
            }
        }
    }

    return 0;
}

int add_trigger(Drm *d, const short corner[4][3], int num)
{
    long leaf = signal_leaf(d), nv = g32(d, T(d) + T_NUMVERTICES), nf = g32(d, T(d) + T_NUMFACES);
    int off, i, k;

    if ((leaf == 0) || (ptr(d, leaf + 8) + g16(d, leaf + 0xC) * FACE_SIZE != ptr(d, T(d) + T_FACES) + nf * FACE_SIZE))
    {
        return 0;
    }

    off = add_signal(d, num, 1);
    grow_terrain(d, 4, 2, 0);

    for (i = 0; i < 12; i++)
    {
        p16(d, ptr(d, T(d) + T_VERTICES) + (nv + i / 3) * VERTEX_SIZE + (i % 3) * 2, corner[i / 3][i % 3]);
    }

    for (i = 0; i < 2; i++)
    {
        long face = ptr(d, T(d) + T_FACES) + (nf + i) * FACE_SIZE;

        for (k = 0; k < 3; k++)
        {
            p16(d, face + k * 2, (int)nv + ((k == 0) ? 0 : k + i));
        }

        p16(d, face + 6, 0x44);
        p16(d, face + 10, off);
        set_normal(d, nf + i);
    }

    leaf = signal_leaf(d);
    p16(d, leaf + 0xC, g16(d, leaf + 0xC) + 2);
    fit_bounds(d, leaf);

    return !d->bad;
}

int turn_portal(Drm *d, int num)
{
    long portal = find_portal(d, num);
    unsigned char corner[8];
    int i;

    /* the first and the last corner of each triangle change places */
    for (i = 0; (i < 2) && (portal != 0); i++)
    {
        unsigned char *first = d->body + portal + 0x2C + i * 0x18;

        memcpy(corner, first, sizeof(corner));
        memcpy(first, first + 0x10, sizeof(corner));
        memcpy(first + 0x10, corner, sizeof(corner));
    }

    return portal != 0;
}

void face_corner(Drm *d, long face, int k, int at[3])
{
    long v = ptr(d, T(d) + T_VERTICES) + (g16(d, face + k * 2) & 0xFFFF) * VERTEX_SIZE;
    int i;

    for (i = 0; i < 3; i++)
    {
        at[i] = g16(d, v + i * 2);
    }
}

void turn_face(Drm *d, long face)
{
    long morph = ptr(d, T(d) + T_MORPHNORMALS);
    int corner = g16(d, face + 2);

    p16(d, face + 2, g16(d, face + 4));
    p16(d, face + 4, corner);
    p16(d, face + 8, -g16(d, face + 8));

    if (morph != 0)
    {
        morph += (face - ptr(d, T(d) + T_FACES)) / FACE_SIZE * 2;
        p16(d, morph, -g16(d, morph));
    }
}

int turn_doorway(Drm *d, int num)
{
    long face = signal_face(d, num), portal = find_portal(d, num);

    if ((face == 0) || (portal == 0))
    {
        return 0;
    }

    turn_face(d, face);
    turn_face(d, face + FACE_SIZE);
    shape_portal(d, portal, num);

    return !d->bad;
}

/* the direction that a face with these corners looks to, of any length */
static void face_normal(int at[3][3], double n[3])
{
    int k;

    for (k = 0; k < 3; k++)
    {
        int a = (k + 1) % 3, b = (k + 2) % 3;

        n[k] = (double)(at[1][a] - at[0][a]) * (at[2][b] - at[0][b]) - (double)(at[1][b] - at[0][b]) * (at[2][a] - at[0][a]);
    }
}

/* the face's normal, from its corners */
static void set_normal(Drm *d, long index)
{
    long face = ptr(d, T(d) + T_FACES) + index * FACE_SIZE;
    int at[3][3], k, normal;
    double n[3];

    for (k = 0; k < 3; k++)
    {
        face_corner(d, face, k, at[k]);
    }

    face_normal(at, n);
    normal = normal_index(d, n);
    p16(d, ptr(d, T(d) + T_FACES) + index * FACE_SIZE + 8, normal);

    if (ptr(d, T(d) + T_MORPHNORMALS) != 0)
    {
        p16(d, ptr(d, T(d) + T_MORPHNORMALS) + index * 2, normal);
    }
}

int fit_doorway(Drm *d, int num, int to, Drm *from, int there, const short shift[3])
{
    long face = signal_face(d, num), other = signal_face(from, there), portal = find_portal(d, num), leaf = signal_leaf(d);
    long nv = g32(d, T(d) + T_NUMVERTICES), index, signal;
    int at[3], i, k;

    if ((face == 0) || (other == 0) || (portal == 0) || (leaf == 0))
    {
        return 0;
    }

    index = (face - ptr(d, T(d) + T_FACES)) / FACE_SIZE;
    signal = ptr(d, T(d) + T_SIGNALS) + (g16(d, face + 10) & 0xFFFF);
    p16(d, signal + 4, to);

    if (g32(d, signal + 8) == SIGNAL_STREAM)
    {
        p32(d, signal + 12, to);
    }

    grow_terrain(d, 6, 0, 0);

    /* the trigger is seen from this side, so its corners go the other way round */
    for (i = 0; i < 6; i++)
    {
        face_corner(from, other + (i / 3) * FACE_SIZE, (3 - i % 3) % 3, at);
        p16(d, ptr(d, T(d) + T_FACES) + (index + i / 3) * FACE_SIZE + (i % 3) * 2, (int)nv + i);

        for (k = 0; k < 3; k++)
        {
            p16(d, ptr(d, T(d) + T_VERTICES) + (nv + i) * VERTEX_SIZE + k * 2, at[k] + shift[k]);
        }
    }

    set_normal(d, index);
    set_normal(d, index + 1);
    fit_bounds(d, signal_leaf(d));
    shape_portal(d, find_portal(d, num), to);

    return !d->bad;
}

/* 1 for a face that is drawn */
static int is_drawn(Drm *d, long face)
{
    return !(g16(d, face + 6) & 0xC0) && (g16(d, face + 10) != -1);
}

/* The corner of the first `faces` faces that is nearest to `at`: its vertex, or -1. `far` gets its distance. */
static long nearest_corner(Drm *d, long faces, const int at[3], double *far)
{
    long i, best = -1;

    *far = 1e9;

    for (i = 0; (i < faces * 3) && !d->bad; i++)
    {
        long face = ptr(d, T(d) + T_FACES) + (i / 3) * FACE_SIZE;
        int c[3];
        double r;

        if (!is_drawn(d, face))
        {
            continue;
        }

        face_corner(d, face, (int)(i % 3), c);
        r = sqrt((double)(c[0] - at[0]) * (c[0] - at[0]) + (double)(c[1] - at[1]) * (c[1] - at[1]) + (double)(c[2] - at[2]) * (c[2] - at[2]));

        if (r < *far)
        {
            *far = r;
            best = g16(d, face + (i % 3) * 2) & 0xFFFF;
        }
    }

    return best;
}

/* 1 for a place in the portal's box, or up to `reach` outside it */
static int near_portal(Drm *d, long portal, const int at[3], int reach)
{
    int k, near = (portal != 0);

    for (k = 0; k < 3; k++)
    {
        near = near && (at[k] >= g16(d, portal + 0x18 + k * 2) - reach) && (at[k] <= g16(d, portal + 0x20 + k * 2) + reach);
    }

    return near;
}

/* Corners of the room moved by at most `by`. Each sphere and box grows by
 * it, and each plane's sides reach that much further across the plane. */
static void loosen(Drm *d, int by)
{
    long t, off;
    int k;

    for (t = 0; (t < g32(d, T(d) + T_NUMTREES)) && !d->bad; t++)
    {
        long tree = ptr(d, T(d) + T_TREES) + t * TREE_SIZE, leaves = ptr(d, tree + 4), end = ptr(d, tree + 8);

        for (off = ptr(d, tree); (off < leaves) && !d->bad; off += NODE_SIZE)
        {
            p16(d, off + 6, g16(d, off + 6) + by);
            p16(d, off + 0x22, g16(d, off + 0x22) + by);

            for (k = 0; k < 4; k++)
            {
                p16(d, off + 0x24 + k * 2, g16(d, off + 0x24 + k * 2) + ((k & 1) ? -by : by));
            }
        }

        for (off = leaves; (off < end) && !d->bad; off += LEAF_SIZE)
        {
            p16(d, off + 6, g16(d, off + 6) + by);
            p16(d, off + 0x2E, g16(d, off + 0x2E) + by);

            for (k = 0; k < 12; k++)
            {
                p16(d, off + 0x10 + k * 2, g16(d, off + 0x10 + k * 2) + ((k % 6 < 3) ? -by : by));
            }
        }
    }
}

int fit_rim(Drm *d, int num, Drm *from, const short shift[3], int reach)
{
    long portal = find_portal(d, num), nf = g32(d, T(d) + T_NUMFACES), nv = g32(d, T(d) + T_NUMVERTICES), i;
    unsigned char *moved = (unsigned char *)calloc((size_t)nv + 1, 1);
    double by = 0;
    int k, c, moves = 0;

    for (i = 0; (i < nf * 3) && (portal != 0) && (moved != NULL) && !d->bad; i++)
    {
        long face = ptr(d, T(d) + T_FACES) + (i / 3) * FACE_SIZE, v = g16(d, face + (i % 3) * 2) & 0xFFFF, to;
        int at[3], on;
        double r;

        face_corner(d, face, (int)(i % 3), at);
        on = near_portal(d, portal, at, RIM_SLACK);

        for (k = 0; k < 3; k++)
        {
            at[k] -= shift[k];
        }

        if (!on || !is_drawn(d, face) || (v >= nv) || moved[v] || ((to = nearest_corner(from, g32(from, T(from) + T_NUMFACES), at, &r)) < 0) || (r > reach))
        {
            continue;
        }

        for (k = 0; k < 3; k++)
        {
            p16(d, ptr(d, T(d) + T_VERTICES) + v * VERTEX_SIZE + k * 2,
                g16(from, ptr(from, T(from) + T_VERTICES) + to * VERTEX_SIZE + k * 2) + shift[k]);
        }

        moved[v] = 1;
        moves++;
        by = (r > by) ? r : by;
    }

    for (i = 0; (i < nf) && (moves > 0) && !d->bad; i++)
    {
        long face = ptr(d, T(d) + T_FACES) + i * FACE_SIZE;

        for (k = 0, c = 0; k < 3; k++)
        {
            long v = g16(d, face + k * 2) & 0xFFFF;

            c |= (v < nv) && moved[v];
        }

        if (c && is_drawn(d, face))
        {
            set_normal(d, i);
        }
    }

    /* The list of the corners that move in the spectral realm has their places too */
    for (i = ptr(d, T(d) + T_MORPHDIFF); (i != 0) && (moves > 0) && (g16(d, i + 6) >= 0) && !d->bad; i += MORPH_SIZE)
    {
        long v = g16(d, i + 6);

        for (k = 0; (k < 3) && (v < nv) && moved[v]; k++)
        {
            p16(d, i + 8 + k * 2, g16(d, ptr(d, T(d) + T_VERTICES) + v * VERTEX_SIZE + k * 2));
        }
    }

    free(moved);
    loosen(d, (int)ceil(by));

    return (moves > 0) && !d->bad;
}

void hold_rim(Drm *d, int num, int reach)
{
    enum { HELD = 1, MOVES = 2 };
    long portal = find_portal(d, num), normals = ptr(d, T(d) + T_MORPHNORMALS), nv = g32(d, T(d) + T_NUMVERTICES), at, i;
    unsigned char *corner = (unsigned char *)calloc((size_t)nv + 1, 1);
    int k;

    d->bad |= (corner == NULL);

    for (at = ptr(d, T(d) + T_MORPHDIFF); (at != 0) && !d->bad && (g16(d, at + 6) >= 0); at += MORPH_SIZE)
    {
        const int place[3] = { g16(d, at + 8), g16(d, at + 10), g16(d, at + 12) };
        int held = near_portal(d, portal, place, reach);

        for (k = 0; (k < 3) && held; k++)
        {
            p16(d, at + k * 2, 0);
        }

        if (g16(d, at + 6) < nv)
        {
            corner[g16(d, at + 6)] = (unsigned char)(held ? HELD : MOVES);
        }
    }

    for (i = 0; (i < g32(d, T(d) + T_NUMFACES)) && (normals != 0) && !d->bad; i++)
    {
        long face = ptr(d, T(d) + T_FACES) + i * FACE_SIZE;
        int all = 0;

        for (k = 0; k < 3; k++)
        {
            long v = g16(d, face + k * 2) & 0xFFFF;

            all |= (v < nv) ? corner[v] : 0;
        }

        if (all == HELD)
        {
            p16(d, normals + i * 2, g16(d, face + 8));
        }
    }

    free(corner);
}

/* --- terrain --- */

void grow_terrain(Drm *d, int vertices, int faces, int trees)
{
    long nv = g32(d, T(d) + T_NUMVERTICES), nf = g32(d, T(d) + T_NUMFACES), nt = g32(d, T(d) + T_NUMTREES);

    insert(d, ptr(d, T(d) + T_VERTICES) + nv * VERTEX_SIZE, vertices * VERTEX_SIZE);
    insert(d, ptr(d, T(d) + T_FACES) + nf * FACE_SIZE, faces * FACE_SIZE);
    insert(d, ptr(d, T(d) + T_TREES) + nt * TREE_SIZE, trees * TREE_SIZE);

    if ((vertices > 0) && (ptr(d, T(d) + T_MORPHCOLOR) != 0))
    {
        move_to_end(d, T(d) + T_MORPHCOLOR, nv * 2, (nv + vertices) * 2);
    }

    if ((faces > 0) && (ptr(d, T(d) + T_MORPHNORMALS) != 0))
    {
        move_to_end(d, T(d) + T_MORPHNORMALS, nf * 2, (nf + faces) * 2);
    }

    p32(d, T(d) + T_NUMVERTICES, nv + vertices);
    p32(d, T(d) + T_NUMFACES, nf + faces);
    p32(d, T(d) + T_NUMTREES, nt + trees);
}

long find_tree(Drm *d, int id)
{
    long tree = ptr(d, T(d) + T_TREES), i;

    for (i = 0; (i < g32(d, T(d) + T_NUMTREES)) && !d->bad; i++, tree += TREE_SIZE)
    {
        if (g16(d, tree + 0x1A) == id)
        {
            return tree;
        }
    }

    return 0;
}

int face_in_box(Drm *d, long face, const short low[3], const short high[3])
{
    int k, i, at[3], in = 1;

    for (k = 0; k < 3; k++)
    {
        face_corner(d, face, k, at);

        for (i = 0; i < 3; i++)
        {
            in = in && (at[i] >= low[i]) && (at[i] <= high[i]);
        }
    }

    return in;
}

void drop_face(Drm *d, long leaf, int i)
{
    long faces = ptr(d, T(d) + T_FACES), morph = ptr(d, T(d) + T_MORPHNORMALS), n = g16(d, leaf + 0xC) - 1;
    long face = ptr(d, leaf + 8) + i * FACE_SIZE, last = ptr(d, leaf + 8) + n * FACE_SIZE;

    if ((i > n) || (last + FACE_SIZE > d->size))
    {
        d->bad = 1;
        return;
    }

    memcpy(d->body + face, d->body + last, FACE_SIZE);

    if (morph != 0)
    {
        p16(d, morph + (face - faces) / FACE_SIZE * 2, g16(d, morph + (last - faces) / FACE_SIZE * 2));
    }

    /* The free place shows no picture. The game looks for the water's surface in all
     * places of the list, also the free ones (STREAM_CalculateWaterLevel). */
    p16(d, last + 10, -1);
    p16(d, last + 6, 0);
    p16(d, leaf + 0xC, (int)n);
}

/* the faces of the first terrain group that are in the box leave it, or those that are not (`in` is 0) */
static int drop_side(Drm *d, const short low[3], const short high[3], int in)
{
    long tree = ptr(d, T(d) + T_TREES), leaf = ptr(d, tree + 4), end = ptr(d, tree + 8);
    int dropped = 0, i;

    for (; (leaf < end) && !d->bad; leaf += LEAF_SIZE)
    {
        for (i = g16(d, leaf + 0xC) - 1; (i >= 0) && !d->bad; i--)
        {
            if (face_in_box(d, ptr(d, leaf + 8) + i * FACE_SIZE, low, high) == in)
            {
                drop_face(d, leaf, i);
                dropped++;
            }
        }
    }

    return dropped;
}

int drop_faces(Drm *d, const short low[3], const short high[3])
{
    return drop_side(d, low, high, 1);
}

int list_corners(Drm *d, const short low[3], const short high[3], short (*corner)[3], int most)
{
    int corners = 0, at[3], n, k, order;
    long i;

    for (i = 0; (i < g32(d, T(d) + T_NUMFACES) * 3) && !d->bad; i++)
    {
        long face = ptr(d, T(d) + T_FACES) + i / 3 * FACE_SIZE;

        face_corner(d, face, (int)(i % 3), at);

        for (k = 0; (k < 3) && (at[k] >= low[k]) && (at[k] <= high[k]); k++)
        {
        }

        if ((k < 3) || !is_drawn(d, face))
        {
            continue;
        }

        /* from the end to its place: by z, then y, then x */
        for (n = corners, order = 1; n > 0; n--)
        {
            for (k = 2, order = 0; (k >= 0) && (order == 0); k--)
            {
                order = at[k] - corner[n - 1][k];
            }

            if (order >= 0)
            {
                break;
            }
        }

        if (order == 0)
        {
            continue;
        }

        if (corners == most)
        {
            return 0;
        }

        memmove(corner[n + 1], corner[n], (size_t)(corners++ - n) * sizeof(corner[0]));

        for (k = 0; k < 3; k++)
        {
            corner[n][k] = (short)at[k];
        }
    }

    return d->bad ? 0 : corners;
}

#define TWIN_FAR        2       /* a later room's corners are up to this much away */

static int same_corners(Drm *d, long face, Drm *other, long otherFace)
{
    int a[3], b[3], k, i, same = 1;

    for (k = 0; k < 3; k++)
    {
        face_corner(d, face, k, a);
        face_corner(other, otherFace, k, b);

        for (i = 0; i < 3; i++)
        {
            same = same && (abs(a[i] - b[i]) <= TWIN_FAR);
        }
    }

    return same;
}

/* the texture entry of a face that shows one of the pictures at their new places, or 0 */
static long picture_entry(Drm *d, long face, const ImageMove *picture, int pictures)
{
    long entry = ptr(d, T(d) + T_TEXSTART) + (g16(d, face + 10) & 0xFFFF);
    int i;
    Tex x;

    if (!is_drawn(d, face) || (entry + ENTRY_SIZE > d->size))
    {
        return 0;
    }

    read_tex(d->body + entry, &x);

    for (i = 0; i < pictures; i++)
    {
        if ((x.clutX == picture[i].toClutX) && (x.clutY == picture[i].toClutY))
        {
            return entry;
        }
    }

    return 0;
}

int take_pictures(Drm *d, Drm *from, const ImageMove *picture, int pictures, const short low[3], const short high[3])
{
    long faces = g32(d, T(d) + T_NUMFACES), others = g32(from, T(from) + T_NUMFACES), i, k;
    int made = 0;

    for (k = 0; (k < others) && !d->bad && !from->bad; k++)
    {
        long like = ptr(from, T(from) + T_FACES) + k * FACE_SIZE, entry = picture_entry(from, like, picture, pictures);

        for (i = 0; (i < faces) && (entry != 0) && !d->bad; i++)
        {
            long face = ptr(d, T(d) + T_FACES) + i * FACE_SIZE, end = ptr(d, T(d) + T_TEXEND);

            if (is_drawn(d, face) && face_in_box(d, face, low, high) && same_corners(d, face, from, like))
            {
                p16(d, face + 10, (int)(end - ptr(d, T(d) + T_TEXSTART)));
                insert(d, end, ENTRY_SIZE);

                if (d->bad || (end - ptr(d, T(d) + T_TEXSTART) + ENTRY_SIZE > 0xFFFF))
                {
                    return made;
                }

                memcpy(d->body + end, from->body + entry, ENTRY_SIZE);
                made++;
            }
        }
    }

    return made;
}

long signal_leaf(Drm *d)
{
    long tree = find_tree(d, -1), leaf = (tree != 0) ? ptr(d, tree) : 0;

    return ((leaf != 0) && (g16(d, leaf + 0xE) & 2)) ? leaf : 0;
}

void put_bounds(Drm *d, long leaf, const int box[6])
{
    int middle[3], r = 0, i, k;
    double square = 0;

    for (k = 0; k < 3; k++)
    {
        middle[k] = (box[k] + box[3 + k]) / 2;
        square += (double)(box[3 + k] - middle[k] + 1) * (box[3 + k] - middle[k] + 1);
    }

    while ((double)r * r < square)
    {
        r++;
    }

    for (i = 0; i < 2; i++)
    {
        for (k = 0; k < 6; k++)
        {
            p16(d, leaf + 0x10 + i * 0x0C + k * 2, box[k]);
        }

        for (k = 0; k < 4; k++)
        {
            p16(d, leaf + i * 0x28 + k * 2, (k < 3) ? middle[k] : r);
        }
    }
}

/* the leaf's bounds grow to hold all its faces */
static void fit_bounds(Drm *d, long leaf)
{
    int box[6], at[3], i, k;

    for (k = 0; k < 6; k++)
    {
        box[k] = g16(d, leaf + 0x10 + k * 2);
    }

    for (i = 0; (i < g16(d, leaf + 0xC) * 3) && !d->bad; i++)
    {
        face_corner(d, ptr(d, leaf + 8) + (i / 3) * FACE_SIZE, i % 3, at);

        for (k = 0; k < 3; k++)
        {
            box[k] = (at[k] < box[k]) ? at[k] : box[k];
            box[3 + k] = (at[k] > box[3 + k]) ? at[k] : box[3 + k];
        }
    }

    put_bounds(d, leaf, box);
}

/* a leaf with the faces from `face` on, and at least with the bounds `box` */
static void put_leaf(Drm *d, long leaf, long face, long faces, const int box[6])
{
    p32(d, leaf + 8, ptr(d, T(d) + T_FACES) + face * FACE_SIZE);
    add_reloc(d, leaf + 8);
    p16(d, leaf + 0xC, (int)faces);
    p16(d, leaf + 0xE, 2);
    put_bounds(d, leaf, box);
}

/* a leaf with the faces from `face` on, which are ready */
static void fill_leaf(Drm *d, long leaf, long face, long faces)
{
    int box[6];

    face_corner(d, ptr(d, T(d) + T_FACES) + face * FACE_SIZE, 0, box);
    memcpy(box + 3, box, 3 * sizeof(int));
    put_leaf(d, leaf, face, faces, box);
    fit_bounds(d, leaf);
}

void put_tree(Drm *d, long index, long face, int faces, const int box[6], int flags, int id)
{
    long leaf = append(d, LEAF_SIZE), tree = ptr(d, T(d) + T_TREES) + index * TREE_SIZE;
    int k;

    put_leaf(d, leaf, face, faces, box);

    for (k = 0; k < 3; k++)
    {
        p32(d, tree + k * 4, leaf + ((k == 2) ? LEAF_SIZE : 0));
        add_reloc(d, tree + k * 4);
    }

    p16(d, tree + 0x12, flags);
    p16(d, tree + 0x1A, id);
}

void add_empty_groups(Drm *d, int after, int n)
{
    long groups = ptr(d, T(d) + T_TREES) + (after + 1) * TREE_SIZE, leaf;
    int i, k;

    insert(d, groups, n * TREE_SIZE);
    leaf = append(d, LEAF_SIZE);
    p16(d, leaf + 0xE, 2);          /* a leaf */

    for (i = 0; i < n * 3; i++)
    {
        k = i % 3;
        p32(d, groups + (i / 3) * TREE_SIZE + k * 4, leaf + ((k == 2) ? LEAF_SIZE : 0));
        add_reloc(d, groups + (i / 3) * TREE_SIZE + k * 4);
        p16(d, groups + (i / 3) * TREE_SIZE + 0x1A, after + i / 3 + 1);
    }

    p32(d, T(d) + T_NUMTREES, g32(d, T(d) + T_NUMTREES) + n);
}

/* The part of a room that copy_part or take_group takes */
typedef struct
{
    Drm *from;
    long tree;                  /* its terrain group in `from` */
    const short *at, *look;
    double back;                /* how far behind the plane a corner can be, in lengths of `look` */
    int shift[3];
    long numVertices, numEntries;       /* those of `from` */
    long *vertex, *entry;       /* the new number of each of them, or -1 */
    long vertices, entries, faces, leaves;
} RoomPart;

#define PLANE_SLACK     10      /* a ring of corners is not exactly flat */

static int in_front(const RoomPart *p, long face)
{
    int at[3], k, i, in = is_drawn(p->from, face);

    for (k = 0; (k < 3) && in; k++)
    {
        double far = 0;

        face_corner(p->from, face, k, at);

        for (i = 0; i < 3; i++)
        {
            far += (double)(at[i] - p->at[i]) * p->look[i];
        }

        in = (far >= -p->back);
    }

    return in;
}

/* `list[i]` gets the next number, if it has none */
static void number(Drm *from, long *list, long count, long i, long *next)
{
    if (i >= count)
    {
        from->bad = 1;
    }
    else if (list[i] < 0)
    {
        list[i] = (*next)++;
    }
}

static long entry_of(Drm *d, long face) { return (g16(d, face + 10) & 0xFFFF) / ENTRY_SIZE; }

/* counts the part, and numbers its vertices and texture entries */
static void count_part(RoomPart *p)
{
    Drm *from = p->from;
    long leaf = ptr(from, p->tree + 4), end = ptr(from, p->tree + 8);
    int i, k;

    for (; (leaf < end) && !from->bad; leaf += LEAF_SIZE)
    {
        long before = p->faces;

        for (i = 0; (i < g16(from, leaf + 0xC)) && !from->bad; i++)
        {
            long face = ptr(from, leaf + 8) + i * FACE_SIZE;

            if (in_front(p, face))
            {
                number(from, p->entry, p->numEntries, entry_of(from, face), &p->entries);

                for (k = 0; k < 3; k++)
                {
                    number(from, p->vertex, p->numVertices, g16(from, face + k * 2) & 0xFFFF, &p->vertices);
                }

                p->faces++;
            }
        }

        p->leaves += (p->faces > before);
    }
}

/* writes the part to `d`, from vertex `nv`, face `nf`, texture entry `ne` and leaf `to` on */
static void write_part(const RoomPart *p, Drm *d, long nv, long nf, long ne, long to)
{
    Drm *from = p->from;
    long leaf = ptr(from, p->tree + 4), end = ptr(from, p->tree + 8);
    long morph = ptr(d, T(d) + T_MORPHCOLOR), other = ptr(from, T(from) + T_MORPHCOLOR), n;
    int i, k;

    for (n = 0; n < p->numVertices; n++)
    {
        long v = nv + p->vertex[n], at = ptr(d, T(d) + T_VERTICES) + v * VERTEX_SIZE;

        if (p->vertex[n] < 0)
        {
            continue;
        }

        memcpy(d->body + at, from->body + ptr(from, T(from) + T_VERTICES) + n * VERTEX_SIZE, VERTEX_SIZE);

        for (k = 0; k < 3; k++)
        {
            p16(d, at + k * 2, g16(d, at + k * 2) + p->shift[k]);
        }

        if ((morph != 0) && (other != 0))
        {
            p16(d, morph + v * 2, g16(from, other + n * 2));
        }
    }

    for (n = 0; n < p->numEntries; n++)
    {
        if (p->entry[n] >= 0)
        {
            memcpy(d->body + ptr(d, T(d) + T_TEXSTART) + (ne + p->entry[n]) * ENTRY_SIZE,
                from->body + ptr(from, T(from) + T_TEXSTART) + n * ENTRY_SIZE, ENTRY_SIZE);
        }
    }

    for (; leaf < end; leaf += LEAF_SIZE)
    {
        long first = nf;

        for (i = 0; i < g16(from, leaf + 0xC); i++)
        {
            long face = ptr(from, leaf + 8) + i * FACE_SIZE, at = ptr(d, T(d) + T_FACES) + nf * FACE_SIZE;

            if (in_front(p, face))
            {
                for (k = 0; k < 3; k++)
                {
                    p16(d, at + k * 2, (int)(nv + p->vertex[g16(from, face + k * 2) & 0xFFFF]));
                }

                p16(d, at + 6, g16(from, face + 6));
                p16(d, at + 10, (int)((ne + p->entry[entry_of(from, face)]) * ENTRY_SIZE));
                set_normal(d, nf++);
            }
        }

        if (nf > first)
        {
            fill_leaf(d, to, first, nf - first);
            to += LEAF_SIZE;
        }
    }
}

/* The new leaves join a group's tree. `n` new nodes over the old root lead to it
 * and to them. The game goes to both sides of such a node, as its
 * plane divides nothing. The middle stays: the game puts the room around it. */
static void join_leaves(Drm *d, long tree, long n)
{
    long root = ptr(d, tree), old = root + n * NODE_SIZE, leaf = ptr(d, tree + 8) - n * LEAF_SIZE, i;
    int s, k;

    for (i = 0; (i < n) && !d->bad; i++)
    {
        long node = root + i * NODE_SIZE;

        for (s = 0; s < 2; s++)
        {
            long child = 2 * i + 1 + s;

            p32(d, node + 0x14 + s * 4, (child < n) ? root + child * NODE_SIZE : (child == n) ? old : leaf + (child - n - 1) * LEAF_SIZE);
            add_reloc(d, node + 0x14 + s * 4);
        }

        p16(d, node + 0xE, 1);

        for (k = 0; k < 4; k++)
        {
            p16(d, node + 0x24 + k * 2, (k & 1) ? -1 : 1);
        }
    }

    for (s = 0; (s < 2) && !d->bad; s++)        /* the material realm's sphere, then the spectral one's */
    {
        long sphere = old + s * ((g16(d, old + 0xE) & 2) ? 0x28 : 0x1C);
        double r = g16(d, sphere + 6) & 0xFFFF;

        for (i = 0; i < n; i++)
        {
            double square = 0, by;

            for (k = 0; k < 3; k++)
            {
                by = g16(d, leaf + i * LEAF_SIZE + k * 2) - g16(d, sphere + k * 2);
                square += by * by;
            }

            by = sqrt(square) + (g16(d, leaf + i * LEAF_SIZE + 6) & 0xFFFF);
            r = (by > r) ? by : r;
        }

        for (i = 0; i < n; i++)
        {
            memcpy(d->body + root + i * NODE_SIZE + s * 0x1C, d->body + sphere, 6);
            p16(d, root + i * NODE_SIZE + s * 0x1C + 6, (int)ceil(r));
        }
    }
}

/* room for `leaves` more leaves at the end of the group `index`, and for the nodes
 * that lead to them: how many nodes. An empty group gets a tree of its own, as
 * all empty groups have one leaf together. */
static long grow_tree(Drm *d, long index, long leaves)
{
    long tree = ptr(d, T(d) + T_TREES) + index * TREE_SIZE, root, nodes = leaves - 1;

    if ((ptr(d, tree + 4) + LEAF_SIZE == ptr(d, tree + 8)) && (g16(d, ptr(d, tree + 4) + 0xC) == 0))
    {
        append(d, 4);       /* else the end of the list before it is the new root, and moves with it when the tree grows */
        root = append(d, nodes * NODE_SIZE + leaves * LEAF_SIZE);
        p32(d, tree, root);
        p32(d, tree + 4, root + nodes * NODE_SIZE);
        p32(d, tree + 8, root + nodes * NODE_SIZE + leaves * LEAF_SIZE);

        return nodes;
    }

    insert(d, ptr(d, tree + 8), leaves * LEAF_SIZE);
    root = ptr(d, ptr(d, T(d) + T_TREES) + index * TREE_SIZE);
    insert(d, root, leaves * NODE_SIZE);
    p32(d, ptr(d, T(d) + T_TREES) + index * TREE_SIZE, root);

    return leaves;
}

/* the part joins the group `index` of `d`: 1, or 0 */
static int add_part(Drm *d, long index, RoomPart *p)
{
    Drm *from = p->from;
    long ne = (ptr(d, T(d) + T_TEXEND) - ptr(d, T(d) + T_TEXSTART)) / ENTRY_SIZE, tree = ptr(d, T(d) + T_TREES) + index * TREE_SIZE, nodes;
    long nv = g32(d, T(d) + T_NUMVERTICES), nf = g32(d, T(d) + T_NUMFACES);
    int done = 0;

    p->numVertices = g32(from, T(from) + T_NUMVERTICES);
    p->numEntries = (ptr(from, T(from) + T_TEXEND) - ptr(from, T(from) + T_TEXSTART)) / ENTRY_SIZE;

    /* a list with nothing in it has no place of its own, where it could grow */
    if ((p->numVertices < 0) || (p->numEntries < 0) || (ne <= 0) || (ptr(d, tree + 4) >= ptr(d, tree + 8)))
    {
        return 0;
    }

    p->back = PLANE_SLACK * sqrt((double)p->look[0] * p->look[0] + (double)p->look[1] * p->look[1] + (double)p->look[2] * p->look[2]);
    p->vertex = (long *)malloc((size_t)(p->numVertices + 1) * sizeof(long));
    p->entry = (long *)malloc((size_t)(p->numEntries + 1) * sizeof(long));

    if ((p->vertex != NULL) && (p->entry != NULL))
    {
        memset(p->vertex, -1, (size_t)p->numVertices * sizeof(long));
        memset(p->entry, -1, (size_t)p->numEntries * sizeof(long));
        count_part(p);

        if ((p->faces > 0) && !from->bad && (nv + p->vertices <= 0x7FFF) && ((ne + p->entries) * ENTRY_SIZE <= 0xFFFF))
        {
            grow_terrain(d, (int)p->vertices, (int)p->faces, 0);
            insert(d, ptr(d, T(d) + T_TEXEND), p->entries * ENTRY_SIZE);
            nodes = grow_tree(d, index, p->leaves);
            tree = ptr(d, T(d) + T_TREES) + index * TREE_SIZE;

            if (!d->bad)
            {
                write_part(p, d, nv, nf, ne, ptr(d, tree + 8) - p->leaves * LEAF_SIZE);
                join_leaves(d, tree, nodes);
            }

            done = !d->bad && !from->bad;
        }
    }

    free(p->vertex);
    free(p->entry);

    return done;
}

/* The way from the room `from` to its place beside `d`: 1, or 0 for no such
 * doorway. The game puts the lowest corners of the two doorways at one place
 * (STREAM_ConnectStream). */
static int room_shift(Drm *d, int num, Drm *from, int there, int shift[3])
{
    long portal = find_portal(d, num), other = find_portal(from, there);
    int k;

    for (k = 0; k < 3; k++)
    {
        shift[k] = g16(d, portal + 0x18 + k * 2) - g16(from, other + 0x18 + k * 2);
    }

    return (portal != 0) && (other != 0);
}

int copy_part(Drm *d, int num, Drm *from, int there, const short at[3], const short look[3])
{
    RoomPart p = { from, ptr(from, T(from) + T_TREES), at, look };

    return room_shift(d, num, from, there, p.shift) && add_part(d, 0, &p);
}

int take_group(Drm *d, Drm *from, int id, const short at[3], const short look[3], const int shift[3])
{
    long tree = find_tree(d, id), other = find_tree(from, id);
    RoomPart p = { from, other, at, look };

    if ((tree == 0) || (other == 0))
    {
        return 0;
    }

    memcpy(p.shift, shift, sizeof(p.shift));
    p16(d, tree + 0x12, g16(from, other + 0x12));

    return add_part(d, (tree - ptr(d, T(d) + T_TREES)) / TREE_SIZE, &p);
}

/* The normal as the lists have it: with x >= 0, and its main axis in the top
 * bits of x. -1 for one that is in the list in the other direction, or 1. */
static int pack_normal(const double n[3], int c[3])
{
    double length = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    int axis = 0, sign, k;

    for (k = 0; k < 3; k++)
    {
        c[k] = (length > 0) ? (int)rint(n[k] / length * 4096) : 0;
        axis = (abs(c[k]) > abs(c[axis])) ? k : axis;
    }

    sign = ((c[0] < 0) || ((c[0] == 0) && ((c[1] < 0) || ((c[1] == 0) && (c[2] < 0))))) ? -1 : 1;

    for (k = 0; k < 3; k++)
    {
        c[k] *= sign;
    }

    c[0] |= axis << 13;

    return sign;
}

/* the index of a normal, which joins the list if it is new. The vector need not have a length of one. */
static int normal_index(Drm *d, const double n[3])
{
    long count = g32(d, T(d) + T_NUMNORMALS), i;
    int c[3], sign = pack_normal(n, c);

    /* index 0 has no other direction */
    for (i = 1; (i < count) && !d->bad; i++)
    {
        long at = ptr(d, T(d) + T_NORMALS) + i * 6;

        if (((g16(d, at) & 0x1FFF) == (c[0] & 0x1FFF)) && (g16(d, at + 2) == c[1]) && (g16(d, at + 4) == c[2]))
        {
            return (int)i * sign;
        }
    }

    /* a list that is the last thing in the body grows where it is */
    i = ptr(d, T(d) + T_NORMALS);

    if (i + ((count * 6 + 3) & ~3L) == d->size)
    {
        append(d, (((count + 1) * 6 + 3) & ~3L) - ((count * 6 + 3) & ~3L));
    }
    else
    {
        i = move_to_end(d, T(d) + T_NORMALS, count * 6, (count + 1) * 6);
    }

    i += count * 6;
    p16(d, i, c[0]);
    p16(d, i + 2, c[1]);
    p16(d, i + 4, c[2]);
    p32(d, T(d) + T_NUMNORMALS, count + 1);

    return (int)count * sign;
}

/* the texture entry of a wall with a corner at `like`: its offset, or -1 */
static long wall_entry(Drm *d, const short like[3])
{
    long i;
    int k;

    for (i = 0; (i < g32(d, T(d) + T_NUMFACES)) && !d->bad; i++)
    {
        long face = ptr(d, T(d) + T_FACES) + i * FACE_SIZE;
        int at[3], normal = abs(g16(d, face + 8));

        for (k = 0; (k < 3) && is_drawn(d, face); k++)
        {
            face_corner(d, face, k, at);

            if ((at[0] == like[0]) && (at[1] == like[1]) && (at[2] == like[2]) &&
                (abs(g16(d, ptr(d, T(d) + T_NORMALS) + normal * 6 + 4)) < 1024))
            {
                return g16(d, face + 10) & 0xFFFF;
            }
        }
    }

    return -1;
}

/* the part of a picture that a texture entry shows: the lowest u and v, then the highest */
static void picture_box(const unsigned char *entry, int uv[4])
{
    int k;

    for (k = 0; k < 2; k++)
    {
        uv[k] = MIN(entry[k], MIN(entry[4 + k], entry[8 + k]));
        uv[2 + k] = MAX(entry[k], MAX(entry[4 + k], entry[8 + k]));
    }
}

/* Face `face` and the texture entry at `entry`, which has the picture already, become half
 * `half` of a rectangle. `corner` goes round it from the picture's lower left on. */
static void put_half(Drm *d, long face, long entry, int half, const long corner[4], const int uv[4])
{
    static const int part[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };
    long at = ptr(d, T(d) + T_FACES) + face * FACE_SIZE, to = ptr(d, T(d) + T_TEXSTART) + entry;
    int k;

    for (k = 0; (k < 3) && !d->bad; k++)
    {
        int c = part[half][k];

        d->body[to + k * 4] = (unsigned char)uv[((c == 1) || (c == 2)) ? 2 : 0];
        d->body[to + k * 4 + 1] = (unsigned char)uv[(c > 1) ? 1 : 3];
        p16(d, at + k * 2, (int)corner[c]);
    }

    p16(d, at + 10, (int)entry);
    set_normal(d, face);
}

int add_wall(Drm *d, const Wall *wall, const short like[3], int id)
{
    int tiles = wall->columns * wall->rows - wall->openColumns * wall->openRows, uv[4], i, k, c;
    int box[6] = { wall->at[0], wall->at[1], wall->at[2], wall->at[0] + wall->columns * TILE, wall->at[1], wall->at[2] + wall->rows * TILE };
    long nv = g32(d, T(d) + T_NUMVERTICES), nf = g32(d, T(d) + T_NUMFACES), nt = g32(d, T(d) + T_NUMTREES), old = nf;
    long entry = wall_entry(d, like), end = ptr(d, T(d) + T_TEXEND), entries = end - ptr(d, T(d) + T_TEXSTART);
    unsigned char image[ENTRY_SIZE];

    if ((entry < 0) || (entry + ENTRY_SIZE > entries) || (entries + tiles * 2 * ENTRY_SIZE > 0xFFFF))
    {
        return 0;
    }

    memcpy(image, d->body + ptr(d, T(d) + T_TEXSTART) + entry, ENTRY_SIZE);

    picture_box(image, uv);
    grow_terrain(d, tiles * 4, tiles * 2, 1);
    insert(d, ptr(d, T(d) + T_TEXEND), tiles * 2 * ENTRY_SIZE);

    for (i = 0; (i < wall->columns * wall->rows) && !d->bad; i++)
    {
        int x = i % wall->columns, z = i / wall->columns;

        if ((z < wall->openRows) && (abs(2 * x + 1 - wall->columns) < wall->openColumns))
        {
            continue;
        }

        /* the corners from the bottom left on, and left is +x */
        for (c = 0; c < 4; c++)
        {
            int at[3] = { wall->at[0] + (x + ((c == 0) || (c == 3))) * TILE, wall->at[1], wall->at[2] + (z + (c > 1)) * TILE };
            long v = ptr(d, T(d) + T_VERTICES) + (nv + c) * VERTEX_SIZE, from;
            double far;

            if ((from = nearest_corner(d, old, at, &far)) < 0)
            {
                return 0;
            }

            memcpy(d->body + v, d->body + ptr(d, T(d) + T_VERTICES) + from * VERTEX_SIZE, VERTEX_SIZE);

            for (k = 0; k < 3; k++)
            {
                p16(d, v + k * 2, at[k]);
            }

            if (ptr(d, T(d) + T_MORPHCOLOR) != 0)
            {
                p16(d, ptr(d, T(d) + T_MORPHCOLOR) + (nv + c) * 2, g16(d, ptr(d, T(d) + T_MORPHCOLOR) + from * 2));
            }
        }

        for (k = 0; k < 2; k++, nf++, entries += ENTRY_SIZE)
        {
            const long corner[4] = { nv, nv + 1, nv + 2, nv + 3 };

            memcpy(d->body + ptr(d, T(d) + T_TEXSTART) + entries, image, ENTRY_SIZE);
            put_half(d, nf, entries, k, corner, uv);
        }

        nv += 4;
    }

    put_tree(d, nt, old, tiles * 2, box, 0, id);

    return !d->bad;
}

void name_music(Drm *d, const char *music)
{
    long at;

    at = append(d, 4);
    p16(d, at, music[0] | (music[1] << 8));
    p32(d, L_MUSIC, at);
    add_reloc(d, L_MUSIC);
}

/* --- a prototype's room in the place of the disc's --- */

#define L_DAYLIGHT      0x13C   /* Level.TODLighting and the times' other colours and fogs */
#define DAYLIGHT_SIZE   0x44

/* the unit flags and the colours of the times of day are the disc's */
static void take_daylight(Drm *d, Drm *disc)
{
    if (disc->size < L_DAYLIGHT + DAYLIGHT_SIZE)
    {
        disc->bad = 1;
        return;
    }

    p32(d, L_UNIT_FLAGS, g32(disc, L_UNIT_FLAGS));
    memcpy(d->body + L_DAYLIGHT, disc->body + L_DAYLIGHT, DAYLIGHT_SIZE);
}

/* The room gets the disc's unit number for `name`. Its events wait for its own
 * signals, so they get it too. 1, or 0 for an event that waits for more. */
static int name_unit(Drm *d, const char *name)
{
    long unit = g32(d, L_UNIT_ID);
    int others;

    p32(d, L_UNIT_ID, hash_unit(name));
    move_event_objects(d, EVENT_ID_SIGNAL, unit, hash_unit(name), &others);

    return (others == 0) && !d->bad;
}

/* the first texture entry that shows the picture at (x, y) of the block, or 0 */
static long entry_showing(Drm *d, int x, int y)
{
    long e, end = ptr(d, T(d) + T_TEXEND);
    Tex t;

    for (e = ptr(d, T(d) + T_TEXSTART); (e < end) && !d->bad; e += ENTRY_SIZE)
    {
        read_tex(d->body + e, &t);

        if ((t.x0 == x) && (t.y0 == y) && (t.y1 == y + 63))
        {
            return e;
        }
    }

    return 0;
}

int add_quads(Drm *d, const short (*corner)[3], int corners, const Quad *quad, int quads)
{
    long nv = g32(d, T(d) + T_NUMVERTICES), nf = g32(d, T(d) + T_NUMFACES), index[QUAD_CORNERS], entries, faces = 0, nodes, tree, v;
    int added = 0, i, k, light[6];

    for (i = 0; i < corners; i++)
    {
        for (v = 0; (v < nv) && (memcmp(d->body + ptr(d, T(d) + T_VERTICES) + v * VERTEX_SIZE, corner[i], 6) != 0); v++)
        {
        }

        index[i] = (v < nv) ? v : nv + added++;
    }

    for (i = 0; i < quads; i++)
    {
        faces += (quad[i].at[3] != quad[i].at[2]) ? 2 : 1;
    }

    grow_terrain(d, added, (int)faces, 0);
    entries = ptr(d, T(d) + T_TEXEND) - ptr(d, T(d) + T_TEXSTART);
    insert(d, ptr(d, T(d) + T_TEXEND), faces * ENTRY_SIZE);

    if ((index[0] >= nv) || (entries + faces * ENTRY_SIZE > 0xFFFF) || (ptr(d, T(d) + T_MORPHCOLOR) == 0) || d->bad)
    {
        return 0;
    }

    for (i = 1; i < corners; i++)
    {
        long to = ptr(d, T(d) + T_VERTICES) + index[i] * VERTEX_SIZE;

        if (index[i] >= nv)
        {
            memcpy(d->body + to, d->body + ptr(d, T(d) + T_VERTICES) + index[i - 1] * VERTEX_SIZE, VERTEX_SIZE);
            memcpy(d->body + to, corner[i], 6);
            get_light(d, index[i - 1], light);
            put_light(d, index[i], light);
        }
    }

    for (i = 0, v = nf; i < quads; i++)
    {
        const Quad *q = &quad[i];
        const long own[4] = { index[q->at[0]], index[q->at[1]], index[q->at[2]], index[q->at[3]] };
        long from = entry_showing(d, q->x, q->y);
        int uv[4];

        if (from == 0)
        {
            return 0;
        }

        picture_box(d->body + from, uv);

        for (k = 0; k < ((q->at[3] != q->at[2]) ? 2 : 1); k++, v++, entries += ENTRY_SIZE)
        {
            memcpy(d->body + ptr(d, T(d) + T_TEXSTART) + entries, d->body + from, ENTRY_SIZE);
            put_half(d, v, entries, k, own, uv);
        }
    }

    nodes = grow_tree(d, 0, 1);
    tree = ptr(d, T(d) + T_TREES);
    fill_leaf(d, ptr(d, tree + 8) - LEAF_SIZE, nf, faces);
    join_leaves(d, tree, nodes);

    return !d->bad;
}

/* A new list: that of a prototype has objects that the disc lacks. */
void name_objects(Drm *d, const char *const *object, int objects)
{
    long names = append(d, 4);
    int i;

    p16(d, names, 255);
    p32(d, 0x8C, names);
    add_reloc(d, 0x8C);

    for (i = 0; i < objects; i++)
    {
        add_object_name(d, object[i]);
    }
}

#define MAX_OWN         4       /* objects of the prototype's room */

/* The room's objects are the disc's, then its own, then `more` empty ones: the
 * place of the first empty one, or 0. A marker, which nothing shows, has the
 * place of each object that does not come along. */
static long add_contents(Drm *d, Drm *disc, const Contents *c, int more)
{
    long start = find_intro(d, "raziel", 0), intro = ptr(disc, T(disc) + 0x0C), it;
    int count = (int)g32(disc, T(disc) + 0x08), had = (int)g32(d, T(d) + 0x08), kept = 0, found = 0, markers = 0, i, k;
    unsigned char raziel[INTRO_SIZE], mine[MAX_OWN][INTRO_SIZE];

    if ((start == 0) || (find_intro(disc, "raziel", 0) == 0) || (had - 1 > MAX_OWN) || (count <= 0) || (count > 100) || (count - 1 - c->contents + had - 1 != c->ids))
    {
        return 0;
    }

    for (i = 0; i < had; i++)
    {
        it = ptr(d, T(d) + 0x0C) + i * INTRO_SIZE;

        if ((ptr(d, it + 0x30) != 0) || (ptr(d, it + 0x38) != 0) || (g32(d, it + 0x3C) != 0) || (it + INTRO_SIZE > d->size))
        {
            return 0;
        }

        memcpy((it == start) ? raziel : mine[kept], d->body + it, INTRO_SIZE);
        kept += (it != start);
    }

    it = grow_intros(d, count + kept + more - had);

    for (i = 0; (i < count) && !d->bad && !disc->bad; i++, it += INTRO_SIZE, intro += INTRO_SIZE)
    {
        const Content *content = NULL;
        Turn turn = { { 0, 0, 0 }, { 0, 0, 0 }, 0, 0 };
        short at[3];

        for (k = 0; k < c->contents; k++)
        {
            content = (find_intro(disc, c->content[k].name, c->content[k].num) == intro) ? &c->content[k] : content;
        }

        memset(d->body + it, 0, INTRO_SIZE);

        if (find_intro(disc, "raziel", 0) == intro)     /* the prototype's start, with the disc's number */
        {
            memcpy(d->body + it, raziel, INTRO_SIZE);
            p32(d, it + 0x14, g32(disc, intro + 0x14));
            continue;
        }

        if (content == NULL)
        {
            memcpy(at, raziel + 0x20, sizeof(at));
            put_intro(d, it, "marker", 1, c->firstId + kept + markers++, at);
            continue;
        }

        for (k = 0; k < 3; k++)
        {
            turn.from[k] = g16(disc, intro + 0x20 + k * 2);
            turn.to[k] = turn.from[k] + c->shift[k];
        }

        turn.to[0] = (content->x != 0) ? content->x : turn.to[0];
        turn.to[1] = (content->y != 0) ? content->y : turn.to[1];
        turn.to[2] += content->up;

        if (!copy_intro(d, it, disc, intro, &turn))
        {
            return 0;
        }

        found++;
    }

    for (i = 0; (i < kept) && !d->bad; i++, it += INTRO_SIZE)
    {
        memcpy(d->body + it, mine[i], INTRO_SIZE);
        p32(d, it + 0x14, c->firstId + i);
    }

    name_objects(d, c->object, c->objects);

    return ((found == c->contents) && !d->bad && !disc->bad) ? it : 0;
}

/* the disc's daylight and number of groups: 1, or 0 */
static int fit_place(Drm *d, Drm *disc, int after)
{
    long groups = g32(disc, T(disc) + T_NUMTREES) - g32(d, T(d) + T_NUMTREES);

    if ((groups < 0) || (groups > 16))
    {
        return 0;
    }

    take_daylight(d, disc);
    add_empty_groups(d, after, (int)groups);

    return !d->bad && !disc->bad;
}

long take_place(Drm *d, Drm *disc, const char *name, const Contents *c, int after, int more)
{
    return (name_unit(d, name) && fit_place(d, disc, after)) ? add_contents(d, disc, c, more) : 0;
}

int keep_place(Drm *d, Drm *disc, const char *name, long firstId, const char *const *object, int objects, int after)
{
    static const int own[] = { EVENT_ID_SIGNAL, EVENT_ID_EVENT, EVENT_ID_INSTANCE };
    long unit = g32(d, L_UNIT_ID);
    int moved = 0, others = 0, all = 0, i;

    for (i = 0; i < COUNT(own); i++)
    {
        int n = move_event_objects(d, own[i], unit, hash_unit(name), &others);

        moved += n;
        all = n + others;
    }

    p32(d, L_UNIT_ID, hash_unit(name));
    name_objects(d, object, objects);

    return (moved > 0) && (moved == all) && fit_place(d, disc, after) && renumber_intros(d, firstId);
}

/* --- light --- */

void get_light(Drm *d, long v, int light[6])
{
    long at = ptr(d, T(d) + T_VERTICES) + v * VERTEX_SIZE + 8, morph = ptr(d, T(d) + T_MORPHCOLOR);
    int spectral = g16(d, morph + v * 2), k;

    for (k = 0; k < 6; k++)
    {
        light[k] = (k >= 3) ? (spectral >> ((k - 3) * 5)) & 31 : (at + k < d->size) ? d->body[at + k] : 0;
    }
}

void put_light(Drm *d, long v, const int light[6])
{
    long at = ptr(d, T(d) + T_VERTICES) + v * VERTEX_SIZE + 8, morph = ptr(d, T(d) + T_MORPHCOLOR);
    int spectral = g16(d, morph + v * 2) & 0x8000, material = g16(d, at - 2) & 0x8000, k;

    for (k = 0; k < 6; k++)
    {
        int most = (k < 3) ? 255 : 31, value = (light[k] < 0) ? 0 : (light[k] > most) ? most : light[k];

        if (k >= 3)
        {
            spectral |= value << ((k - 3) * 5);
        }
        else if (at + k < d->size)
        {
            d->body[at + k] = (unsigned char)value;
            material |= (value >> 3) << (k * 5);
        }
    }

    /* TVertex.rgb15: the light that comes back after a shift, and with the time of day */
    p16(d, at - 2, material);
    p16(d, morph + v * 2, spectral);
}

/* the corner that is nearest to `at`. Of those at one place, the one whose light
 * is most like `light`. `far` gets the greatest distance along an axis. */
static long twin_of(Drm *d, const int at[3], const int light[6], int *far)
{
    long corners = ptr(d, T(d) + T_VERTICES), count = g32(d, T(d) + T_NUMVERTICES), best = -1, v;
    int least = 0, k;

    for (v = 0; (v < count) && !d->bad; v++)
    {
        int away = 0, other[6], unlike = 0;

        for (k = 0; k < 3; k++)
        {
            int by = abs(g16(d, corners + v * VERTEX_SIZE + k * 2) - at[k]);

            away = (by > away) ? by : away;
        }

        if ((best >= 0) && (away > *far))
        {
            continue;
        }

        get_light(d, v, other);

        for (k = 0; k < 6; k++)
        {
            unlike += abs(other[k] - light[k]);
        }

        if ((best < 0) || (away < *far) || (unlike < least))
        {
            best = v;
            *far = away;
            least = unlike;
        }
    }

    return best;
}

typedef struct
{
    int at[3], own[6], change[6];
    int twin;                   /* the later room has it too, so `change` is known */
} Corner;

/* the corners of `d`, and how the light of those that `like` has changes: how many it has */
static long find_twins(Drm *d, Drm *like, const int shift[3], Corner *corner, long count)
{
    long twins = 0, v, other;
    int k, far;

    for (v = 0; (v < count) && !d->bad && !like->bad; v++)
    {
        Corner *c = &corner[v];
        int there[3], light[6];

        for (k = 0; k < 3; k++)
        {
            c->at[k] = g16(d, ptr(d, T(d) + T_VERTICES) + v * VERTEX_SIZE + k * 2);
            there[k] = c->at[k] - shift[k];
        }

        get_light(d, v, c->own);
        far = 0;
        other = twin_of(like, there, c->own, &far);

        if ((other >= 0) && (far <= TWIN_FAR))
        {
            get_light(like, other, light);
            c->twin = 1;
            twins++;

            for (k = 0; k < 6; k++)
            {
                c->change[k] = light[k] - c->own[k];
            }
        }
    }

    return twins;
}

/* the corner itself if it has a twin, or the nearest one that has */
static const Corner *nearest_twin(const Corner *corner, long count, const Corner *c)
{
    const Corner *near = c;
    double least = 0;
    long i;
    int k;

    for (i = 0; (i < count) && !c->twin; i++)
    {
        double away = 0;

        for (k = 0; k < 3; k++)
        {
            away += (double)(corner[i].at[k] - c->at[k]) * (corner[i].at[k] - c->at[k]);
        }

        if (corner[i].twin && ((near == c) || (away < least)))
        {
            near = &corner[i];
            least = away;
        }
    }

    return near;
}

int take_light(Drm *d, Drm *like, const int shift[3], int material)
{
    long count = g32(d, T(d) + T_NUMVERTICES), twins, v;
    Corner *corner;
    int k;

    if ((ptr(d, T(d) + T_MORPHCOLOR) == 0) || (ptr(like, T(like) + T_MORPHCOLOR) == 0) || (count <= 0) || (count > 0xFFFF) ||
        ((corner = (Corner *)calloc((size_t)count, sizeof(*corner))) == NULL))
    {
        return 0;
    }

    twins = find_twins(d, like, shift, corner, count);

    for (v = 0; (v < count) && (twins * 2 > count); v++)
    {
        const int *change = nearest_twin(corner, count, &corner[v])->change;
        int light[6];

        for (k = 0; k < 6; k++)
        {
            light[k] = corner[v].own[k] + (((k >= 3) || material) ? change[k] : 0);
        }

        put_light(d, v, light);
    }

    free(corner);

    return (twins * 2 > count) && !d->bad && !like->bad;
}

int join_light(Drm *d, int num, Drm *from, int there, int reach)
{
    long portal = find_portal(d, num), count = g32(d, T(d) + T_NUMVERTICES), v;
    int shift[3], joined = 0, k;

    if ((ptr(d, T(d) + T_MORPHCOLOR) == 0) || (ptr(from, T(from) + T_MORPHCOLOR) == 0) || !room_shift(d, num, from, there, shift))
    {
        return 0;
    }

    for (v = 0; (v < count) && !d->bad && !from->bad; v++)
    {
        int at[3], light[6], near;
        long other;
        double far;

        for (k = 0; k < 3; k++)
        {
            at[k] = g16(d, ptr(d, T(d) + T_VERTICES) + v * VERTEX_SIZE + k * 2);
        }

        near = near_portal(d, portal, at, reach);

        for (k = 0; k < 3; k++)
        {
            at[k] -= shift[k];
        }

        /* the trigger has corners there too, without light */
        other = near ? nearest_corner(from, g32(from, T(from) + T_NUMFACES), at, &far) : -1;

        if ((other >= 0) && (far <= reach))
        {
            get_light(from, other, light);
            put_light(d, v, light);
            joined++;
        }
    }

    return (joined > 0) && !d->bad && !from->bad;
}

/* a face of the first terrain group of `d` has the corners of the other room's face, and leaves: 1, or 0 for no such face */
static int drop_twin(Drm *d, Drm *other, long face)
{
    long tree = ptr(d, T(d) + T_TREES), leaf = ptr(d, tree + 4), end = ptr(d, tree + 8);
    int i;

    for (; (leaf < end) && !d->bad; leaf += LEAF_SIZE)
    {
        for (i = 0; (i < g16(d, leaf + 0xC)) && !d->bad; i++)
        {
            if (same_corners(d, ptr(d, leaf + 8) + i * FACE_SIZE, other, face))
            {
                drop_face(d, leaf, i);
                return 1;
            }
        }
    }

    return 0;
}

int take_faces(Drm *d, Drm *from, const short low[3], const short high[3], const int shift[3])
{
    static const short all[3] = { 0, 0, 0 };
    long nv = g32(d, T(d) + T_NUMVERTICES), nf = g32(d, T(d) + T_NUMFACES), leaf, i;
    unsigned char *leaves = (unsigned char *)calloc((size_t)nf + 1, 1);     /* 1: this face of `d` goes */
    RoomPart p = { from, ptr(from, T(from) + T_TREES), all, all };
    int light[6], at[3], k, ok;
    double far;

    if ((leaves == NULL) || (ptr(d, T(d) + T_MORPHCOLOR) == 0) || (ptr(from, T(from) + T_MORPHCOLOR) == 0))
    {
        free(leaves);
        return 0;
    }

    /* only what `d` lacks stays in `from`, at its place in `d` */
    for (i = 0; (i < g32(from, T(from) + T_NUMVERTICES) * 3) && !from->bad; i++)
    {
        long to = ptr(from, T(from) + T_VERTICES) + (i / 3) * VERTEX_SIZE + (i % 3) * 2;

        p16(from, to, g16(from, to) + shift[i % 3]);
    }

    drop_side(from, low, high, 0);

    for (i = 0; (i < nf) && !d->bad && !from->bad; i++)
    {
        long face = ptr(d, T(d) + T_FACES) + i * FACE_SIZE;

        leaves[i] = is_drawn(d, face) && face_in_box(d, face, low, high) && !drop_twin(from, d, face);
    }

    ok = add_part(d, 0, &p);

    /* The light is that of all old faces, also of those that go. A new corner that is on
     * an old one is exactly there, so no gap shows. */
    for (i = nv; ok && (i < g32(d, T(d) + T_NUMVERTICES)); i++)
    {
        long to = ptr(d, T(d) + T_VERTICES) + i * VERTEX_SIZE, near;

        for (k = 0; k < 3; k++)
        {
            at[k] = g16(d, to + k * 2);
        }

        near = nearest_corner(d, nf, at, &far);
        ok = (near >= 0) && !d->bad;

        if (ok)
        {
            get_light(d, near, light);
            put_light(d, i, light);
        }

        if (ok && (far <= TWIN_FAR))
        {
            memcpy(d->body + to, d->body + ptr(d, T(d) + T_VERTICES) + near * VERTEX_SIZE, 6);
        }
    }

    for (leaf = ptr(d, ptr(d, T(d) + T_TREES) + 4); ok && (leaf < ptr(d, ptr(d, T(d) + T_TREES) + 8)) && !d->bad; leaf += LEAF_SIZE)
    {
        for (k = g16(d, leaf + 0xC) - 1; (k >= 0) && !d->bad; k--)
        {
            i = (ptr(d, leaf + 8) - ptr(d, T(d) + T_FACES)) / FACE_SIZE + k;

            if ((i >= 0) && (i < nf) && leaves[i])
            {
                drop_face(d, leaf, k);
            }
        }
    }

    free(leaves);

    return ok && !d->bad;
}

#define L_COLORS        0x3C    /* Level.backColorR: what is behind the fog, in the two realms */
#define L_FOG           0x44    /* Level.fogFar: far and near of the two realms and of the water */
#define L_HOLD_FOG      0xA4    /* Level.holdFogFar, and near */

void take_fog(Drm *d, Drm *from)
{
    memcpy(d->body + L_FOG, from->body + L_FOG, 12);
    memcpy(d->body + L_HOLD_FOG, from->body + L_HOLD_FOG, 4);
}

void take_water(Drm *d, Drm *from)
{
    take_fog(d, from);
    take_daylight(d, from);
    memcpy(d->body + L_COLORS, from->body + L_COLORS, 8);
}

int take_script(Drm *d, Drm *disc, int number)
{
    long from = find_event(disc, number), to = find_event(d, number);
    int n = 0, ok = 0;
    short *w = ((from != 0) && (to != 0)) ? script_words(disc, ptr(disc, ptr(disc, from + E_ACTIONS)), &n) : NULL;

    if ((w != NULL) && objects_fit(w, n, 0))
    {
        set_script(d, to, E_ACTIONS, 0, w, n);
        ok = !d->bad;
    }

    free(w);

    return ok;
}

/* --- a quarter turn, (x, y) -> (-y, x), about the origin --- */

#define SFXMKR_PLACE    0x14    /* _SFXMkr.pos */

static void turn(Drm *d, long off)
{
    int x = g16(d, off), y = g16(d, off + 2);

    p16(d, off, -y);
    p16(d, off + 2, x);
}

static void turn32(Drm *d, long off)
{
    long x = g32(d, off), y = g32(d, off + 4);

    p32(d, off, -y);
    p32(d, off + 4, x);
}

/* a box: min x y z at `lo`, max x y z at `hi` */
static void turn_box(Drm *d, long lo, long hi)
{
    int x0 = g16(d, lo), y0 = g16(d, lo + 2), x1 = g16(d, hi), y1 = g16(d, hi + 2);

    p16(d, lo, -y1);
    p16(d, lo + 2, x0);
    p16(d, hi, -y0);
    p16(d, hi + 2, x1);
}

static void turn_light_list(Drm *d, long list)
{
    long groups, i, r;

    if (list == 0)
    {
        return;
    }

    groups = ptr(d, list + 8);

    for (i = 0; (groups != 0) && (i < g32(d, list + 4)) && !d->bad; i++)
    {
        for (r = 0; r < 3; r++)
        {
            turn(d, groups + i * 0x40 + r * 6);      /* lightMatrix: a light's direction per row */
        }
    }
}

/* The normals have x >= 0 (x & 0x1FFF), and x's top 3 bits have the main axis
 * (0 x, 1 y, 2 z). The other half is reached by a negative index.
 * Turned, x and y swap axes. A normal whose x turns negative is stored the other way
 * round. So the faces that use it take it negated, also in the spectral realm. */
static const char *turn_normals(Drm *d)
{
    long t = T(d), o = ptr(d, t + T_NORMALS), n = g32(d, t + T_NUMNORMALS), i;
    unsigned char *flipped = (unsigned char *)calloc((size_t)(n > 0 ? n : 1), 1);
    long faces = ptr(d, t + T_FACES), morph = ptr(d, t + T_MORPHNORMALS), nf = g32(d, t + T_NUMFACES);

    if ((flipped == NULL) || (o == 0) || (faces == 0))
    {
        free(flipped);
        return "no normals";
    }

    for (i = 1; i < n; i++)
    {
        int sx = g16(d, o + i * 6), x = sx & 0x1FFF, axis = (sx >> 13) & 7;
        int nx = -g16(d, o + i * 6 + 2), ny = x, nz = g16(d, o + i * 6 + 4);

        axis = (axis == 0) ? 1 : ((axis == 1) ? 0 : axis);

        if (nx < 0)
        {
            nx = -nx;
            ny = -ny;
            nz = -nz;
            flipped[i] = 1;
        }

        p16(d, o + i * 6, nx | (axis << 13));
        p16(d, o + i * 6 + 2, ny);
        p16(d, o + i * 6 + 4, nz);
    }

    for (i = 0; i < nf; i++)
    {
        int f = g16(d, faces + i * FACE_SIZE + 8);

        if ((f != 0) && (abs(f) < n) && flipped[abs(f)])
        {
            p16(d, faces + i * FACE_SIZE + 8, -f);
        }

        if (morph != 0)
        {
            f = g16(d, morph + i * 2);

            if ((f != 0) && (abs(f) < n) && flipped[abs(f)])
            {
                p16(d, morph + i * 2, -f);
            }
        }
    }

    free(flipped);

    return NULL;
}

const char *turn_room(Drm *d)
{
    long t = T(d), i, k, o, n;
    const char *odd;

    /* what no room that turns has */
    static const struct { long off; const char *what; } none[] = {
        { 0x10, "spot lights" }, { 0x18, "point lights" }, { 0x20, "spectral spot lights" },
        { 0x28, "spectral point lights" }, { 0x30, "background objects" }, { 0x58, "cameras" },
        { 0x64, "vertex groups" }, { 0x84, "hot spots" }, { L_PLAN_MARKERS, "planning markers" }
    };

    for (i = 0; i < (long)(sizeof(none) / sizeof(none[0])); i++)
    {
        if (g32(d, none[i].off) != 0)
        {
            return none[i].what;
        }
    }

    /* terrain vertices, morph data, normals */
    o = ptr(d, t + T_VERTICES);
    for (i = 0; i < g32(d, t + T_NUMVERTICES); i++)
    {
        turn(d, o + i * VERTEX_SIZE);
    }

    o = ptr(d, t + T_MORPHDIFF);
    while ((o != 0) && (g16(d, o + 6) >= 0) && !d->bad)
    {
        turn(d, o);             /* spectral delta */
        turn(d, o + 8);         /* material position */
        o += MORPH_SIZE;
    }

    if ((odd = turn_normals(d)) != NULL)
    {
        return odd;
    }

    /* intros (position, spectral position, facing) and their paths. A path's turns are in
     * the room's axes, not in the object's (SCRIPT_InstanceSplineSet), so they turn too */
    o = ptr(d, t + 0x0C);
    for (i = 0; i < g32(d, t + 0x08); i++)
    {
        long it = o + i * INTRO_SIZE, ms, rz;

        turn(d, it + 0x20);
        turn(d, it + 0x44);
        rz = (g16(d, it + 0x1C) + 1024) & 4095;
        p16(d, it + 0x1C, (rz >= 2048) ? rz - 4096 : rz);

        if ((ms = ptr(d, it + 0x38)) != 0)
        {
            long spl = ptr(d, ms), keys = (spl != 0) ? ptr(d, spl) : 0;
            long turns = ptr(d, ms + 4), turnKeys = (turns != 0) ? ptr(d, turns) : 0;

            for (k = 0; (keys != 0) && (k < g16(d, spl + 4)); k++)
            {
                turn(d, keys + 0x20 * k + 2);
                turn32(d, keys + 0x20 * k + 8);
                turn32(d, keys + 0x20 * k + 0x14);
            }

            for (k = 0; (turnKeys != 0) && (k < g16(d, turns + 4)) && !d->bad; k++)
            {
                turn(d, turnKeys + ROT_KEY_SIZE * k + 2);
            }
        }
    }

    /* portals: triangles and box */
    o = ptr(d, t + T_PORTALS);
    for (i = 0; (o != 0) && (i < g32(d, o)); i++)
    {
        long p = o + 4 + i * PORTAL_SIZE;

        for (k = 0; k < 3; k++)
        {
            turn(d, p + 0x2C + 8 * k);
            turn(d, p + 0x44 + 8 * k);
        }

        turn_box(d, p + 0x18, p + 0x20);
    }

    /* VM objects (position, and the offsets of moving ones) */
    n = g32(d, 0x08);
    o = ptr(d, 0x0C);
    for (i = 0; (o != 0) && (i < n); i++)
    {
        long vm = o + 0x3C * i, tl;

        turn(d, vm + 0x10);

        if ((g16(d, vm) & 0x8) && ((tl = ptr(d, vm + 0x20)) != 0))
        {
            for (k = 0; (k < g32(d, vm + 0x1C)) && (ptr(d, tl + 4 * k) != 0) && !d->bad; k++)
            {
                long tab = ptr(d, tl + 4 * k), m;

                for (m = 0; (m < g32(d, tab)) && !d->bad; m++)
                {
                    turn(d, tab + 4 + 6 * m);
                }
            }
        }
    }

    /* BSP trees: the offsets, the nodes (spheres and planes) and the leaves (spheres and
     * boxes). A plane (a, b, c) . p = d turns with its normal, and d stays. */
    o = ptr(d, t + T_TREES);
    for (i = 0; i < g32(d, t + T_NUMTREES); i++)
    {
        long tree = o + i * TREE_SIZE;
        long root = ptr(d, tree), leaves = ptr(d, tree + 4), end = ptr(d, tree + 8);

        turn(d, tree + 0x0C);
        turn(d, tree + 0x14);

        for (k = root; (k != 0) && (k < leaves) && !d->bad; k += NODE_SIZE)
        {
            turn(d, k);
            turn(d, k + 8);
            turn(d, k + 0x1C);
        }

        for (k = leaves; (k != 0) && (k < end) && !d->bad; k += LEAF_SIZE)
        {
            turn(d, k);
            turn_box(d, k + 0x10, k + 0x16);
            turn_box(d, k + 0x1C, k + 0x22);
            turn(d, k + 0x28);
        }
    }

    turn_light_list(d, ptr(d, 0x04));
    turn_light_list(d, ptr(d, 0x54));

    for (i = 0; (i < g32(d, L_SOUNDS)) && !d->bad; i++)
    {
        turn(d, ptr(d, L_SOUNDS + 4) + i * SFXMKR_SIZE + SFXMKR_PLACE);
    }

    return NULL;
}

/* --- textures --- */

static unsigned short *block_of(unsigned char *image)
{
    return (unsigned short *)(image + CRM_HEADER);
}

static int page_of(const unsigned char *entry)
{
    return entry[6] | (entry[7] << 8);
}

/* the move that has the image of a texture entry of room `r`, or NULL */
static const ImageMove *find_move(const unsigned char *entry, int r, const ImageMove *move, int moves)
{
    int mode = (page_of(entry) >> 7) & 3, i;
    Tex x;

    read_tex(entry, &x);

    for (i = 0; i < moves; i++, move++)
    {
        if ((mode == move->mode) && ((move->of == 0) || (move->of & (1 << r))) && (x.x0 >= move->x) && (x.x1 <= move->x + (move->w - 1) / (4 >> mode)) &&
            (x.y0 >= move->y) && (x.y1 < move->y + move->h) &&
            ((mode == 2) || ((x.clutX == move->clutX) && (x.clutY == move->clutY))))
        {
            return move;
        }
    }

    return NULL;
}

/* the image's colours: malloc'd, or NULL */
static unsigned short *read_image(const unsigned short *block, const ImageMove *m)
{
    int per = 4 >> m->mode, bits = 4 << m->mode, i;
    const unsigned short *clut = block + m->clutY * BLOCK_W + m->clutX;
    unsigned short *texel = (unsigned short *)malloc((size_t)(m->w * m->h) * sizeof(*texel));

    for (i = 0; (texel != NULL) && (i < m->w * m->h); i++)
    {
        int x = i % m->w, word = block[(m->y + i / m->w) * BLOCK_W + m->x + x / per];

        texel[i] = (unsigned short)((m->mode == 2) ? word : clut[(word >> ((x % per) * bits)) & ((1 << bits) - 1)]);
    }

    return texel;
}

static int new_lines(const ImageMove *m)
{
    return (m->lines != 0) ? m->lines : m->h;
}

/* the entry reads the image at its new place */
static void move_entry(unsigned char *entry, const ImageMove *m)
{
    int page = page_of(entry), clut = ((m->toClutX + BLOCK_W) >> 4) | (m->toClutY << 6), k;
    int u = ((page & 15) * 64 - BLOCK_W - m->x) * (4 >> m->mode) + (m->toX & 63) * 4;

    for (k = 0; k < 3; k++)
    {
        entry[k * 4] = (unsigned char)(entry[k * 4] + u);
        entry[k * 4 + 1] = (unsigned char)(entry[k * 4 + 1] - m->y + m->toY -
            ((entry[k * 4 + 1] - m->y > m->h / 2) ? m->h - new_lines(m) : 0));
    }

    page = (page & 0x60) | ((m->toX + BLOCK_W) >> 6);
    entry[2] = (unsigned char)clut;
    entry[3] = (unsigned char)(clut >> 8);
    entry[6] = (unsigned char)page;
    entry[7] = (unsigned char)(page >> 8);
}

/* the image and its 16 colours, into the block of each room that shows it */
static void write_image(const LinkRoom *room, int rooms, const ImageMove *m, unsigned short *texel)
{
    unsigned short colours[16] = { 0 };
    int gone = m->h - new_lines(m), r, i, k;

    if (gone > 0)
    {
        memmove(texel + (m->h / 2) * m->w, texel + (m->h / 2 + gone) * m->w, (size_t)((m->h - m->h / 2 - gone) * m->w) * sizeof(*texel));
    }

    lost_levels_sixteen_colours(texel, m->w, new_lines(m), colours);

    for (r = 0; r < rooms; r++)
    {
        unsigned short *block = block_of(room[r].image);

        if (!(m->rooms & (1 << r)))
        {
            continue;
        }

        for (i = 0; i < m->w * new_lines(m); i++)
        {
            unsigned short *word = &block[(m->toY + i / m->w) * BLOCK_W + m->toX + (i % m->w) / 4];
            int shift = (i % m->w % 4) * 4;

            for (k = 0; colours[k] != texel[i]; k++)
            {
            }

            *word = (unsigned short)((*word & ~(15 << shift)) | (k << shift));
        }

        memcpy(block + m->toClutY * BLOCK_W + m->toClutX, colours, sizeof(colours));
    }
}

/* the room's texture entries, or those of an object's first model: the first,
 * and the size of one */
static long first_entry(const LinkRoom *room, long *end, int *size)
{
    Drm *d = room->level;
    long list = room->object ? ptr(d, ptr(d, 0x0C)) + 0x30 : T(d) + T_TEXSTART;

    *end = ptr(d, list + 4);
    *size = room->object ? 16 : ENTRY_SIZE;

    return (*end <= d->size) ? ptr(d, list) : 0;
}

int move_images(const LinkRoom *room, int rooms, const ImageMove *move, int moves)
{
    unsigned short **texel = (unsigned short **)calloc((size_t)moves, sizeof(*texel));
    int ok = (texel != NULL), all = 0, r, i, size;

    /* all images first: a new place can be another image's old one */
    for (r = 0; r < rooms; r++)
    {
        long end = 0, o = (room[r].level != NULL) ? first_entry(&room[r], &end, &size) : 0;

        all |= room[r].some;

        for (; ok && (o != 0) && (o + ENTRY_SIZE <= end); o += size)
        {
            unsigned char *entry = room[r].level->body + o;
            const ImageMove *m = find_move(entry, r, move, moves);

            if (m == NULL)
            {
                ok = room[r].some && (room[r].base == NULL);
                continue;
            }

            if (texel[m - move] == NULL)
            {
                texel[m - move] = read_image(block_of(room[r].image), m);
                ok = (texel[m - move] != NULL);
            }

            move_entry(entry, m);
        }
    }

    for (i = 0; ok && all && (i < moves); i++)
    {
        ok = (texel[i] != NULL);
    }

    for (r = 0; ok && (r < rooms); r++)
    {
        if (room[r].base != NULL)
        {
            memcpy(room[r].image + CRM_HEADER, room[r].base + CRM_HEADER, CRM_SIZE - CRM_HEADER);
        }
    }

    for (i = 0; (texel != NULL) && (i < moves); i++)
    {
        if (ok && (texel[i] != NULL))
        {
            write_image(room, rooms, &move[i], texel[i]);
        }

        free(texel[i]);
    }

    free(texel);

    return ok;
}

/* --- moving pictures --- */

/* DrMoveAniTexDestInfo */
#define ANI_TIME        0x1C
#define PICTURE_W       16

/* The lines of a copy. A part that starts inside the picture can end after its
 * last line, unless each place is a multiple of the part's height. */
static int copy_lines(const MovingPicture *p)
{
    return (p->step % p->part == 0) ? PICTURE_LINES : PICTURE_LINES + p->part - 1;
}

static int copy_picture(unsigned char *image, const MovingPicture *p)
{
    unsigned short *block = block_of(image);
    int y, x;

    for (y = 0; y < copy_lines(p); y++)
    {
        for (x = 0; x < PICTURE_W; x++)
        {
            unsigned short *to = &block[(p->toY + y) * BLOCK_W + p->toX + x];

            if (*to != 0)
            {
                return 0;
            }

            *to = block[(p->y + y % PICTURE_LINES) * BLOCK_W + p->x + x];
        }
    }

    return 1;
}

int move_pictures(Drm *d, unsigned char *const *image, int images, const MovingPicture *picture, int pictures)
{
    int parts = 0, n = 0, i, k, f;
    long list;

    for (i = 0; i < pictures; i++)
    {
        parts += PICTURE_LINES / picture[i].part;

        for (k = 0; k < images; k++)
        {
            if (!copy_picture(image[k], &picture[i]))
            {
                return 0;
            }
        }
    }

    if (((list = ptr(d, T(d) + T_ANIMATED)) != 0) && (g32(d, list) != 0))
    {
        return 0;       /* it has moving pictures */
    }

    list = append(d, 4 + parts * 4);
    p32(d, list, parts);
    p32(d, T(d) + T_ANIMATED, list);
    add_reloc(d, T(d) + T_ANIMATED);

    for (i = 0; i < pictures; i++)
    {
        const MovingPicture *p = &picture[i];
        int line, frames = PICTURE_LINES / ((PICTURE_LINES % p->step == 0) ? p->step : 1);

        for (line = 0; line < PICTURE_LINES; line += p->part)
        {
            long to = append(d, ANI_SIZE + frames * FRAME_SIZE);
            const short place[8] = { p->x + BLOCK_W, p->y + line, PICTURE_W, p->part, p->clutX + BLOCK_W, p->clutY, PICTURE_W, 1 };

            for (k = 0; k < 8; k++)
            {
                p16(d, to + k * 2, place[k]);
            }

            p32(d, to + ANI_FRAMES, frames);
            p32(d, to + ANI_TIME, p->time);

            for (f = 0; f < frames; f++)
            {
                p16(d, to + ANI_SIZE + f * FRAME_SIZE, p->toX + BLOCK_W);
                p16(d, to + ANI_SIZE + f * FRAME_SIZE + 2, p->toY + (line + f * p->step) % PICTURE_LINES);
                p16(d, to + ANI_SIZE + f * FRAME_SIZE + 4, place[4]);
                p16(d, to + ANI_SIZE + f * FRAME_SIZE + 6, place[5]);
            }

            n++;
            p32(d, list + n * 4, to);
            add_reloc(d, list + n * 4);
        }
    }

    return !d->bad;
}

void share_images(const LinkRoom *room, const SharedImage *image, int images)
{
    int i, r;

    for (i = 0; i < images; i++, image++)
    {
        const unsigned short *from = block_of(room[image->from].image);

        for (r = 0; (image->rooms >> r) != 0; r++)
        {
            if (image->rooms & (1 << r))
            {
                copy_rect(block_of(room[r].image), image->x, image->y, from, image->x, image->y, image->w, image->h);
                copy_rect(block_of(room[r].image), image->clutX, image->clutY, from, image->clutX, image->clutY, image->colours, 1);
            }
        }
    }
}

int copy_images(Drm *d, const unsigned char *from, unsigned char *to)
{
    const unsigned short *old = (const unsigned short *)(from + CRM_HEADER);
    long o = ptr(d, T(d) + T_TEXSTART), end = ptr(d, T(d) + T_TEXEND);

    for (; o + ENTRY_SIZE <= end; o += ENTRY_SIZE)
    {
        Tex x;

        if (end > d->size)
        {
            return 0;
        }

        read_tex(d->body + o, &x);

        if ((x.x0 < 0) || (x.x1 >= BLOCK_W) || (x.y1 >= BLOCK_H) || (x.clutX < 0) || (x.clutX + x.clutW > BLOCK_W) ||
            (x.clutY >= BLOCK_H))
        {
            return 0;
        }

        copy_rect(block_of(to), x.x0, x.y0, old, x.x0, x.y0, x.x1 - x.x0 + 1, x.y1 - x.y0 + 1);
        copy_rect(block_of(to), x.clutX, x.clutY, old, x.clutX, x.clutY, x.clutW, 1);
    }

    return 1;
}
