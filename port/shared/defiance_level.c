/*
 * The Defiance Remaster's Cathedral Pinnacle as a Lost Level (defiance_level.h).
 *
 * The level, CATHY56A, and its texture pack are files of bigfile.x64.dat,
 * found by their name hashes (each is stored under several). The level is
 * a DRM of version 11: sections, each with its own relocations, pointers
 * 64-bit (section << 22 | offset). Its terrain (section 1) has 16-byte
 * vertices (position, colour, bfloat16 UVs) and 20-byte faces (three vertex
 * indices). Which texture a face shows is in the render lists (sections 5
 * to 16): records {count, 1, texture id, 20, 200, ...} with that many
 * 16-bit indices behind them, local to the vertex group before them (a
 * count and that many vertex indices). Faces no list draws (Defiance draws
 * them some other way) take their neighbours' texture; those whose UVs
 * cover next to none of the image (a doorway's fill) get UVs laid out on
 * their own plane.
 *
 * The unit is the disc's cathy55 with its terrain replaced: vertices welded
 * by position, every face a texture entry of its own image (each texture
 * 4-bit, 16 colours by median cut, placed in cathy55's video-memory block,
 * which nothing else of the unit uses then), new BSP trees (the faces
 * never cut; each node's errors say how far its children cross its plane),
 * no portals, no objects, no intros but Raziel's start.
 *
 * editor/leveldump does the same in Python (newunit.strip, geometry.py,
 * newtex.py, bsp.py, intros.py); this is that, for this one level.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <limits.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "defiance_level.h"
#include "lost_levels.h"
#include "game_folders.h"
#include "proto_disc.h"

#define STEAM_FOLDER    "Legacy of Kain Defiance Remastered"
#define BIGFILE_NAME    "bigfile.x64.dat"
#define LEVEL_NAME      "CATHY56A"

/* Raziel's start: on the main floor ring, facing the middle. Its UniqueID
 * is one no unit uses (lost_levels.c, NEW_UNIQUE_ID: 6450-6467 are taken) */
#define RAZIEL_ID       6468
static const short raziel_at[3] = { 0, -3600, -2872 };

/* the level's and its texture pack's name hashes */
static const uint32_t level_hashes[] = { 0x0375d317, 0x08cc586d, 0x5d5a959f, 0x6f430211, 0x9f419ab6, 0xab4e41eb,
    0xb53bf051, 0xb8ea6a90, 0xfd6951eb };
static const uint32_t pack_hashes[] = { 0x16f7c913, 0x1d4e4269, 0x436104e1, 0x7178936f, 0x817a0bc8, 0xa6d1fbee,
    0xab00612f, 0xb575d095, 0xe352c095 };

#define VERTEX_CODE     0x34    /* a vertex colour's top byte: its triangles' GPU code (POLY_GT3) */
#define TEXTURE_ATTR    0x8000  /* the container's usual TextureFT3 attr */
#define LEAF_MAX        16
#define CANDIDATES      64
#define MAX_TEXELS      128
#define AREA_X          512

#define SIZEOF_TVERTEX  12
#define SIZEOF_TFACE    12
#define SIZEOF_NORMAL   6
#define SIZEOF_INTRO    0x4C
#define SIZEOF_MORPH    14
#define SIZEOF_TREE     0x24
#define SIZEOF_NODE     0x2C
#define SIZEOF_LEAF     0x30
#define CRM_HEADER      36

static char *err_text;
static size_t err_size;

static int fail(const char *format, ...)
{
    va_list ap;

    if ((err_text != NULL) && (err_size > 0))
    {
        va_start(ap, format);
        vsnprintf(err_text, err_size, format, ap);
        va_end(ap);
    }

    return 0;
}

static uint32_t rd32(const unsigned char *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t rd16(const unsigned char *p)
{
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint64_t rd64(const unsigned char *p)
{
    return (uint64_t)rd32(p) | ((uint64_t)rd32(p + 4) << 32);
}

static void wr32(unsigned char *p, uint32_t v)
{
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16);
    p[3] = (unsigned char)(v >> 24);
}

static void wr16(unsigned char *p, int v)
{
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
}

/* floor(v / 4096), as the GTE's >> 12 */
static int64_t shr12(int64_t v)
{
    return (v >= 0) ? (v >> 12) : -((-v + 4095) >> 12);
}

/* --- a small hash map: fixed-size keys to ints --- */

typedef struct
{
    unsigned char *keys;
    int *vals;
    unsigned char *used;
    int klen;
    int cap;
} KeyMap;

static int km_init(KeyMap *m, int klen, int most)
{
    m->klen = klen;
    m->cap = 64;

    while (m->cap < most * 2)
    {
        m->cap *= 2;
    }

    m->keys = (unsigned char *)malloc((size_t)m->cap * (size_t)klen);
    m->vals = (int *)malloc(sizeof(int) * (size_t)m->cap);
    m->used = (unsigned char *)calloc((size_t)m->cap, 1);

    return (m->keys != NULL) && (m->vals != NULL) && (m->used != NULL);
}

static void km_free(KeyMap *m)
{
    free(m->keys);
    free(m->vals);
    free(m->used);
    memset(m, 0, sizeof(*m));
}

/* the value's slot for `key`: NULL if absent and not `create` (a new slot is -1) */
static int *km_get(KeyMap *m, const void *key, int create)
{
    const unsigned char *k = (const unsigned char *)key;
    uint32_t h = 2166136261u;
    int i;

    for (i = 0; i < m->klen; i++)
    {
        h = (h ^ k[i]) * 16777619u;
    }

    for (i = (int)(h & (uint32_t)(m->cap - 1));; i = (i + 1) & (m->cap - 1))
    {
        if (!m->used[i])
        {
            if (!create)
            {
                return NULL;
            }

            m->used[i] = 1;
            memcpy(m->keys + (size_t)i * (size_t)m->klen, k, (size_t)m->klen);
            m->vals[i] = -1;
            return &m->vals[i];
        }

        if (memcmp(m->keys + (size_t)i * (size_t)m->klen, k, (size_t)m->klen) == 0)
        {
            return &m->vals[i];
        }
    }
}

/* --- reading the Defiance Remaster's bigfile --- */

typedef struct
{
    uint32_t size;
    uint64_t offset;
} BigEntry;

static int big_find(const unsigned char *table, uint32_t count, const uint32_t *hashes, int n, BigEntry *out)
{
    int k;

    for (k = 0; k < n; k++)
    {
        uint32_t lo = 0;
        uint32_t hi = count;

        while (lo < hi)
        {
            uint32_t mid = (lo + hi) / 2;
            uint32_t h = rd32(table + 4 * (size_t)mid);

            if (h == hashes[k])
            {
                const unsigned char *e = table + 4 * (size_t)count + 24 * (size_t)mid;

                out->size = rd32(e);
                out->offset = rd64(e + 8);
                return 1;
            }

            if (h < hashes[k])
            {
                lo = mid + 1;
            }
            else
            {
                hi = mid;
            }
        }
    }

    return 0;
}

static unsigned char *big_read(FILE *f, const BigEntry *e)
{
    unsigned char *data = (unsigned char *)malloc(e->size + 16);

    if ((data == NULL) || (_fseeki64(f, (__int64)e->offset, SEEK_SET) != 0) || (fread(data, 1, e->size, f) != e->size))
    {
        free(data);
        return NULL;
    }

    return data;
}

static int read_defiance(const char *folder, unsigned char **level, long *levelSize, unsigned char **pack,
    long *packSize)
{
    char path[MAX_PATH];
    unsigned char head[4];
    unsigned char *table;
    uint32_t count;
    BigEntry le;
    BigEntry pe;
    FILE *f;
    int ok;

    snprintf(path, sizeof(path), "%s\\" BIGFILE_NAME, folder);
    f = fopen(path, "rb");

    if ((f == NULL) || (fread(head, 1, 4, f) != 4))
    {
        if (f != NULL)
        {
            fclose(f);
        }

        return fail("Cannot read %s.", path);
    }

    count = rd32(head);
    table = (count < 1000000) ? (unsigned char *)malloc(28 * (size_t)count) : NULL;

    if ((table == NULL) || (fread(table, 28, count, f) != count))
    {
        free(table);
        fclose(f);
        return fail("%s has no file table.", path);
    }

    ok = big_find(table, count, level_hashes, (int)(sizeof(level_hashes) / sizeof(level_hashes[0])), &le) &&
        big_find(table, count, pack_hashes, (int)(sizeof(pack_hashes) / sizeof(pack_hashes[0])), &pe);
    free(table);

    if (!ok)
    {
        fclose(f);
        return fail("The Defiance Remaster's %s doesn't have the level " LEVEL_NAME " (Cathedral Pinnacle).",
            BIGFILE_NAME);
    }

    *level = big_read(f, &le);
    *pack = big_read(f, &pe);
    *levelSize = (long)le.size;
    *packSize = (long)pe.size;
    fclose(f);

    if ((*level == NULL) || (*pack == NULL))
    {
        return fail("Cannot read the level " LEVEL_NAME " from %s.", path);
    }

    return 1;
}

/* --- Defiance's DRM (version 11) --- */

#define MAX_SECTIONS    64

typedef struct
{
    const unsigned char *b;
    long size;
    int count;
    long data[MAX_SECTIONS];
    long length[MAX_SECTIONS];
} Drm11;

static int drm11_open(Drm11 *d, const unsigned char *b, long size)
{
    long o;
    int i;

    d->b = b;
    d->size = size;

    if ((size < 8) || (rd32(b) != 11))
    {
        return 0;
    }

    d->count = (int)rd32(b + 4);

    if ((d->count <= 0) || (d->count > MAX_SECTIONS) || (8 + 12 * d->count > size))
    {
        return 0;
    }

    o = (8 + 12 * d->count + 15) & ~15L;

    for (i = 0; i < d->count; i++)
    {
        uint32_t relocs;

        d->length[i] = (long)rd32(b + 8 + 12 * i);

        if (o + 4 > size)
        {
            return 0;
        }

        relocs = rd32(b + o);

        if (relocs > (uint32_t)(size / 4))
        {
            return 0;
        }

        d->data[i] = (o + 4 + 4 * (long)relocs + 15) & ~15L;

        if (d->data[i] + d->length[i] > size)
        {
            return 0;
        }

        o = (d->data[i] + d->length[i] + 15) & ~15L;
    }

    return 1;
}

/* where the pointer at section `s` + `off` points: its file offset, or -1 */
static long drm11_ptr(const Drm11 *d, int s, long off)
{
    uint64_t v;
    int ts;
    long to;

    if (off + 8 > d->length[s])
    {
        return -1;
    }

    v = rd64(d->b + d->data[s] + off);
    ts = (int)(v >> 22);
    to = (long)(v & 0x3FFFFF);

    if ((ts >= d->count) || (to >= d->length[ts]))
    {
        return -1;
    }

    return d->data[ts] + to;
}

/* --- the level's terrain --- */

typedef struct
{
    short p[3];
    unsigned char rgb[3];
    float uv[2];
} DVertex;

typedef struct
{
    int nv;
    int nf;
    DVertex *v;
    int (*f)[3];
    int *pos;           /* each vertex's position, numbered (welded) */
    int positions;
    int *tex;           /* the face's texture id, -1 */
    unsigned char *listed;  /* a render list draws the face */
} Level;

static float bf16(uint16_t h)
{
    uint32_t w = (uint32_t)h << 16;
    float f;

    memcpy(&f, &w, sizeof(f));
    return f;
}

static int read_terrain(const Drm11 *d, Level *L)
{
    const unsigned char *t;
    long vl;
    long fl;
    KeyMap pm;
    int i;

    if ((d->count < 5) || (d->length[1] < 0x30))
    {
        return 0;
    }

    t = d->b + d->data[1];
    L->nv = (int)rd32(t + 0x10);
    L->nf = (int)rd32(t + 0x14);
    vl = drm11_ptr(d, 1, 0x20);
    fl = drm11_ptr(d, 1, 0x28);

    if ((L->nv <= 0) || (L->nv > 65535) || (L->nf <= 0) || (L->nf > 65535) || (vl < 0) || (fl < 0) ||
        (vl + 16L * L->nv > d->size) || (fl + 20L * L->nf > d->size))
    {
        return 0;
    }

    L->v = (DVertex *)malloc(sizeof(DVertex) * (size_t)L->nv);
    L->f = (int (*)[3])malloc(sizeof(int) * 3 * (size_t)L->nf);
    L->pos = (int *)malloc(sizeof(int) * (size_t)L->nv);
    L->tex = (int *)malloc(sizeof(int) * (size_t)L->nf);
    L->listed = (unsigned char *)calloc((size_t)L->nf, 1);

    if ((L->v == NULL) || (L->f == NULL) || (L->pos == NULL) || (L->tex == NULL) || (L->listed == NULL) ||
        !km_init(&pm, 6, L->nv))
    {
        return 0;
    }

    for (i = 0; i < L->nv; i++)
    {
        const unsigned char *p = d->b + vl + 16 * i;
        int *slot;

        L->v[i].p[0] = (short)rd16(p);
        L->v[i].p[1] = (short)rd16(p + 2);
        L->v[i].p[2] = (short)rd16(p + 4);
        L->v[i].rgb[0] = p[8];
        L->v[i].rgb[1] = p[9];
        L->v[i].rgb[2] = p[10];
        L->v[i].uv[0] = bf16(rd16(p + 12));
        L->v[i].uv[1] = bf16(rd16(p + 14));
        slot = km_get(&pm, L->v[i].p, 1);

        if (*slot < 0)
        {
            *slot = L->positions++;
        }

        L->pos[i] = *slot;
    }

    km_free(&pm);

    for (i = 0; i < L->nf; i++)
    {
        int k;

        for (k = 0; k < 3; k++)
        {
            uint32_t v = rd32(d->b + fl + 20 * i + 4 * k);

            if (v >= (uint32_t)L->nv)
            {
                return 0;
            }

            L->f[i][k] = (int)v;
        }

        L->tex[i] = -1;
    }

    return 1;
}

static void free_level(Level *L)
{
    free(L->v);
    free(L->f);
    free(L->pos);
    free(L->tex);
    free(L->listed);
}

/* --- which texture each face shows --- */

typedef struct
{
    int tid[8];
    int count[8];
    int n;
} TexCount;

static void sort3(int k[3])
{
    int t;

    if (k[0] > k[1]) { t = k[0]; k[0] = k[1]; k[1] = t; }
    if (k[1] > k[2]) { t = k[1]; k[1] = k[2]; k[2] = t; }
    if (k[0] > k[1]) { t = k[0]; k[0] = k[1]; k[1] = t; }
}

static void count_tex(TexCount *c, int tid)
{
    int i;

    for (i = 0; i < c->n; i++)
    {
        if (c->tid[i] == tid)
        {
            c->count[i]++;
            return;
        }
    }

    if (c->n < 8)
    {
        c->tid[c->n] = tid;
        c->count[c->n] = 1;
        c->n++;
    }
}

/* the faces a list of triangles (vertex indices) draws, into `hits` */
static int triangles_hit(KeyMap *faces, const int *idx, int n, int *hits)
{
    int count = 0;
    int k;

    for (k = 0; k + 2 < n; k += 3)
    {
        int key[3] = { idx[k], idx[k + 1], idx[k + 2] };
        int *slot;

        sort3(key);
        slot = km_get(faces, key, 0);

        if (slot != NULL)
        {
            hits[count++] = *slot;
        }
    }

    return count;
}

static int assign_textures(const Drm11 *d, Level *L, int tidMin, int tidMax)
{
    KeyMap faces;
    TexCount *counts = (TexCount *)calloc((size_t)L->nf, sizeof(TexCount));
    int *raw = (int *)malloc(sizeof(int) * 65536);
    int *mapped = (int *)malloc(sizeof(int) * 65536);
    int *hitsRaw = (int *)malloc(sizeof(int) * 21846);
    int *hitsMapped = (int *)malloc(sizeof(int) * 21846);
    long *recs = NULL;
    long *groups = NULL;
    int s;
    int i;

    if ((counts == NULL) || (raw == NULL) || (mapped == NULL) || (hitsRaw == NULL) || (hitsMapped == NULL) ||
        !km_init(&faces, 12, L->nf))
    {
        free(counts); free(raw); free(mapped); free(hitsRaw); free(hitsMapped);
        return 0;
    }

    for (i = 0; i < L->nf; i++)
    {
        int key[3] = { L->f[i][0], L->f[i][1], L->f[i][2] };

        sort3(key);
        *km_get(&faces, key, 1) = i;        /* the last face of three vertices, as a dict */
    }

    for (s = 5; (s <= 16) && (s < d->count); s++)
    {
        const unsigned char *b = d->b + d->data[s];
        long size = d->length[s];
        int recCount = 0;
        int groupCount = 0;
        long o;
        long g;
        int r;

        free(recs);
        free(groups);
        recs = (long *)malloc(sizeof(long) * (size_t)(size / 8 + 1));
        groups = (long *)malloc(sizeof(long) * (size_t)(size / 4 + 1));

        if ((recs == NULL) || (groups == NULL))
        {
            break;
        }

        /* the records: {n, 1, texture id, 20, 200} */
        for (o = 0; o < size - 0x20; o += 8)
        {
            uint32_t n = rd32(b + o);
            int tid = rd16(b + o + 8);

            if ((rd32(b + o + 4) == 1) && (tid >= tidMin) && (tid <= tidMax) && (rd16(b + o + 10) == 20) &&
                (rd32(b + o + 12) == 200) && (n > 0) && (n % 3 == 0) && (n < 65536) &&
                (o + 0x20 + 2 * (long)n <= size))
            {
                recs[recCount++] = o;
            }
        }

        /* the vertex groups: a count and that many indices, then a record */
        for (g = 0; g < size - 8; g += 4)
        {
            uint32_t n = rd32(b + g);
            long q;
            int lo = 0;
            int hi = recCount;

            if ((n < 3) || (n > 4000) || (g + 4 + 2 * (long)n > size))
            {
                continue;
            }

            q = (g + 4 + 2 * (long)n + 7) & ~7L;

            while (lo < hi)
            {
                int mid = (lo + hi) / 2;

                if (recs[mid] < q)
                {
                    lo = mid + 1;
                }
                else
                {
                    hi = mid;
                }
            }

            if ((lo < recCount) && (recs[lo] == q))
            {
                uint32_t k;
                int ok = 1;

                for (k = 0; k < n; k++)
                {
                    if (rd16(b + g + 4 + 2 * k) >= L->nv)
                    {
                        ok = 0;
                        break;
                    }
                }

                if (ok)
                {
                    groups[groupCount++] = g;
                }
            }
        }

        for (r = 0; r < recCount; r++)
        {
            long ro = recs[r];
            int n = (int)rd32(b + ro);
            int tid = rd16(b + ro + 8);
            int most = 0;
            int nr;
            int nm = -1;
            int k;
            const int *best;
            int bestCount;

            for (k = 0; k < n; k++)
            {
                raw[k] = rd16(b + ro + 0x20 + 2 * k);

                if (raw[k] > most)
                {
                    most = raw[k];
                }
            }

            nr = triangles_hit(&faces, raw, n, hitsRaw);

            /* through the group before it, if its indices fit it */
            {
                int gi = -1;
                int lo = 0;
                int hi = groupCount;

                while (lo < hi)
                {
                    int mid = (lo + hi) / 2;

                    if (groups[mid] < ro)
                    {
                        lo = mid + 1;
                    }
                    else
                    {
                        hi = mid;
                    }
                }

                gi = lo - 1;

                if ((gi >= 0) && (most < (int)rd32(b + groups[gi])))
                {
                    for (k = 0; k < n; k++)
                    {
                        mapped[k] = rd16(b + groups[gi] + 4 + 2 * raw[k]);
                    }

                    nm = triangles_hit(&faces, mapped, n, hitsMapped);
                }
            }

            if ((nm >= 0) && (nm >= nr))
            {
                best = hitsMapped;
                bestCount = nm;
            }
            else
            {
                best = hitsRaw;
                bestCount = nr;
            }

            for (k = 0; k < bestCount; k++)
            {
                count_tex(&counts[best[k]], tid);
            }
        }
    }

    for (i = 0; i < L->nf; i++)
    {
        int k;
        int b = -1;

        for (k = 0; k < counts[i].n; k++)
        {
            if ((b < 0) || (counts[i].count[k] > counts[i].count[b]))
            {
                b = k;
            }
        }

        if (b >= 0)
        {
            L->tex[i] = counts[i].tid[b];
            L->listed[i] = 1;
        }
    }

    km_free(&faces);
    free(counts); free(raw); free(mapped); free(hitsRaw); free(hitsMapped); free(recs); free(groups);
    return 1;
}

/* --- the faces no render list draws --- */

typedef struct
{
    uint64_t key;
    int face;
} KeyFace;

static int compare_keyface(const void *a, const void *b)
{
    const KeyFace *x = (const KeyFace *)a;
    const KeyFace *y = (const KeyFace *)b;

    if (x->key != y->key)
    {
        return (x->key < y->key) ? -1 : 1;
    }

    return x->face - y->face;
}

static void face_normal_d(const short a[3], const short b[3], const short c[3], double n[3])
{
    double u[3];
    double w[3];
    double l;
    int k;

    for (k = 0; k < 3; k++)
    {
        u[k] = (double)(b[k] - a[k]);
        w[k] = (double)(c[k] - a[k]);
    }

    n[0] = u[1] * w[2] - u[2] * w[1];
    n[1] = u[2] * w[0] - u[0] * w[2];
    n[2] = u[0] * w[1] - u[1] * w[0];
    l = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);

    if (l == 0.0)
    {
        l = 1.0;
    }

    for (k = 0; k < 3; k++)
    {
        n[k] /= l;
    }
}

/* the faces of `keys` (sorted) with that key */
static void keyed_faces(const KeyFace *keys, int n, uint64_t key, int *out, int *count, int max)
{
    int lo = 0;
    int hi = n;

    while (lo < hi)
    {
        int mid = (lo + hi) / 2;

        if (keys[mid].key < key)
        {
            lo = mid + 1;
        }
        else
        {
            hi = mid;
        }
    }

    for (; (lo < n) && (keys[lo].key == key) && (*count < max); lo++)
    {
        int j;

        for (j = 0; j < *count; j++)
        {
            if (out[j] == keys[lo].face)
            {
                break;
            }
        }

        if (j == *count)
        {
            out[(*count)++] = keys[lo].face;
        }
    }
}

static uint64_t edge_key(int a, int b)
{
    return (a < b) ? (((uint64_t)a << 32) | (uint32_t)b) : (((uint64_t)b << 32) | (uint32_t)a);
}

static int fill_textures(Level *L)
{
    int nf = L->nf;
    double (*nrm)[3] = (double (*)[3])malloc(sizeof(double) * 3 * (size_t)nf);
    KeyFace *edges = (KeyFace *)malloc(sizeof(KeyFace) * 3 * (size_t)nf);
    KeyFace *corners = (KeyFace *)malloc(sizeof(KeyFace) * 3 * (size_t)nf);
    int *added = (int *)malloc(sizeof(int) * (size_t)nf);
    int *parent = (int *)malloc(sizeof(int) * (size_t)nf);
    int nearby[256];
    int i;
    int pass;

    if ((nrm == NULL) || (edges == NULL) || (corners == NULL) || (added == NULL) || (parent == NULL))
    {
        free(nrm); free(edges); free(corners); free(added); free(parent);
        return 0;
    }

    for (i = 0; i < nf; i++)
    {
        int k;

        face_normal_d(L->v[L->f[i][0]].p, L->v[L->f[i][1]].p, L->v[L->f[i][2]].p, nrm[i]);

        for (k = 0; k < 3; k++)
        {
            edges[3 * i + k].key = edge_key(L->pos[L->f[i][k]], L->pos[L->f[i][(k + 1) % 3]]);
            edges[3 * i + k].face = i;
            corners[3 * i + k].key = (uint64_t)L->pos[L->f[i][k]];
            corners[3 * i + k].face = i;
        }
    }

    qsort(edges, 3 * (size_t)nf, sizeof(KeyFace), compare_keyface);
    qsort(corners, 3 * (size_t)nf, sizeof(KeyFace), compare_keyface);

    /* neighbours facing within ~45 degrees along an edge, then at a corner,
     * then any at a corner; each pass until nothing changes */
    for (pass = 0; pass < 3; pass++)
    {
        double minDot = (pass < 2) ? 0.7 : -2.0;

        for (;;)
        {
            int changed = 0;

            for (i = 0; i < nf; i++)
            {
                TexCount c;
                int count = 0;
                int k;
                int j;

                added[i] = -1;

                if (L->tex[i] >= 0)
                {
                    continue;
                }

                for (k = 0; k < 3; k++)
                {
                    if (pass == 0)
                    {
                        keyed_faces(edges, 3 * nf, edge_key(L->pos[L->f[i][k]], L->pos[L->f[i][(k + 1) % 3]]),
                            nearby, &count, 256);
                    }
                    else
                    {
                        keyed_faces(corners, 3 * nf, (uint64_t)L->pos[L->f[i][k]], nearby, &count, 256);
                    }
                }

                c.n = 0;

                for (j = 0; j < count; j++)
                {
                    int o = nearby[j];

                    if ((o != i) && (L->tex[o] >= 0) &&
                        (nrm[i][0] * nrm[o][0] + nrm[i][1] * nrm[o][1] + nrm[i][2] * nrm[o][2] >= minDot))
                    {
                        count_tex(&c, L->tex[o]);
                    }
                }

                if (c.n > 0)
                {
                    int b = 0;

                    for (k = 1; k < c.n; k++)
                    {
                        if (c.count[k] > c.count[b])
                        {
                            b = k;
                        }
                    }

                    added[i] = c.tid[b];
                    changed = 1;
                }
            }

            if (!changed)
            {
                break;
            }

            for (i = 0; i < nf; i++)
            {
                if (added[i] >= 0)
                {
                    L->tex[i] = added[i];
                }
            }
        }
    }

    /* islands touching no textured face: the nearest textured face facing
     * the same way (the faces textured now) */
    {
        double (*cen)[3] = (double (*)[3])malloc(sizeof(double) * 3 * (size_t)nf);
        unsigned char *done = (unsigned char *)malloc((size_t)nf);

        if ((cen == NULL) || (done == NULL))
        {
            free(cen); free(done); free(nrm); free(edges); free(corners); free(added); free(parent);
            return 0;
        }

        for (i = 0; i < nf; i++)
        {
            int k;

            for (k = 0; k < 3; k++)
            {
                cen[i][k] = (L->v[L->f[i][0]].p[k] + L->v[L->f[i][1]].p[k] + L->v[L->f[i][2]].p[k]) / 3.0;
            }

            done[i] = L->tex[i] >= 0;
        }

        for (i = 0; i < nf; i++)
        {
            int pick;

            if (L->tex[i] >= 0)
            {
                continue;
            }

            for (pick = 0; pick < 2; pick++)
            {
                int best = -1;
                double bestD = 0.0;
                int j;

                for (j = 0; j < nf; j++)
                {
                    double dd;

                    if (!done[j] ||
                        ((pick == 0) && (nrm[i][0] * nrm[j][0] + nrm[i][1] * nrm[j][1] + nrm[i][2] * nrm[j][2] < 0.7)))
                    {
                        continue;
                    }

                    dd = (cen[i][0] - cen[j][0]) * (cen[i][0] - cen[j][0]) + (cen[i][1] - cen[j][1]) * (cen[i][1] - cen[j][1]) +
                        (cen[i][2] - cen[j][2]) * (cen[i][2] - cen[j][2]);

                    if ((best < 0) || (dd < bestD))
                    {
                        best = j;
                        bestD = dd;
                    }
                }

                if (best >= 0)
                {
                    L->tex[i] = L->tex[best];
                    break;
                }
            }
        }

        free(cen);
        free(done);
    }

    /* one texture to each connected piece of them (a doorway's fill is one surface) */
    {
        int *first = (int *)malloc(sizeof(int) * (size_t)L->positions);

        if (first == NULL)
        {
            free(nrm); free(edges); free(corners); free(added); free(parent);
            return 0;
        }

        for (i = 0; i < L->positions; i++)
        {
            first[i] = -1;
        }

        for (i = 0; i < nf; i++)
        {
            parent[i] = i;
        }

        for (i = 0; i < nf; i++)
        {
            int k;

            if (L->listed[i])
            {
                continue;
            }

            for (k = 0; k < 3; k++)
            {
                int p = L->pos[L->f[i][k]];

                if (first[p] < 0)
                {
                    first[p] = i;
                }
                else
                {
                    int a = first[p];
                    int b = i;

                    while (parent[a] != a) a = parent[a] = parent[parent[a]];
                    while (parent[b] != b) b = parent[b] = parent[parent[b]];

                    if (a != b)
                    {
                        if (a < b) parent[b] = a; else parent[a] = b;
                    }
                }
            }
        }

        free(first);

        for (i = 0; i < nf; i++)
        {
            TexCount c;
            int j;
            int k;
            int b = 0;
            int root;

            if (L->listed[i] || (parent[i] != i))
            {
                continue;
            }

            /* a root: the piece's faces are those whose root it is */
            c.n = 0;

            for (j = i; j < nf; j++)
            {
                if (L->listed[j])
                {
                    continue;
                }

                root = j;

                while (parent[root] != root) root = parent[root];

                if (root == i)
                {
                    count_tex(&c, L->tex[j]);
                }
            }

            for (k = 1; k < c.n; k++)
            {
                if (c.count[k] > c.count[b])
                {
                    b = k;
                }
            }

            for (j = i; (j < nf) && (c.n > 0); j++)
            {
                if (L->listed[j])
                {
                    continue;
                }

                root = j;

                while (parent[root] != root) root = parent[root];

                if (root == i)
                {
                    L->tex[j] = c.tid[b];
                }
            }
        }
    }

    free(nrm); free(edges); free(corners); free(added); free(parent);

    for (i = 0; i < nf; i++)
    {
        if (L->tex[i] < 0)
        {
            return 0;
        }
    }

    return 1;
}

/* the face's UVs: its own, or for a face no list draws whose UVs cover next
 * to none of the image, laid out on its plane over the whole image */
static void face_uvs(const Level *L, int fi, double uv[3][2])
{
    const DVertex *v[3] = { &L->v[L->f[fi][0]], &L->v[L->f[fi][1]], &L->v[L->f[fi][2]] };
    double area;
    long long e1[3];
    long long e2[3];
    long long n[3];
    int drop = 0;
    int ax[2];
    int k;
    int m = 0;
    double lo[2];
    double span[2];

    for (k = 0; k < 3; k++)
    {
        uv[k][0] = v[k]->uv[0];
        uv[k][1] = v[k]->uv[1];
    }

    if (L->listed[fi])
    {
        return;
    }

    area = fabs((uv[1][0] - uv[0][0]) * (uv[2][1] - uv[0][1]) - (uv[1][1] - uv[0][1]) * (uv[2][0] - uv[0][0]));

    if (area >= 0.5)
    {
        return;
    }

    for (k = 0; k < 3; k++)
    {
        e1[k] = v[1]->p[k] - v[0]->p[k];
        e2[k] = v[2]->p[k] - v[0]->p[k];
    }

    n[0] = llabs(e1[1] * e2[2] - e1[2] * e2[1]);
    n[1] = llabs(e1[2] * e2[0] - e1[0] * e2[2]);
    n[2] = llabs(e1[0] * e2[1] - e1[1] * e2[0]);

    for (k = 1; k < 3; k++)
    {
        if (n[k] > n[drop])
        {
            drop = k;
        }
    }

    for (k = 0; k < 3; k++)
    {
        if (k != drop)
        {
            ax[m++] = k;
        }
    }

    for (m = 0; m < 2; m++)
    {
        double hi = v[0]->p[ax[m]];

        lo[m] = v[0]->p[ax[m]];

        for (k = 1; k < 3; k++)
        {
            if (v[k]->p[ax[m]] < lo[m]) lo[m] = v[k]->p[ax[m]];
            if (v[k]->p[ax[m]] > hi) hi = v[k]->p[ax[m]];
        }

        span[m] = (hi - lo[m] > 1.0) ? (hi - lo[m]) : 1.0;
    }

    for (k = 0; k < 3; k++)
    {
        uv[k][0] = (v[k]->p[ax[0]] - lo[0]) / span[0];
        uv[k][1] = (v[k]->p[ax[1]] - lo[1]) / span[1];
    }
}

/* --- the texture pack: DXT1 images --- */

typedef struct
{
    int id;
    int w;
    int h;
    const unsigned char *data;
} PackImage;

typedef struct
{
    PackImage *images;
    int count;
} Pack;

static int read_pack(const unsigned char *p, long size, Pack *pk)
{
    uint32_t n;
    long o = 32;
    uint32_t i;

    if (size < 32)
    {
        return 0;
    }

    n = rd32(p);

    if ((n == 0) || (n > 4096))
    {
        return 0;
    }

    pk->images = (PackImage *)calloc(n, sizeof(PackImage));
    pk->count = 0;

    if (pk->images == NULL)
    {
        return 0;
    }

    for (i = 0; i < n; i++)
    {
        uint32_t len;
        PackImage *im = &pk->images[pk->count];

        if (o + 16 > size)
        {
            return 0;
        }

        im->id = rd16(p + o);
        im->w = rd16(p + o + 4);
        im->h = rd16(p + o + 6);
        len = rd32(p + o + 8);

        if ((rd32(p + o + 12) != 6) || (im->w < 4) || (im->h < 4) || (im->w % 4) || (im->h % 4) ||
            (o + 16 + (long)len > size) || ((long)len < (long)(im->w / 4) * (im->h / 4) * 8))
        {
            return 0;       /* DXT1 only */
        }

        im->data = p + o + 16;
        o += 16 + (long)len;
        pk->count++;
    }

    return 1;
}

static void c565(int c, int out[3])
{
    out[0] = ((c >> 11) & 31) * 255 / 31;
    out[1] = ((c >> 5) & 63) * 255 / 63;
    out[2] = (c & 31) * 255 / 31;
}

/* RGBA, w*h*4 */
static unsigned char *dxt1(const PackImage *im)
{
    unsigned char *px = (unsigned char *)malloc((size_t)im->w * (size_t)im->h * 4);
    const unsigned char *d = im->data;
    int bx;
    int by;

    if (px == NULL)
    {
        return NULL;
    }

    for (by = 0; by < im->h; by += 4)
    {
        for (bx = 0; bx < im->w; bx += 4)
        {
            int c0 = rd16(d);
            int c1 = rd16(d + 2);
            uint32_t bits = rd32(d + 4);
            int a[3];
            int b[3];
            int pal[4][4];
            int k;
            int j;

            c565(c0, a);
            c565(c1, b);

            for (k = 0; k < 3; k++)
            {
                pal[0][k] = a[k];
                pal[1][k] = b[k];

                if (c0 > c1)
                {
                    pal[2][k] = (2 * a[k] + b[k]) / 3;
                    pal[3][k] = (a[k] + 2 * b[k]) / 3;
                }
                else
                {
                    pal[2][k] = (a[k] + b[k]) / 2;
                    pal[3][k] = 0;
                }
            }

            pal[0][3] = pal[1][3] = pal[2][3] = 255;
            pal[3][3] = (c0 > c1) ? 255 : 0;

            for (j = 0; j < 16; j++)
            {
                int c = (int)((bits >> (2 * j)) & 3);
                unsigned char *o = px + (((size_t)(by + j / 4) * (size_t)im->w) + (size_t)(bx + j % 4)) * 4;

                for (k = 0; k < 4; k++)
                {
                    o[k] = (unsigned char)pal[c][k];
                }
            }

            d += 8;
        }
    }

    return px;
}

/* --- 16 colours by median cut (newtex.median_cut) --- */

typedef struct
{
    int c[3];
    int w;
    int seq;
} Colour;

static int sort_axis;

static int compare_colour(const void *a, const void *b)
{
    const Colour *x = (const Colour *)a;
    const Colour *y = (const Colour *)b;

    if (x->c[sort_axis] != y->c[sort_axis])
    {
        return x->c[sort_axis] - y->c[sort_axis];
    }

    return x->seq - y->seq;     /* stable */
}

static void spread_of(const Colour *c, int lo, int hi, int *spread, int *axis)
{
    int k;

    *spread = 0;
    *axis = 0;

    for (k = 0; k < 3; k++)
    {
        int mn = 255;
        int mx = 0;
        int i;

        for (i = lo; i < hi; i++)
        {
            if (c[i].c[k] < mn) mn = c[i].c[k];
            if (c[i].c[k] > mx) mx = c[i].c[k];
        }

        if ((hi > lo) && (mx - mn > *spread))
        {
            *spread = mx - mn;
            *axis = k;
        }
    }
}

/* up to `n` colours (out[n][3]) for the distinct colours `c` with weights;
 * returns how many */
static int median_cut(Colour *c, int count, int n, int out[16][3])
{
    int box[16][2];
    int boxes = 1;
    int i;

    if (count <= n)
    {
        for (i = 0; i < count; i++)
        {
            memcpy(out[i], c[i].c, sizeof(out[i]));
        }

        return count;
    }

    box[0][0] = 0;
    box[0][1] = count;

    while (boxes < n)
    {
        int spread[16];
        int axis[16];
        int order[16];
        int b;
        int total = 0;
        int acc = 0;
        int cut;
        int lo;
        int hi;

        for (b = 0; b < boxes; b++)
        {
            spread_of(c, box[b][0], box[b][1], &spread[b], &axis[b]);
            order[b] = b;
        }

        /* the widest box first (stable) */
        for (b = 1; b < boxes; b++)
        {
            int j = b;
            int t = order[b];

            while ((j > 0) && (spread[order[j - 1]] < spread[t]))
            {
                order[j] = order[j - 1];
                j--;
            }

            order[j] = t;
        }

        {
            int sorted[16][2];

            for (b = 0; b < boxes; b++)
            {
                sorted[b][0] = box[order[b]][0];
                sorted[b][1] = box[order[b]][1];
            }

            memcpy(box, sorted, sizeof(sorted[0]) * (size_t)boxes);
        }

        lo = box[0][0];
        hi = box[0][1];

        if ((spread[order[0]] == 0) || (hi - lo < 2))
        {
            break;
        }

        for (i = lo; i < hi; i++)
        {
            c[i].seq = i;
            total += c[i].w;
        }

        sort_axis = axis[order[0]];
        qsort(c + lo, (size_t)(hi - lo), sizeof(Colour), compare_colour);
        cut = 1;

        for (i = lo; i < hi - 1; i++)
        {
            acc += c[i].w;
            cut = i - lo + 1;

            if (acc * 2 >= total)
            {
                break;
            }
        }

        memmove(&box[2], &box[1], sizeof(box[0]) * (size_t)(boxes - 1));
        box[0][1] = lo + cut;
        box[1][0] = lo + cut;
        box[1][1] = hi;
        boxes++;
    }

    for (i = 0; i < boxes; i++)
    {
        long long sum[3] = { 0, 0, 0 };
        long long tw = 0;
        int j;
        int k;

        for (j = box[i][0]; j < box[i][1]; j++)
        {
            for (k = 0; k < 3; k++)
            {
                sum[k] += (long long)c[j].c[k] * c[j].w;
            }

            tw += c[j].w;
        }

        for (k = 0; k < 3; k++)
        {
            out[i][k] = (int)(sum[k] / tw);
        }
    }

    return boxes;
}

static int to_15bit(const int c[3])
{
    int v = (c[0] >> 3) | ((c[1] >> 3) << 5) | ((c[2] >> 3) << 10);

    return v ? v : 0x0421;      /* 0x0000 would be see-through */
}

/* --- placing images in the unit's video-memory block (newtex.ImagePlacer) --- */

typedef struct
{
    int bx, by, bw, bh;
    uint16_t *block;            /* bw x bh */
    unsigned char *used;
} Vram;

typedef struct
{
    int tpage;
    int clut;
    int u0;
    int v0;
    int w;
    int h;
} Placed;

static void vram_mark(Vram *v, int x, int y, int w, int h)
{
    int yy;
    int xx;

    for (yy = (y > v->by) ? y : v->by; (yy < y + h) && (yy < v->by + v->bh); yy++)
    {
        for (xx = (x > v->bx) ? x : v->bx; (xx < x + w) && (xx < v->bx + v->bw); xx++)
        {
            v->used[(yy - v->by) * v->bw + (xx - v->bx)] = 1;
        }
    }
}

static int vram_free(const Vram *v, int x, int y, int w, int h)
{
    int yy;
    int xx;

    if ((x < v->bx) || (y < v->by) || (x + w > v->bx + v->bw) || (y + h > v->by + v->bh))
    {
        return 0;
    }

    for (yy = y; yy < y + h; yy++)
    {
        for (xx = x; xx < x + w; xx++)
        {
            if (v->used[(yy - v->by) * v->bw + (xx - v->bx)])
            {
                return 0;
            }
        }
    }

    return 1;
}

static int image_spot(const Vram *v, int w, int h, int *xo, int *yo)
{
    int y;
    int x;

    for (y = v->by; y <= v->by + v->bh - h; y += 4)
    {
        for (x = v->bx; x <= v->bx + v->bw - w; x += 4)
        {
            if ((x / 64 != (x + w - 1) / 64) || (y / 256 != (y + h - 1) / 256))
            {
                continue;       /* inside one texture page */
            }

            if (vram_free(v, x, y, w, h))
            {
                *xo = x;
                *yo = y;
                return 1;
            }
        }
    }

    return 0;
}

static int palette_spot(const Vram *v, int *xo, int *yo)
{
    int y;
    int x;

    for (y = v->by; y < v->by + v->bh; y++)
    {
        for (x = v->bx - v->bx % 16; x <= v->bx + v->bw - 16; x += 16)
        {
            if ((x >= v->bx) && vram_free(v, x, y, 16, 1))
            {
                *xo = x;
                *yo = y;
                return 1;
            }
        }
    }

    return 0;
}

static int place_image(Vram *v, const PackImage *im, Placed *out)
{
    unsigned char *src = dxt1(im);
    unsigned char *img;
    double scale = (MAX_TEXELS / (double)((im->w > im->h) ? im->w : im->h) < 1.0) ?
        MAX_TEXELS / (double)((im->w > im->h) ? im->w : im->h) : 1.0;
    int tw = (int)(im->w * scale);
    int th = (int)(im->h * scale);
    int x = 0;
    int y = 0;
    int px;
    int py;
    int found = 0;
    Colour *colours;
    KeyMap seen;
    int count = 0;
    int transparent = 0;
    int pal[16][3];
    int palette[16];
    int n;
    int first;
    int i;

    if (src == NULL)
    {
        return 0;
    }

    if (tw < 4) tw = 4;
    if (th < 1) th = 1;

    while ((tw >= 4) && (th >= 1))
    {
        int tw4 = (tw + 3) / 4 * 4;

        if (image_spot(v, tw4 / 4, th, &x, &y))
        {
            tw = tw4;
            found = 1;
            break;
        }

        tw = tw * 3 / 4;
        th = th * 3 / 4;
    }

    if (!found)
    {
        free(src);
        return fail("No free video memory left in cathy56 for texture %04x.", im->id);
    }

    vram_mark(v, x, y, tw / 4, th);

    if (!palette_spot(v, &px, &py))
    {
        free(src);
        return fail("No free colour table left in cathy56 for texture %04x.", im->id);
    }

    /* box-filtered to tw x th */
    img = (unsigned char *)malloc((size_t)tw * (size_t)th * 4);
    colours = (Colour *)malloc(sizeof(Colour) * (size_t)tw * (size_t)th);

    if ((img == NULL) || (colours == NULL) || !km_init(&seen, 3, tw * th))
    {
        free(src); free(img); free(colours);
        return 0;
    }

    for (i = 0; i < tw * th; i++)
    {
        int ox = i % tw;
        int oy = i / tw;
        int y0 = oy * im->h / th;
        int y1 = ((oy + 1) * im->h / th > y0 + 1) ? (oy + 1) * im->h / th : y0 + 1;
        int x0 = ox * im->w / tw;
        int x1 = ((ox + 1) * im->w / tw > x0 + 1) ? (ox + 1) * im->w / tw : x0 + 1;
        int acc[4] = { 0, 0, 0, 0 };
        int m = 0;
        int yy;
        int xx;
        int k;

        for (yy = y0; yy < y1; yy++)
        {
            for (xx = x0; xx < x1; xx++)
            {
                for (k = 0; k < 4; k++)
                {
                    acc[k] += src[((size_t)yy * (size_t)im->w + (size_t)xx) * 4 + k];
                }

                m++;
            }
        }

        for (k = 0; k < 4; k++)
        {
            img[(size_t)i * 4 + k] = (unsigned char)(acc[k] / m);
        }

        if (img[(size_t)i * 4 + 3] < 128)
        {
            transparent = 1;
        }
        else
        {
            int *slot = km_get(&seen, img + (size_t)i * 4, 1);

            if (*slot < 0)
            {
                *slot = count;
                colours[count].c[0] = img[(size_t)i * 4];
                colours[count].c[1] = img[(size_t)i * 4 + 1];
                colours[count].c[2] = img[(size_t)i * 4 + 2];
                colours[count].w = 0;
                count++;
            }

            colours[*slot].w++;
        }
    }

    km_free(&seen);

    if (count == 0)
    {
        colours[0].c[0] = colours[0].c[1] = colours[0].c[2] = 0;
        colours[0].w = 1;
        count = 1;
    }

    n = median_cut(colours, count, transparent ? 15 : 16, pal);
    first = transparent ? 1 : 0;

    if (transparent)
    {
        palette[0] = 0;
    }

    for (i = 0; i < n; i++)
    {
        palette[first + i] = to_15bit(pal[i]);
    }

    for (i = first + n; i < 16; i++)
    {
        palette[i] = palette[i - 1];
    }

    for (i = 0; i < th; i++)
    {
        int col;

        for (col = 0; col < tw; col += 4)
        {
            int hw = 0;
            int k;

            for (k = 0; k < 4; k++)
            {
                const unsigned char *p = img + ((size_t)i * (size_t)tw + (size_t)(col + k)) * 4;
                int index = 0;

                if (p[3] >= 128)
                {
                    int best = 0;
                    long bestD = -1;
                    int j;

                    for (j = 0; j < n; j++)
                    {
                        long dd = (long)(pal[j][0] - p[0]) * (pal[j][0] - p[0]) + (long)(pal[j][1] - p[1]) * (pal[j][1] - p[1]) +
                            (long)(pal[j][2] - p[2]) * (pal[j][2] - p[2]);

                        if ((bestD < 0) || (dd < bestD))
                        {
                            best = j;
                            bestD = dd;
                        }
                    }

                    index = best + first;
                }

                hw |= index << (4 * k);
            }

            v->block[(y - v->by + i) * v->bw + (x - v->bx) + col / 4] = (uint16_t)hw;
        }
    }

    for (i = 0; i < 16; i++)
    {
        v->block[(py - v->by) * v->bw + (px - v->bx) + i] = (uint16_t)palette[i];
    }

    vram_mark(v, x, y, tw / 4, th);
    vram_mark(v, px, py, 16, 1);
    out->tpage = (x / 64) | ((y / 256) << 4);     /* 4-bit, no blending */
    out->clut = (px / 16) | (py << 6);
    out->u0 = (x - x / 64 * 64) * 4;
    out->v0 = y % 256;
    out->w = tw;
    out->h = th;
    free(src);
    free(img);
    free(colours);
    return 1;
}

/* --- the Soul Reaver unit's geometry --- */

typedef struct
{
    int p[3];
    int rgb[3];
} SVertex;

typedef struct
{
    int v[3];
    int normal;         /* signed index */
    int textoff;
} SFace;

typedef struct
{
    int nv;
    int nf;
    SVertex *v;
    SFace *f;
    unsigned char *entries;     /* TextureFT3s, 12 bytes each */
    int entryCount;
    short (*normals)[4];        /* x (0..8191), y, z, axis */
    int normalCount;
    int normalsBefore;
} Unit;

static int shade(int c)
{
    int v = (int)(24 + c * 0.42);

    return (v < 255) ? v : 255;
}

static int rgb15(int r, int g, int b)
{
    return (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10);
}

/* the normal list's index for a unit normal (edit.NormalPool.index) */
static int normal_index(Unit *u, KeyMap *lookup, const double n[3])
{
    short key[4];
    int comp[3];
    int axis = 0;
    int sign = 1;
    int *slot;
    int k;

    for (k = 0; k < 3; k++)
    {
        comp[k] = (int)nearbyint(n[k] * 4096.0);
    }

    for (k = 1; k < 3; k++)
    {
        if (fabs(n[k]) > fabs(n[axis]))
        {
            axis = k;
        }
    }

    if (comp[0] < 0)
    {
        comp[0] = -comp[0];
        comp[1] = -comp[1];
        comp[2] = -comp[2];
        sign = -1;
    }

    key[0] = (short)comp[0];
    key[1] = (short)comp[1];
    key[2] = (short)comp[2];
    key[3] = (short)axis;
    slot = km_get(lookup, key, 0);

    if (slot != NULL)
    {
        return sign * *slot;
    }

    if (comp[0] == 0)
    {
        short neg[4] = { 0, (short)-comp[1], (short)-comp[2], (short)axis };

        slot = km_get(lookup, neg, 0);

        if (slot != NULL)
        {
            return -sign * *slot;
        }
    }

    memcpy(u->normals[u->normalCount], key, sizeof(key));
    *km_get(lookup, key, 1) = u->normalCount;

    return sign * u->normalCount++;
}

/* --- the BSP compiler (bsp.Compiler) --- */

typedef struct CNode
{
    int leaf;
    int plane[4];
    struct CNode *front;
    struct CNode *back;
    int *faces;         /* every face below */
    int n;
} CNode;

typedef struct
{
    const Unit *u;
    double (*centroid)[3];
    double (*normal)[3];
    unsigned char *hasNormal;
    uint32_t rng;
    int failed;
} Compiler;

static uint32_t next_random(Compiler *c)
{
    c->rng ^= c->rng << 13;
    c->rng ^= c->rng >> 17;
    c->rng ^= c->rng << 5;
    return c->rng;
}

static void quantise_plane(const double n[3], const int p[3], int plane[4])
{
    int k;

    for (k = 0; k < 3; k++)
    {
        int v = (int)nearbyint(n[k] * 4096.0);

        plane[k] = (v < -32768) ? -32768 : ((v > 32767) ? 32767 : v);
    }

    plane[3] = (int)shr12((int64_t)plane[0] * p[0] + (int64_t)plane[1] * p[1] + (int64_t)plane[2] * p[2]);
}

static int plane_dist(const int plane[4], const int p[3])
{
    return (int)(shr12((int64_t)plane[0] * p[0] + (int64_t)plane[1] * p[1] + (int64_t)plane[2] * p[2]) - plane[3]);
}

/* front/back counts and straddlers; with `front`/`back`, the lists */
static void classify(Compiler *c, const int plane[4], const int *ids, int n, int *nf, int *nb, int *straddle, int *front,
    int *back)
{
    int i;

    *nf = *nb = *straddle = 0;

    for (i = 0; i < n; i++)
    {
        const SFace *f = &c->u->f[ids[i]];
        int lo = 0;
        int hi = 0;
        int k;
        int isFront;

        for (k = 0; k < 3; k++)
        {
            int d = plane_dist(plane, c->u->v[f->v[k]].p);

            if ((k == 0) || (d < lo)) lo = d;
            if ((k == 0) || (d > hi)) hi = d;
        }

        if (lo >= 0)
        {
            isFront = 1;
        }
        else if (hi <= 0)
        {
            isFront = 0;
        }
        else
        {
            const double *cen = c->centroid[ids[i]];

            (*straddle)++;
            isFront = (plane[0] * cen[0] + plane[1] * cen[1] + plane[2] * cen[2]) / 4096.0 - plane[3] >= 0;
        }

        if (isFront)
        {
            if (front != NULL) front[*nf] = ids[i];
            (*nf)++;
        }
        else
        {
            if (back != NULL) back[*nb] = ids[i];
            (*nb)++;
        }
    }
}

static int compare_double(const void *a, const void *b)
{
    double x = *(const double *)a;
    double y = *(const double *)b;

    return (x < y) ? -1 : ((x > y) ? 1 : 0);
}

static const Compiler *sort_compiler;
static int sort_k;

static int compare_by_centroid(const void *a, const void *b)
{
    int x = *(const int *)a;
    int y = *(const int *)b;
    double cx = sort_compiler->centroid[x][sort_k];
    double cy = sort_compiler->centroid[y][sort_k];

    if (cx != cy)
    {
        return (cx < cy) ? -1 : 1;
    }

    return x - y;
}

static CNode *build_node(Compiler *c, int *ids, int n)
{
    CNode *node = (CNode *)calloc(1, sizeof(CNode));
    int bestPlane[4];
    double bestScore = 0.0;
    int haveBest = 0;
    int planes[CANDIDATES + 3][4];
    int planeCount = 0;
    int *front;
    int *back;
    int nf;
    int nb;
    int straddle;
    int i;
    int k;

    if (node == NULL)
    {
        c->failed = 1;
        return NULL;
    }

    node->faces = (int *)malloc(sizeof(int) * (size_t)(n + 1));
    node->n = n;

    if (node->faces == NULL)
    {
        c->failed = 1;
        return node;
    }

    memcpy(node->faces, ids, sizeof(int) * (size_t)n);

    if (n <= LEAF_MAX)
    {
        node->leaf = 1;
        return node;
    }

    /* face planes of a sample of the faces */
    {
        int *sample = (int *)malloc(sizeof(int) * (size_t)n);
        int m = (n <= CANDIDATES) ? n : CANDIDATES;

        if (sample == NULL)
        {
            c->failed = 1;
            return node;
        }

        memcpy(sample, ids, sizeof(int) * (size_t)n);

        if (n > CANDIDATES)
        {
            for (i = 0; i < m; i++)
            {
                int j = i + (int)(next_random(c) % (uint32_t)(n - i));
                int t = sample[i];

                sample[i] = sample[j];
                sample[j] = t;
            }
        }

        for (i = 0; i < m; i++)
        {
            if (c->hasNormal[sample[i]])
            {
                quantise_plane(c->normal[sample[i]], c->u->v[c->u->f[sample[i]].v[0]].p, planes[planeCount++]);
            }
        }

        free(sample);
    }

    /* axis-aligned planes through the median centroid */
    {
        double *cs = (double *)malloc(sizeof(double) * (size_t)n);

        if (cs == NULL)
        {
            c->failed = 1;
            return node;
        }

        for (k = 0; k < 3; k++)
        {
            double axisN[3] = { 0.0, 0.0, 0.0 };
            int p[3] = { 0, 0, 0 };

            for (i = 0; i < n; i++)
            {
                cs[i] = c->centroid[ids[i]][k];
            }

            qsort(cs, (size_t)n, sizeof(double), compare_double);
            axisN[k] = 1.0;
            p[k] = (int)floor(cs[n / 2]);
            quantise_plane(axisN, p, planes[planeCount++]);
        }

        free(cs);
    }

    for (i = 0; i < planeCount; i++)
    {
        double score;
        double ratio;

        classify(c, planes[i], ids, n, &nf, &nb, &straddle, NULL, NULL);

        if ((nf == 0) || (nb == 0))
        {
            continue;
        }

        ratio = ((nf < nb) ? nf : nb) / (double)n;
        score = abs(nf - nb) / (double)n + 2.0 * straddle / n;

        if (ratio < 0.25)
        {
            score += 10.0;
        }

        if (!haveBest || (score < bestScore))
        {
            haveBest = 1;
            bestScore = score;
            memcpy(bestPlane, planes[i], sizeof(bestPlane));
        }
    }

    front = (int *)malloc(sizeof(int) * (size_t)n);
    back = (int *)malloc(sizeof(int) * (size_t)n);

    if ((front == NULL) || (back == NULL))
    {
        free(front);
        free(back);
        c->failed = 1;
        return node;
    }

    if (haveBest)
    {
        classify(c, bestPlane, ids, n, &nf, &nb, &straddle, front, back);
    }
    else
    {
        /* in half along the centroids' longest axis */
        int *order = (int *)malloc(sizeof(int) * (size_t)n);
        double axisN[3] = { 0.0, 0.0, 0.0 };
        int p[3] = { 0, 0, 0 };
        double ext = -1.0;
        int best = 0;
        int half = n / 2;

        if (order == NULL)
        {
            free(front);
            free(back);
            c->failed = 1;
            return node;
        }

        for (k = 0; k < 3; k++)
        {
            double lo = c->centroid[ids[0]][k];
            double hi = lo;

            for (i = 1; i < n; i++)
            {
                if (c->centroid[ids[i]][k] < lo) lo = c->centroid[ids[i]][k];
                if (c->centroid[ids[i]][k] > hi) hi = c->centroid[ids[i]][k];
            }

            if (hi - lo > ext)
            {
                ext = hi - lo;
                best = k;
            }
        }

        memcpy(order, ids, sizeof(int) * (size_t)n);
        sort_compiler = c;
        sort_k = best;
        qsort(order, (size_t)n, sizeof(int), compare_by_centroid);
        axisN[best] = 1.0;
        p[best] = (int)floor(c->centroid[order[half]][best]);
        quantise_plane(axisN, p, bestPlane);
        nf = n - half;
        nb = half;
        memcpy(front, order + half, sizeof(int) * (size_t)nf);
        memcpy(back, order, sizeof(int) * (size_t)nb);
        free(order);
    }

    memcpy(node->plane, bestPlane, sizeof(bestPlane));
    node->front = build_node(c, front, nf);
    node->back = build_node(c, back, nb);
    free(front);
    free(back);
    return node;
}

static void free_node(CNode *n)
{
    if (n == NULL)
    {
        return;
    }

    free_node(n->front);
    free_node(n->back);
    free(n->faces);
    free(n);
}

/* --- turning the tree into records (bsp.flatten) --- */

typedef struct
{
    unsigned char *nodes;       /* SIZEOF_NODE each */
    int nodeCount;
    unsigned char *leaves;      /* SIZEOF_LEAF each */
    int leafCount;
    int *leafFirst;             /* the leaf's first face in `order` */
    int *order;                 /* the faces leaf after leaf */
    int orderCount;
    int *frontRef;              /* per node: child refs, < 0 a leaf (-1 - index) */
    int *backRef;
    const Unit *u;
    int *stamp;
    int stampNow;
    int (*pts)[3];
} Flat;

/* the distinct vertices of `faces` into f->pts; their count */
static int face_points(Flat *f, const int *faces, int n)
{
    int count = 0;
    int i;
    int k;

    f->stampNow++;

    for (i = 0; i < n; i++)
    {
        for (k = 0; k < 3; k++)
        {
            int v = f->u->f[faces[i]].v[k];

            if (f->stamp[v] != f->stampNow)
            {
                f->stamp[v] = f->stampNow;
                memcpy(f->pts[count++], f->u->v[v].p, sizeof(f->pts[0]));
            }
        }
    }

    return count;
}

static double dist3(const double a[3], const int b[3])
{
    double x = a[0] - b[0];
    double y = a[1] - b[1];
    double z = a[2] - b[2];

    return sqrt(x * x + y * y + z * z);
}

/* edit.bounding_sphere: Ritter's, then the radius made tight around the rounded centre */
static void bounding_sphere(int (*pts)[3], int n, int out[4])
{
    double x[3];
    double c[3];
    double r;
    double farthest = -1.0;
    double m = 0.0;
    int y = 0;
    int z = 0;
    int i;
    int k;

    for (k = 0; k < 3; k++)
    {
        x[k] = pts[0][k];
    }

    for (i = 0; i < n; i++)
    {
        double d = dist3(x, pts[i]);

        if (d > farthest)
        {
            farthest = d;
            y = i;
        }
    }

    for (k = 0; k < 3; k++)
    {
        x[k] = pts[y][k];
    }

    farthest = -1.0;

    for (i = 0; i < n; i++)
    {
        double d = dist3(x, pts[i]);

        if (d > farthest)
        {
            farthest = d;
            z = i;
        }
    }

    for (k = 0; k < 3; k++)
    {
        c[k] = (pts[y][k] + pts[z][k]) / 2.0;
    }

    r = farthest / 2.0;

    for (i = 0; i < n; i++)
    {
        double d = dist3(c, pts[i]);

        if (d > r)
        {
            double nr = (r + d) / 2.0;

            for (k = 0; k < 3; k++)
            {
                c[k] = c[k] + (pts[i][k] - c[k]) * (nr - r) / d;
            }

            r = nr;
        }
    }

    for (k = 0; k < 3; k++)
    {
        out[k] = (int)nearbyint(c[k]);
        c[k] = out[k];
    }

    for (i = 0; i < n; i++)
    {
        double d = dist3(c, pts[i]);

        if (d > m)
        {
            m = d;
        }
    }

    out[3] = (int)ceil(m);

    if (out[3] > 0xFFFF)
    {
        out[3] = 0xFFFF;
    }
}

static void put_sphere(unsigned char *p, const int s[4])
{
    wr16(p, s[0]);
    wr16(p + 2, s[1]);
    wr16(p + 4, s[2]);
    wr16(p + 6, s[3]);
}

static int flatten(Flat *f, const CNode *n)
{
    int count;
    int sphere[4];

    if (n->leaf)
    {
        unsigned char *rec = f->leaves + (size_t)f->leafCount * SIZEOF_LEAF;
        int lo[3];
        int hi[3];
        int i;
        int k;

        memset(rec, 0, SIZEOF_LEAF);
        f->leafFirst[f->leafCount] = f->orderCount;
        memcpy(f->order + f->orderCount, n->faces, sizeof(int) * (size_t)n->n);
        f->orderCount += n->n;
        count = face_points(f, n->faces, n->n);

        if (count > 0)
        {
            bounding_sphere(f->pts, count, sphere);

            for (k = 0; k < 3; k++)
            {
                lo[k] = hi[k] = f->pts[0][k];

                for (i = 1; i < count; i++)
                {
                    if (f->pts[i][k] < lo[k]) lo[k] = f->pts[i][k];
                    if (f->pts[i][k] > hi[k]) hi[k] = f->pts[i][k];
                }
            }

            put_sphere(rec, sphere);
            wr16(rec + 12, n->n);

            for (k = 0; k < 3; k++)
            {
                wr16(rec + 16 + 2 * k, lo[k]);
                wr16(rec + 22 + 2 * k, hi[k]);
                wr16(rec + 28 + 2 * k, lo[k]);      /* spectral: the same, nothing morphs */
                wr16(rec + 34 + 2 * k, hi[k]);
            }

            put_sphere(rec + 40, sphere);
        }

        wr16(rec + 14, 0x2);
        return -1 - f->leafCount++;
    }

    {
        int idx = f->nodeCount++;
        unsigned char *rec;
        int fe = 0;
        int be = 0;
        int i;
        int k;

        f->frontRef[idx] = flatten(f, n->front);
        f->backRef[idx] = flatten(f, n->back);
        rec = f->nodes + (size_t)idx * SIZEOF_NODE;
        memset(rec, 0, SIZEOF_NODE);

        /* how farthest the back's geometry crosses to the front, and the front's to the back */
        for (i = 0; i < n->back->n; i++)
        {
            for (k = 0; k < 3; k++)
            {
                int d = plane_dist(n->plane, f->u->v[f->u->f[n->back->faces[i]].v[k]].p);

                if (d > fe) fe = d;
            }
        }

        for (i = 0; i < n->front->n; i++)
        {
            for (k = 0; k < 3; k++)
            {
                int d = plane_dist(n->plane, f->u->v[f->u->f[n->front->faces[i]].v[k]].p);

                if (d < be) be = d;
            }
        }

        if (fe > 32767) fe = 32767;
        if (be < -32768) be = -32768;
        count = face_points(f, n->faces, n->n);
        bounding_sphere(f->pts, count, sphere);
        put_sphere(rec, sphere);
        wr16(rec + 8, n->plane[0]);
        wr16(rec + 10, n->plane[1]);
        wr16(rec + 12, n->plane[2]);
        wr16(rec + 14, 0x1);
        wr32(rec + 16, (uint32_t)n->plane[3]);
        put_sphere(rec + 28, sphere);
        wr16(rec + 36, fe);         /* spectral, then material: the same */
        wr16(rec + 38, be);
        wr16(rec + 40, fe);
        wr16(rec + 42, be);
        return idx;
    }
}

/* --- the Soul Reaver DRM: a body and its relocation table (drm.py) --- */

typedef struct
{
    unsigned char *b;
    long n;
    long cap;
    long *r;            /* sorted */
    int nr;
    int capR;
} Body;

static int compare_long(const void *a, const void *b)
{
    long x = *(const long *)a;
    long y = *(const long *)b;

    return (x < y) ? -1 : ((x > y) ? 1 : 0);
}

static int body_load(Body *d, const unsigned char *data, long size)
{
    long num;
    long header;
    int i;

    if (size < 4)
    {
        return 0;
    }

    num = (long)rd32(data);

    if ((num < 0) || (num >= size / 4))
    {
        return 0;
    }

    header = ((num + 512) / 512) * 512 * 4;

    if (header > size)
    {
        return 0;
    }

    d->n = size - header;
    d->cap = d->n + 65536;
    d->b = (unsigned char *)malloc((size_t)d->cap);
    d->nr = (int)num;
    d->capR = (int)num + 4096;
    d->r = (long *)malloc(sizeof(long) * (size_t)d->capR);

    if ((d->b == NULL) || (d->r == NULL))
    {
        return 0;
    }

    memcpy(d->b, data + header, (size_t)d->n);

    for (i = 0; i < d->nr; i++)
    {
        d->r[i] = (long)rd32(data + 4 + 4 * i);

        if ((d->r[i] < 0) || (d->r[i] + 4 > d->n) || (d->r[i] & 3))
        {
            return 0;
        }
    }

    qsort(d->r, (size_t)d->nr, sizeof(long), compare_long);
    return 1;
}

static int is_ptr(const Body *d, long off)
{
    return bsearch(&off, d->r, (size_t)d->nr, sizeof(long), compare_long) != NULL;
}

/* the pointer's value at `off`, -1 for NULL */
static long ptr_at(const Body *d, long off)
{
    return is_ptr(d, off) ? (long)rd32(d->b + off) : -1;
}

static int add_reloc(Body *d, long off)
{
    if (is_ptr(d, off))
    {
        return 1;
    }

    if (d->nr >= d->capR)
    {
        long *r = (long *)realloc(d->r, sizeof(long) * (size_t)(d->capR * 2));

        if (r == NULL)
        {
            return 0;
        }

        d->r = r;
        d->capR *= 2;
    }

    d->r[d->nr++] = off;
    qsort(d->r, (size_t)d->nr, sizeof(long), compare_long);
    return 1;
}

/* body[start..end) becomes `data` (lengths multiples of 4 apart); pointers
 * behind move, relocations inside are dropped, `ptrs` (offsets in `data`)
 * are added. Pointers elsewhere into the old range are left as they are:
 * the caller rewrites them. Returns the size change, or LONG_MIN. */
static long body_replace(Body *d, long start, long end, const void *data, long len, const long *ptrs, int nptrs)
{
    long delta = len - (end - start);
    int i;
    int k = 0;

    if ((delta % 4) || (start < 0) || (end < start) || (end > d->n))
    {
        return LONG_MIN;
    }

    if (d->n + delta + 16 > d->cap)
    {
        long cap = (d->n + delta) * 2 + 65536;
        unsigned char *b = (unsigned char *)realloc(d->b, (size_t)cap);

        if (b == NULL)
        {
            return LONG_MIN;
        }

        d->b = b;
        d->cap = cap;
    }

    for (i = 0; i < d->nr; i++)
    {
        long r = d->r[i];
        uint32_t v;

        if ((r >= start) && (r < end))
        {
            continue;
        }

        v = rd32(d->b + r);

        if ((long)v >= end)
        {
            wr32(d->b + r, v + (uint32_t)delta);
        }

        d->r[k++] = (r >= end) ? r + delta : r;
    }

    d->nr = k;
    memmove(d->b + start + len, d->b + end, (size_t)(d->n - end));
    memcpy(d->b + start, data, (size_t)len);
    d->n += delta;

    for (i = 0; i < nptrs; i++)
    {
        if (!add_reloc(d, start + ptrs[i]))
        {
            return LONG_MIN;
        }
    }

    return delta;
}

/* body_replace for a range that may start or end on a half word (newunit._replace_words) */
static int replace_words(Body *d, long start, long oldLen, const unsigned char *data, long len)
{
    long a = start & ~3L;
    long end = start + oldLen;
    long b = (end + 3) & ~3L;
    long newLen = len;
    unsigned char *buf;
    long *toEnd;
    int toEndCount = 0;
    long delta;
    int i;

    while ((newLen - oldLen) % 4)
    {
        newLen++;
    }

    buf = (unsigned char *)calloc((size_t)((start - a) + newLen + (b - end) + 4), 1);
    toEnd = (long *)malloc(sizeof(long) * (size_t)(d->nr + 1));

    if ((buf == NULL) || (toEnd == NULL))
    {
        free(buf);
        free(toEnd);
        return 0;
    }

    memcpy(buf, d->b + a, (size_t)(start - a));
    memcpy(buf + (start - a), data, (size_t)len);
    memcpy(buf + (start - a) + newLen, d->b + end, (size_t)(b - end));

    /* pointers to the data right behind the range, inside the word window */
    if ((a < end) && (end < b))
    {
        for (i = 0; i < d->nr; i++)
        {
            if ((long)rd32(d->b + d->r[i]) == end)
            {
                toEnd[toEndCount++] = d->r[i];
            }
        }
    }

    delta = body_replace(d, a, b, buf, (start - a) + newLen + (b - end), NULL, 0);
    free(buf);

    if (delta == LONG_MIN)
    {
        free(toEnd);
        return 0;
    }

    for (i = 0; i < toEndCount; i++)
    {
        long loc = (toEnd[i] >= b) ? toEnd[i] + delta : toEnd[i];

        wr32(d->b + loc, (uint32_t)(start + newLen));
    }

    free(toEnd);
    return 1;
}

static unsigned char *body_bytes(const Body *d, long *size)
{
    long words = ((d->nr + 512) / 512) * 512;
    unsigned char *out = (unsigned char *)calloc((size_t)(words * 4 + d->n), 1);
    int i;

    if (out == NULL)
    {
        return NULL;
    }

    wr32(out, (uint32_t)d->nr);

    for (i = 0; i < d->nr; i++)
    {
        wr32(out + 4 + 4 * i, (uint32_t)d->r[i]);
    }

    memcpy(out + words * 4, d->b, (size_t)d->n);
    *size = words * 4 + d->n;
    return out;
}

/* LOAD_HashUnit */
static int hash_unit(const char *name)
{
    int last = 0;
    int h = 0;
    int num = 0;
    int flag = 0;
    const char *c;

    for (c = name; *c != '\0'; c++)
    {
        if ((*c >= '0') && (*c <= '9'))
        {
            num = num * 10 + (*c - '0');
        }
        else
        {
            int val = *c - (((*c >= 'A') && (*c <= 'Z')) ? 'A' : 'a');

            h <<= 2;
            h += flag ? ((val - last) << 5) : (val - last);
            flag ^= 1;
            last = val;
        }
    }

    h += num;
    h &= 0xFFFF;
    return (h & 0x8000) ? h - 0x10000 : h;
}

/* --- putting it together --- */

static ProtoBigFile *open_retail_disc(void)
{
    char folder[MAX_PATH];
    char image[MAX_PATH];
    char *slash;

    game_folder(FOLDER_DISC, folder, sizeof(folder));

    if (!proto_disc_image_in(folder, image, sizeof(image)))
    {
        return NULL;
    }

    return proto_bigfile_open(image);
}

static void unit_folder(char *out, size_t size)
{
    char lost[MAX_PATH];

    lost_levels_folder(lost, sizeof(lost));
    snprintf(out, size, "%s\\kain2\\area\\cathy\\bin", lost);
}

static void make_folders(const char *path)
{
    char buf[MAX_PATH];
    char *p;

    snprintf(buf, sizeof(buf), "%s", path);

    for (p = buf + 3; *p != '\0'; p++)
    {
        if (*p == '\\')
        {
            *p = '\0';
            CreateDirectoryA(buf, NULL);
            *p = '\\';
        }
    }

    CreateDirectoryA(buf, NULL);
}

static int write_file(const char *path, const void *a, size_t aSize, const void *b, size_t bSize)
{
    FILE *f = fopen(path, "wb");
    int ok;

    if (f == NULL)
    {
        return 0;
    }

    ok = (fwrite(a, 1, aSize, f) == aSize) && ((bSize == 0) || (fwrite(b, 1, bSize, f) == bSize));
    return (fclose(f) == 0) && ok;
}

int defiance_find(char *out, size_t size)
{
    return lost_levels_find_steam_game(STEAM_FOLDER, BIGFILE_NAME, out, size);
}


static void units_txt(char *path, size_t size)
{
    lost_levels_folder(path, size);
    strncat(path, "\\units.txt", size - strlen(path) - 1);
}

/* lost\units.txt has the unit's line */
static int has_unit_line(void)
{
    char path[MAX_PATH];
    char line[256];
    FILE *f;

    units_txt(path, sizeof(path));
    f = fopen(path, "r");

    while ((f != NULL) && (fgets(line, sizeof(line), f) != NULL))
    {
        char name[32];

        if ((sscanf(line, " %31[^ =\t]", name) == 1) && (_stricmp(name, DEFIANCE_UNIT) == 0))
        {
            fclose(f);
            return 1;
        }
    }

    if (f != NULL)
    {
        fclose(f);
    }

    return 0;
}

/* "cathy56 = cathy55" in lost\units.txt, once */
static int add_unit_line(void)
{
    char path[MAX_PATH];
    FILE *f;

    if (has_unit_line())
    {
        return 1;
    }

    units_txt(path, sizeof(path));
    f = fopen(path, "a");

    if (f == NULL)
    {
        return 0;
    }

    fprintf(f, "%s = %s\n", DEFIANCE_UNIT, DEFIANCE_HOST);
    return fclose(f) == 0;
}

int defiance_converted(void)
{
    char folder[MAX_PATH];
    char path[MAX_PATH];

    unit_folder(folder, sizeof(folder));
    snprintf(path, sizeof(path), "%s\\" DEFIANCE_UNIT ".drm", folder);

    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES)
    {
        return 0;
    }

    snprintf(path, sizeof(path), "%s\\" DEFIANCE_UNIT ".crm", folder);
    return (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) && has_unit_line();
}

/* the unit: cathy55's .drm and .crm with the level in them */
static int build_unit(const Level *L, const Pack *pack, const unsigned char *host, long hostSize,
    const unsigned char *hostCrm, long hostCrmSize, unsigned char **drmOut, long *drmSize, unsigned char **crmOut,
    long *crmSize)
{
    Body d;
    Unit u;
    Vram v;
    Placed *placed = (Placed *)calloc(65536, sizeof(Placed));
    unsigned char *isPlaced = (unsigned char *)calloc(65536, 1);
    int *newIndex = (int *)malloc(sizeof(int) * (size_t)L->positions);
    KeyMap entryMap;
    KeyMap normalMap;
    long T;
    int ok = 0;
    int i;

    memset(&d, 0, sizeof(d));
    memset(&u, 0, sizeof(u));
    memset(&v, 0, sizeof(v));
    memset(&entryMap, 0, sizeof(entryMap));
    memset(&normalMap, 0, sizeof(normalMap));

    if ((placed == NULL) || (isPlaced == NULL) || (newIndex == NULL) || !body_load(&d, host, hostSize))
    {
        fail("The disc's " DEFIANCE_HOST " can't be read.");
        goto done;
    }

    T = ptr_at(&d, 0x00);

    if ((T < 0) || (T + 0x50 > d.n))
    {
        fail("The disc's " DEFIANCE_HOST " has no terrain.");
        goto done;
    }

    /* its video-memory block, all of it free: nothing of the unit draws from it now */
    v.bx = (short)rd16(d.b + 0x9C) + AREA_X;
    v.by = (short)rd16(d.b + 0x9E);
    v.bw = (short)rd16(d.b + 0xA0);
    v.bh = (short)rd16(d.b + 0xA2);

    if ((v.bw <= 0) || (v.bh <= 0) || (v.bw > 1024) || (v.bh > 512) || (hostCrmSize < CRM_HEADER))
    {
        fail("The disc's " DEFIANCE_HOST " has no video-memory block.");
        goto done;
    }

    v.block = (uint16_t *)calloc((size_t)v.bw * (size_t)v.bh, sizeof(uint16_t));
    v.used = (unsigned char *)calloc((size_t)v.bw * (size_t)v.bh, 1);

    if ((v.block == NULL) || (v.used == NULL))
    {
        goto done;
    }

    memcpy(v.block, hostCrm + CRM_HEADER,
        (size_t)(((hostCrmSize - CRM_HEADER) / 2 < (long)v.bw * v.bh) ? (hostCrmSize - CRM_HEADER) / 2 : (long)v.bw * v.bh) * 2);

    /* the normal list starts as cathy55's (new normals are added) */
    {
        long nl = ptr_at(&d, T + 0x24);
        int count = (int)rd32(d.b + T + 0x18);

        if ((nl < 0) || (count <= 0) || (nl + 6L * count > d.n))
        {
            fail("The disc's " DEFIANCE_HOST " has no normal list.");
            goto done;
        }

        u.normals = (short (*)[4])malloc(sizeof(short) * 4 * (size_t)(count + 3 * L->nf + 1));

        if ((u.normals == NULL) || !km_init(&normalMap, 8, count + 3 * L->nf))
        {
            goto done;
        }

        for (i = 0; i < count; i++)
        {
            short sx = (short)rd16(d.b + nl + 6 * i);
            int *slot;

            u.normals[i][0] = (short)(sx & 0x1FFF);
            u.normals[i][1] = (short)rd16(d.b + nl + 6 * i + 2);
            u.normals[i][2] = (short)rd16(d.b + nl + 6 * i + 4);
            u.normals[i][3] = (short)((sx >> 13) & 7);

            if (i > 0)
            {
                slot = km_get(&normalMap, u.normals[i], 1);

                if (*slot < 0)
                {
                    *slot = i;
                }
            }
        }

        u.normalCount = count;
        u.normalsBefore = count;
    }

    /* vertices (welded by position, in the order faces use them) and faces */
    u.v = (SVertex *)malloc(sizeof(SVertex) * (size_t)L->positions);
    u.f = (SFace *)malloc(sizeof(SFace) * (size_t)L->nf);
    u.entries = (unsigned char *)malloc(12 * (size_t)L->nf);

    if ((u.v == NULL) || (u.f == NULL) || (u.entries == NULL) || !km_init(&entryMap, 12, L->nf))
    {
        goto done;
    }

    for (i = 0; i < L->positions; i++)
    {
        newIndex[i] = -1;
    }

    for (i = 0; i < L->nf; i++)
    {
        int tid = L->tex[i];
        Placed *img;
        double uv[3][2];
        unsigned char e[12];
        int q[3][2];
        int ids[3];
        int k;
        int *slot;

        if (!isPlaced[tid])
        {
            int j;

            for (j = 0; (j < pack->count) && (pack->images[j].id != tid); j++)
            {
            }

            if (j == pack->count)
            {
                fail("Texture %04x isn't in the level's texture pack.", tid);
                goto done;
            }

            if (!place_image(&v, &pack->images[j], &placed[tid]))
            {
                goto done;
            }

            isPlaced[tid] = 1;
        }

        img = &placed[tid];

        for (k = 0; k < 3; k++)
        {
            const DVertex *dv = &L->v[L->f[i][k]];
            int p = L->pos[L->f[i][k]];

            if (newIndex[p] < 0)
            {
                SVertex *sv = &u.v[u.nv];

                sv->p[0] = dv->p[0];
                sv->p[1] = dv->p[1];
                sv->p[2] = dv->p[2];
                sv->rgb[0] = shade(dv->rgb[0]);
                sv->rgb[1] = shade(dv->rgb[1]);
                sv->rgb[2] = shade(dv->rgb[2]);
                newIndex[p] = u.nv++;
            }

            ids[k] = newIndex[p];
        }

        if ((ids[0] == ids[1]) || (ids[1] == ids[2]) || (ids[0] == ids[2]))
        {
            continue;
        }

        face_uvs(L, i, uv);

        for (k = 0; k < 3; k++)
        {
            double uu = (uv[k][0] < 0.0) ? 0.0 : ((uv[k][0] > 1.0) ? 1.0 : uv[k][0]);
            double vv = (uv[k][1] < 0.0) ? 0.0 : ((uv[k][1] > 1.0) ? 1.0 : uv[k][1]);

            q[k][0] = img->u0 + (int)nearbyint(uu * (img->w - 1));
            q[k][1] = img->v0 + (int)nearbyint(vv * (img->h - 1));
        }

        e[0] = (unsigned char)q[0][0];
        e[1] = (unsigned char)q[0][1];
        wr16(e + 2, img->clut);
        e[4] = (unsigned char)q[1][0];
        e[5] = (unsigned char)q[1][1];
        wr16(e + 6, img->tpage);
        e[8] = (unsigned char)q[2][0];
        e[9] = (unsigned char)q[2][1];
        wr16(e + 10, TEXTURE_ATTR);
        slot = km_get(&entryMap, e, 1);

        if (*slot < 0)
        {
            *slot = u.entryCount;
            memcpy(u.entries + 12 * (size_t)u.entryCount, e, 12);
            u.entryCount++;
        }

        if (*slot * 12 > 0xFFF0)
        {
            fail("Too many texture entries.");
            goto done;
        }

        memcpy(u.f[u.nf].v, ids, sizeof(ids));
        u.f[u.nf].textoff = *slot * 12;
        u.nf++;
    }

    /* the faces' normals, from the welded positions */
    for (i = 0; i < u.nf; i++)
    {
        const int *a = u.v[u.f[i].v[0]].p;
        const int *b = u.v[u.f[i].v[1]].p;
        const int *c = u.v[u.f[i].v[2]].p;
        long long e1[3];
        long long e2[3];
        double n[3];
        double l;
        int k;

        for (k = 0; k < 3; k++)
        {
            e1[k] = b[k] - a[k];
            e2[k] = c[k] - a[k];
        }

        n[0] = (double)(e1[1] * e2[2] - e1[2] * e2[1]);
        n[1] = (double)(e1[2] * e2[0] - e1[0] * e2[2]);
        n[2] = (double)(e1[0] * e2[1] - e1[1] * e2[0]);
        l = sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);

        if (l == 0.0)
        {
            u.f[i].normal = 1;
            continue;
        }

        for (k = 0; k < 3; k++)
        {
            n[k] /= l;
        }

        u.f[i].normal = normal_index(&u, &normalMap, n);
    }

    if (u.normalCount > 32767)
    {
        fail("Too many normals.");
        goto done;
    }

    /* the BSP tree of the faces */
    {
        Compiler c;
        Flat f;
        CNode *root;
        int *all = (int *)malloc(sizeof(int) * (size_t)u.nf);
        long arr;
        int trees;
        int geo = -1;
        long regionStart = -1;
        long regionEnd = -1;
        unsigned char *blob;
        long blobSize;
        long *ptrs;
        int nptrs = 0;
        long *leafAt;
        int *leafFace;
        long *treeHead;
        unsigned char *faces;
        unsigned char *morphNormals;
        long delta;
        long fl;

        memset(&c, 0, sizeof(c));
        memset(&f, 0, sizeof(f));
        c.u = &u;
        c.rng = 1;
        c.centroid = (double (*)[3])malloc(sizeof(double) * 3 * (size_t)u.nf);
        c.normal = (double (*)[3])malloc(sizeof(double) * 3 * (size_t)u.nf);
        c.hasNormal = (unsigned char *)calloc((size_t)u.nf, 1);

        if ((all == NULL) || (c.centroid == NULL) || (c.normal == NULL) || (c.hasNormal == NULL))
        {
            free(all); free(c.centroid); free(c.normal); free(c.hasNormal);
            goto done;
        }

        for (i = 0; i < u.nf; i++)
        {
            const int *a = u.v[u.f[i].v[0]].p;
            const int *b = u.v[u.f[i].v[1]].p;
            const int *cc = u.v[u.f[i].v[2]].p;
            double e1[3];
            double e2[3];
            double l;
            int k;

            all[i] = i;

            for (k = 0; k < 3; k++)
            {
                c.centroid[i][k] = (a[k] + b[k] + cc[k]) / 3.0;
                e1[k] = b[k] - a[k];
                e2[k] = cc[k] - a[k];
            }

            c.normal[i][0] = e1[1] * e2[2] - e1[2] * e2[1];
            c.normal[i][1] = e1[2] * e2[0] - e1[0] * e2[2];
            c.normal[i][2] = e1[0] * e2[1] - e1[1] * e2[0];
            l = sqrt(c.normal[i][0] * c.normal[i][0] + c.normal[i][1] * c.normal[i][1] + c.normal[i][2] * c.normal[i][2]);

            if (l != 0.0)
            {
                for (k = 0; k < 3; k++)
                {
                    c.normal[i][k] /= l;
                }

                c.hasNormal[i] = 1;
            }
        }

        root = build_node(&c, all, u.nf);
        free(all);
        free(c.centroid);
        free(c.normal);
        free(c.hasNormal);

        if ((root == NULL) || c.failed)
        {
            free_node(root);
            goto done;
        }

        f.u = &u;
        f.nodes = (unsigned char *)malloc((size_t)u.nf * SIZEOF_NODE);
        f.leaves = (unsigned char *)malloc((size_t)(u.nf + 1) * SIZEOF_LEAF);
        f.leafFirst = (int *)malloc(sizeof(int) * (size_t)(u.nf + 1));
        f.order = (int *)malloc(sizeof(int) * (size_t)u.nf);
        f.frontRef = (int *)malloc(sizeof(int) * (size_t)u.nf);
        f.backRef = (int *)malloc(sizeof(int) * (size_t)u.nf);
        f.stamp = (int *)calloc((size_t)u.nv, sizeof(int));
        f.pts = (int (*)[3])malloc(sizeof(int) * 3 * (size_t)u.nv);

        if ((f.nodes == NULL) || (f.leaves == NULL) || (f.leafFirst == NULL) || (f.order == NULL) ||
            (f.frontRef == NULL) || (f.backRef == NULL) || (f.stamp == NULL) || (f.pts == NULL))
        {
            free_node(root);
            goto bsp_done;
        }

        flatten(&f, root);
        free_node(root);

        /* the trees: the geometry's (ID 0) gets them; the container's others
         * (its boss room's parts) a leaf with no faces */
        arr = ptr_at(&d, T + 0x48);
        trees = (int)rd32(d.b + T + 0x44);

        if ((arr < 0) || (trees <= 0) || (trees > 64) || (arr + (long)trees * SIZEOF_TREE > d.n))
        {
            fail("The disc's " DEFIANCE_HOST " has no BSP trees.");
            goto bsp_done;
        }

        for (i = 0; i < trees; i++)
        {
            long o = arr + (long)i * SIZEOF_TREE;
            long rootAt = ptr_at(&d, o);
            long endAt = ptr_at(&d, o + 8);

            if ((geo < 0) && ((short)rd16(d.b + o + 0x1A) == 0))
            {
                geo = i;
            }

            if ((rootAt >= 0) && (endAt > rootAt))
            {
                if ((regionStart < 0) || (rootAt < regionStart)) regionStart = rootAt;
                if (endAt > regionEnd) regionEnd = endAt;
            }
        }

        if ((geo < 0) || (regionStart < 0))
        {
            fail("The disc's " DEFIANCE_HOST " has no geometry tree.");
            goto bsp_done;
        }

        /* the faces in the tree's order */
        faces = (unsigned char *)malloc(SIZEOF_TFACE * (size_t)u.nf);
        morphNormals = (unsigned char *)malloc(2 * (size_t)u.nf + 4);

        if ((faces == NULL) || (morphNormals == NULL))
        {
            free(faces);
            free(morphNormals);
            goto bsp_done;
        }

        for (i = 0; i < f.orderCount; i++)
        {
            const SFace *sf = &u.f[f.order[i]];
            unsigned char *p = faces + SIZEOF_TFACE * (size_t)i;

            wr16(p, sf->v[0]);
            wr16(p + 2, sf->v[1]);
            wr16(p + 4, sf->v[2]);
            p[6] = 0;               /* attr */
            p[7] = 0;               /* sortPush */
            wr16(p + 8, sf->normal);
            wr16(p + 10, sf->textoff);
            wr16(morphNormals + 2 * i, sf->normal);     /* spectral: the same, nothing morphs */
        }

        /* --- the edits, from the container --- */

        /* no portals (their signals fire from faces, and none is left) */
        {
            long su = ptr_at(&d, T + 0x30);

            if (su >= 0)
            {
                wr32(d.b + su, 0);
            }
        }

        /* faces, spectral normal index, morph list (its end entry), spectral colours, vertices */
        {
            int oldFaces = (int)rd32(d.b + T + 0x14);
            int oldVerts = (int)rd32(d.b + T + 0x10);
            long p;
            unsigned char *buf;

            if (!replace_words(&d, ptr_at(&d, T + 0x20), SIZEOF_TFACE * (long)oldFaces, faces, SIZEOF_TFACE * (long)u.nf))
            {
                free(faces); free(morphNormals);
                goto bsp_done;
            }

            T = ptr_at(&d, 0x00);
            p = ptr_at(&d, T + 0x4C);

            if ((p >= 0) && !replace_words(&d, p, 2L * oldFaces, morphNormals, 2L * u.nf))
            {
                free(faces); free(morphNormals);
                goto bsp_done;
            }

            free(faces);
            free(morphNormals);
            T = ptr_at(&d, 0x00);
            p = ptr_at(&d, T + 0x3C);

            if (p >= 0)
            {
                long e = p;
                unsigned char endEntry[SIZEOF_MORPH];

                while ((e + SIZEOF_MORPH <= d.n) && ((short)rd16(d.b + e + 6) >= 0))
                {
                    e += SIZEOF_MORPH;
                }

                memcpy(endEntry, d.b + e, SIZEOF_MORPH);

                if (!replace_words(&d, p, e + SIZEOF_MORPH - p, endEntry, SIZEOF_MORPH))
                {
                    goto bsp_done;
                }
            }

            T = ptr_at(&d, 0x00);
            p = ptr_at(&d, T + 0x40);
            buf = (unsigned char *)malloc(SIZEOF_TVERTEX * (size_t)u.nv + 4);

            if (buf == NULL)
            {
                goto bsp_done;
            }

            if (p >= 0)
            {
                for (i = 0; i < u.nv; i++)
                {
                    int s0 = (int)(u.v[i].rgb[0] * 0.55);
                    int s1 = (int)(u.v[i].rgb[1] * 0.55);
                    int s2 = (int)(u.v[i].rgb[2] * 0.55) + 40;

                    wr16(buf + 2 * i, rgb15(s0, s1, (s2 < 255) ? s2 : 255));
                }

                if (!replace_words(&d, p, 2L * oldVerts, buf, 2L * u.nv))
                {
                    free(buf);
                    goto bsp_done;
                }
            }

            for (i = 0; i < u.nv; i++)
            {
                unsigned char *q = buf + SIZEOF_TVERTEX * (size_t)i;

                wr16(q, u.v[i].p[0]);
                wr16(q + 2, u.v[i].p[1]);
                wr16(q + 4, u.v[i].p[2]);
                wr16(q + 6, rgb15(u.v[i].rgb[0], u.v[i].rgb[1], u.v[i].rgb[2]));
                q[8] = (unsigned char)(u.v[i].rgb[0] & 0xF8);
                q[9] = (unsigned char)(u.v[i].rgb[1] & 0xF8);
                q[10] = (unsigned char)(u.v[i].rgb[2] & 0xF8);
                q[11] = VERTEX_CODE;
            }

            T = ptr_at(&d, 0x00);

            if (!replace_words(&d, ptr_at(&d, T + 0x1C), SIZEOF_TVERTEX * (long)oldVerts, buf, SIZEOF_TVERTEX * (long)u.nv))
            {
                free(buf);
                goto bsp_done;
            }

            free(buf);
            T = ptr_at(&d, 0x00);
            wr32(d.b + T + 0x10, (uint32_t)u.nv);
            wr32(d.b + T + 0x14, (uint32_t)u.nf);

            /* no animated objects, animated textures or event scripts */
            wr32(d.b + 0x08, 0);
            p = ptr_at(&d, T + 0x28);

            if (p >= 0)
            {
                wr32(d.b + p, 0);
            }

            p = ptr_at(&d, 0xDC);

            if (p >= 0)
            {
                wr32(d.b + p, 0);
            }
        }

        /* texture entries: the level's only */
        {
            long st = ptr_at(&d, T + 0x34);
            long en = ptr_at(&d, T + 0x38);

            if ((st < 0) || (en < st) || ((en - st) % 4) ||
                (body_replace(&d, st, en, u.entries, 12L * u.entryCount, NULL, 0) == LONG_MIN))
            {
                fail("The disc's " DEFIANCE_HOST " has no texture list.");
                goto bsp_done;
            }

            T = ptr_at(&d, 0x00);
        }

        /* normals: cathy55's and the new ones */
        {
            unsigned char *buf = (unsigned char *)malloc(SIZEOF_NORMAL * (size_t)u.normalCount + 4);

            if (buf == NULL)
            {
                goto bsp_done;
            }

            for (i = 0; i < u.normalCount; i++)
            {
                wr16(buf + 6 * i, u.normals[i][0] | ((u.normals[i][3] & 7) << 13));
                wr16(buf + 6 * i + 2, u.normals[i][1]);
                wr16(buf + 6 * i + 4, u.normals[i][2]);
            }

            if (!replace_words(&d, ptr_at(&d, T + 0x24), SIZEOF_NORMAL * (long)u.normalsBefore, buf,
                SIZEOF_NORMAL * (long)u.normalCount))
            {
                free(buf);
                goto bsp_done;
            }

            free(buf);
            T = ptr_at(&d, 0x00);
            wr32(d.b + T + 0x18, (uint32_t)u.normalCount);
        }

        /* the BSP region: where the trees' nodes and leaves were */
        arr = ptr_at(&d, T + 0x48);
        regionStart = regionEnd = -1;

        for (i = 0; i < trees; i++)
        {
            long o = arr + (long)i * SIZEOF_TREE;
            long rootAt = ptr_at(&d, o);
            long endAt = ptr_at(&d, o + 8);

            if ((rootAt >= 0) && (endAt > rootAt))
            {
                if ((regionStart < 0) || (rootAt < regionStart)) regionStart = rootAt;
                if (endAt > regionEnd) regionEnd = endAt;
            }
        }

        blobSize = (long)f.nodeCount * SIZEOF_NODE + (long)(f.leafCount + trees) * SIZEOF_LEAF;
        blob = (unsigned char *)calloc((size_t)blobSize, 1);
        ptrs = (long *)malloc(sizeof(long) * (size_t)(2 * f.nodeCount + f.leafCount + 1));
        leafAt = (long *)malloc(sizeof(long) * (size_t)(f.leafCount + 1));
        leafFace = (int *)malloc(sizeof(int) * (size_t)(f.leafCount + 1));
        treeHead = (long *)malloc(sizeof(long) * 3 * (size_t)trees);

        if ((blob == NULL) || (ptrs == NULL) || (leafAt == NULL) || (leafFace == NULL) || (treeHead == NULL))
        {
            free(blob); free(ptrs); free(leafAt); free(leafFace); free(treeHead);
            goto bsp_done;
        }

        {
            long off = 0;
            int leafPtrs = 0;

            for (i = 0; i < trees; i++)
            {
                long o = arr + (long)i * SIZEOF_TREE;
                long rootAt = ptr_at(&d, o);
                long endAt = ptr_at(&d, o + 8);

                if (i == geo)
                {
                    long rootOff = off;
                    long leavesOff = rootOff + (long)SIZEOF_NODE * f.nodeCount;
                    int j;

                    memcpy(blob + rootOff, f.nodes, (size_t)SIZEOF_NODE * (size_t)f.nodeCount);
                    memcpy(blob + leavesOff, f.leaves, (size_t)SIZEOF_LEAF * (size_t)f.leafCount);

                    for (j = 0; j < f.nodeCount; j++)
                    {
                        long at = rootOff + (long)SIZEOF_NODE * j;
                        int refs[2] = { f.frontRef[j], f.backRef[j] };
                        int s;

                        for (s = 0; s < 2; s++)
                        {
                            long to = (refs[s] >= 0) ? rootOff + (long)SIZEOF_NODE * refs[s] :
                                leavesOff + (long)SIZEOF_LEAF * (-1 - refs[s]);

                            wr32(blob + at + 0x14 + 4 * s, (uint32_t)(regionStart + to));
                            ptrs[nptrs++] = at + 0x14 + 4 * s;
                        }
                    }

                    for (j = 0; j < f.leafCount; j++)
                    {
                        if (rd16(f.leaves + (size_t)SIZEOF_LEAF * j + 12) != 0)
                        {
                            leafAt[leafPtrs] = leavesOff + (long)SIZEOF_LEAF * j + 8;
                            leafFace[leafPtrs] = f.leafFirst[j];
                            ptrs[nptrs++] = leafAt[leafPtrs];
                            leafPtrs++;
                        }
                    }

                    treeHead[3 * i] = (f.nodeCount > 0) ? rootOff : leavesOff;
                    treeHead[3 * i + 1] = leavesOff;
                    treeHead[3 * i + 2] = leavesOff + (long)SIZEOF_LEAF * f.leafCount;
                    off = treeHead[3 * i + 2];
                }
                else if ((rootAt >= 0) && (endAt > rootAt))
                {
                    /* a tree that lost its faces: one leaf with none */
                    wr16(blob + off + 14, 0x2);
                    treeHead[3 * i] = off;
                    treeHead[3 * i + 1] = off;
                    treeHead[3 * i + 2] = off + SIZEOF_LEAF;
                    off += SIZEOF_LEAF;
                }
                else
                {
                    treeHead[3 * i] = treeHead[3 * i + 1] = treeHead[3 * i + 2] = off;
                }
            }

            blobSize = off;
            delta = body_replace(&d, regionStart, regionEnd, blob, blobSize, ptrs, nptrs);

            if (delta == LONG_MIN)
            {
                free(blob); free(ptrs); free(leafAt); free(leafFace); free(treeHead);
                goto bsp_done;
            }

            T = ptr_at(&d, 0x00);
            fl = ptr_at(&d, T + 0x20);
            arr = ptr_at(&d, T + 0x48);

            for (i = 0; i < leafPtrs; i++)
            {
                wr32(d.b + regionStart + leafAt[i], (uint32_t)(fl + (long)SIZEOF_TFACE * leafFace[i]));
            }

            for (i = 0; i < trees; i++)
            {
                int k;

                for (k = 0; k < 3; k++)
                {
                    long at = arr + (long)i * SIZEOF_TREE + 4 * k;

                    wr32(d.b + at, (uint32_t)(regionStart + treeHead[3 * i + k]));

                    if (!add_reloc(&d, at))
                    {
                        free(blob); free(ptrs); free(leafAt); free(leafFace); free(treeHead);
                        goto bsp_done;
                    }
                }
            }
        }

        free(blob); free(ptrs); free(leafAt); free(leafFace); free(treeHead);
        ok = 1;

bsp_done:
        free(f.nodes); free(f.leaves); free(f.leafFirst); free(f.order); free(f.frontRef); free(f.backRef);
        free(f.stamp); free(f.pts);

        if (!ok)
        {
            if ((err_text != NULL) && (err_text[0] == '\0'))
            {
                fail("The unit couldn't be built (out of memory?).");
            }

            goto done;
        }

        ok = 0;
    }

    /* cathy56: its name and stream ID */
    {
        long wn = ptr_at(&d, 0x98);

        if ((wn < 0) || (_strnicmp((const char *)d.b + wn, DEFIANCE_HOST, 8) != 0))
        {
            fail("The disc's " DEFIANCE_HOST " has another name.");
            goto done;
        }

        memcpy(d.b + wn, DEFIANCE_UNIT, sizeof(DEFIANCE_UNIT));
        wr32(d.b + 0xF8, (uint32_t)hash_unit(DEFIANCE_UNIT));
    }

    /* no objects but Raziel */
    {
        long names = ptr_at(&d, 0x8C);

        if (names >= 0)
        {
            d.b[names] = 0xFF;
        }
    }

    /* the intros: Raziel's start alone, a copy of cathy55's */
    {
        long il = ptr_at(&d, 0x7C);
        int oldCount = (int)rd32(d.b + 0x78);
        long end;
        int src = -1;
        int intronum = 0;
        unsigned char rec[SIZEOF_INTRO];
        long fieldPtr[4];
        long ptrLocs[4];
        int nptrs = 0;
        long *inward;
        int inwardCount = 0;
        long delta;
        int k;

        if ((il < 0) || (oldCount <= 0) || (il + (long)SIZEOF_INTRO * oldCount > d.n))
        {
            fail("The disc's " DEFIANCE_HOST " has no intros.");
            goto done;
        }

        end = il + (long)SIZEOF_INTRO * oldCount;

        for (i = 0; i < oldCount; i++)
        {
            if (_strnicmp((const char *)d.b + il + (long)SIZEOF_INTRO * i, "raziel", 7) == 0)
            {
                int num = (int)rd32(d.b + il + (long)SIZEOF_INTRO * i + 0x10);

                if (src < 0)
                {
                    src = i;
                }

                if (num + 1 > intronum)
                {
                    intronum = num + 1;
                }
            }
        }

        if (src < 0)
        {
            fail("The disc's " DEFIANCE_HOST " has no start for Raziel.");
            goto done;
        }

        memcpy(rec, d.b + il + (long)SIZEOF_INTRO * src, SIZEOF_INTRO);

        for (k = 0; k < 4; k++)
        {
            long at = il + (long)SIZEOF_INTRO * src + 0x30 + 4 * k;

            fieldPtr[k] = (k == 2) ? -1 : ptr_at(&d, at);   /* no spline */
            wr32(rec + 0x30 + 4 * k, 0);

            if (fieldPtr[k] >= 0)
            {
                ptrLocs[nptrs++] = 0x30 + 4 * k;
            }
        }

        wr32(rec + 0x10, (uint32_t)intronum);
        wr32(rec + 0x14, RAZIEL_ID);
        wr16(rec + 0x1C, 0);
        wr16(rec + 0x20, raziel_at[0]);
        wr16(rec + 0x22, raziel_at[1]);
        wr16(rec + 0x24, raziel_at[2]);
        wr16(rec + 0x44, 0);
        wr16(rec + 0x46, 0);
        wr16(rec + 0x48, 0);
        wr32(rec + 0x2C, rd32(rec + 0x2C) & ~0x88u);

        /* pointers from elsewhere into the list (none in the disc's units) go to the first */
        inward = (long *)malloc(sizeof(long) * (size_t)(d.nr + 1));

        if (inward == NULL)
        {
            goto done;
        }

        for (i = 0; i < d.nr; i++)
        {
            long r = d.r[i];
            long val = (long)rd32(d.b + r);

            if (((r >= il) && (r < end)) || (r == 0x7C) || (r == T + 0x0C))
            {
                continue;
            }

            if ((val > il) && (val < end))
            {
                inward[inwardCount++] = r;
            }
        }

        delta = body_replace(&d, il, end, rec, SIZEOF_INTRO, ptrLocs, nptrs);

        if (delta == LONG_MIN)
        {
            free(inward);
            goto done;
        }

        for (k = 0, i = 0; k < 4; k++)
        {
            if (fieldPtr[k] >= 0)
            {
                wr32(d.b + il + 0x30 + 4 * k, (uint32_t)((fieldPtr[k] >= end) ? fieldPtr[k] + delta : fieldPtr[k]));
            }
        }

        for (i = 0; i < inwardCount; i++)
        {
            wr32(d.b + ((inward[i] >= end) ? inward[i] + delta : inward[i]), (uint32_t)il);
        }

        free(inward);
        T = ptr_at(&d, 0x00);
        wr32(d.b + 0x78, 1);
        wr32(d.b + T + 0x08, 1);
    }

    *drmOut = body_bytes(&d, drmSize);
    *crmSize = CRM_HEADER + (long)v.bw * v.bh * 2;
    *crmOut = (unsigned char *)malloc((size_t)*crmSize);

    if ((*drmOut == NULL) || (*crmOut == NULL))
    {
        goto done;
    }

    memcpy(*crmOut, hostCrm, CRM_HEADER);

    for (i = 0; i < v.bw * v.bh; i++)
    {
        wr16(*crmOut + CRM_HEADER + 2 * i, v.block[i]);
    }

    ok = 1;

done:
    free(d.b);
    free(d.r);
    free(u.v);
    free(u.f);
    free(u.entries);
    free(u.normals);
    free(v.block);
    free(v.used);
    free(placed);
    free(isPlaced);
    free(newIndex);
    km_free(&entryMap);
    km_free(&normalMap);
    return ok;
}

int defiance_convert(const char *folder, char *error, size_t errorSize)
{
    unsigned char *level = NULL;
    unsigned char *packData = NULL;
    unsigned char *host = NULL;
    unsigned char *hostCrm = NULL;
    unsigned char *drm = NULL;
    unsigned char *crm = NULL;
    long levelSize = 0;
    long packSize = 0;
    long hostSize = 0;
    long hostCrmSize = 0;
    long drmSize = 0;
    long crmSize = 0;
    Drm11 d11;
    Level L;
    Pack pack;
    ProtoBigFile *bf;
    char out[MAX_PATH];
    char path[MAX_PATH];
    int tidMin = 0xFFFF;
    int tidMax = 0;
    int ok = 0;
    int i;

    err_text = error;
    err_size = errorSize;

    if ((error != NULL) && (errorSize > 0))
    {
        error[0] = '\0';
    }

    memset(&L, 0, sizeof(L));
    memset(&pack, 0, sizeof(pack));

    if (!read_defiance(folder, &level, &levelSize, &packData, &packSize))
    {
        goto done;
    }

    if (!drm11_open(&d11, level, levelSize) || (d11.length[0] < 8))
    {
        fail("The level " LEVEL_NAME " isn't a level the conversion knows.");
        goto done;
    }

    /* its name in its header, to be sure of the file */
    {
        const unsigned char *s = level + d11.data[0];
        long n = d11.length[0];
        long o;
        int found = 0;

        for (o = 0; o + 8 <= n; o++)
        {
            if (memcmp(s + o, LEVEL_NAME, 8) == 0)
            {
                found = 1;
                break;
            }
        }

        if (!found || !read_terrain(&d11, &L))
        {
            fail("The level " LEVEL_NAME " isn't a level the conversion knows.");
            goto done;
        }
    }

    if (!read_pack(packData, packSize, &pack))
    {
        fail("The texture pack of " LEVEL_NAME " isn't one the conversion knows.");
        goto done;
    }

    for (i = 0; i < pack.count; i++)
    {
        if (pack.images[i].id < tidMin) tidMin = pack.images[i].id;
        if (pack.images[i].id > tidMax) tidMax = pack.images[i].id;
    }

    if (!assign_textures(&d11, &L, tidMin, tidMax) || !fill_textures(&L))
    {
        fail("The textures of " LEVEL_NAME "'s faces weren't found.");
        goto done;
    }

    bf = open_retail_disc();

    if (bf != NULL)
    {
        host = proto_bigfile_read(bf, "\\kain2\\area\\cathy\\bin\\" DEFIANCE_HOST ".drm", &hostSize);
        hostCrm = proto_bigfile_read(bf, "\\kain2\\area\\cathy\\bin\\" DEFIANCE_HOST ".crm", &hostCrmSize);
        proto_bigfile_close(bf);
    }

    if ((host == NULL) || (hostCrm == NULL))
    {
        fail("The game's disc (in the disc folder) is needed: Cathedral Pinnacle is built in its " DEFIANCE_HOST ".");
        goto done;
    }

    if (!build_unit(&L, &pack, host, hostSize, hostCrm, hostCrmSize, &drm, &drmSize, &crm, &crmSize))
    {
        goto done;
    }

    unit_folder(out, sizeof(out));
    make_folders(out);
    snprintf(path, sizeof(path), "%s\\" DEFIANCE_UNIT ".drm", out);

    if (!write_file(path, drm, (size_t)drmSize, NULL, 0))
    {
        fail("Cannot write %s.", path);
        goto done;
    }

    snprintf(path, sizeof(path), "%s\\" DEFIANCE_UNIT ".crm", out);

    if (!write_file(path, crm, (size_t)crmSize, NULL, 0))
    {
        fail("Cannot write %s.", path);
        goto done;
    }

    if (!add_unit_line())
    {
        fail("Cannot add " DEFIANCE_UNIT " to the lost folder's units.txt.");
        goto done;
    }

    ok = 1;

done:
    free(level);
    free(packData);
    free(host);
    free(hostCrm);
    free(drm);
    free(crm);
    free(pack.images);
    free_level(&L);
    err_text = NULL;
    err_size = 0;
    return ok;
}
