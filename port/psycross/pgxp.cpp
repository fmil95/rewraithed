/*
 * PGXP (launcher setting and F7). 3D polygons do not wobble or snap to whole
 * PSX pixels, and their textures keep their perspective.
 *
 * port_pgxp_project keeps the exact position of each vertex that the GTE rounds.
 * Called from GTE_RotTransPers (PsyX_GTE.cpp, fixup).
 * port_pgxp_store and port_pgxp_load follow it to memory and back. Called from
 * the game's assembly (tools/hasm2c.py) and its gte_stsxy macros
 * (port/gte_compat.h).
 * port_pgxp_clip and port_pgxp_swap do this for the corners that the terrain's
 * near clip makes. Called from DRAW_DisplayTFace_zclipped_C (DRAW.c, fixups).
 * port_pgxp_vertex finds the position of a polygon corner by its address. Called
 * from ApplyVertexPGXP (PsyX_GPU.cpp, fixup).
 * port_pgxp_pass sends the positions to the vertex shader in `a_zw`. Called from
 * DrawAllSplits (PsyX_GPU.cpp, fixup).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "psx/types.h"
#include "psx/libgte.h"
#include "psx/libgpu.h"
#include "psx/gtereg.h"

#include "PsyX/common/glad.h"

#include "port/memory_map.h"
#include "port/pgxp.h"

int g_port_pgxp;

struct PgxpVertex
{
    float x, y, z;      /* x and y are multiplied by z, for the GPU's division. z 0: no exact position */
};

struct PgxpPosition
{
    unsigned int word;  /* the rounded position, as the GTE gave it */
    float x, y, z;      /* z 0: no exact position */
};

/* Not static: the game's static data must stay below 16 MB, where the ordering
 * table links end (port/memory_map.h). */
struct PgxpMemory
{
    PgxpPosition ram[PORT_PSX_RAM_SIZE / 4];    /* one for each word */
    PgxpPosition scratchpad[0x400 / 4];
    PgxpVertex exact[MAX_VERTEX_BUFFER_SIZE];   /* the corners of this frame. Index 0 is no corner */
    PgxpVertex stream[MAX_VERTEX_BUFFER_SIZE];  /* `a_zw` of each vertex */
};

static PgxpMemory *pgxp;
static int exactCount = 1;
static PgxpPosition sxy[3];     /* GTE registers 12 to 14 */

static bool pgxp_on(void)
{
    if (g_port_pgxp && (pgxp == NULL))
    {
        pgxp = (PgxpMemory *)calloc(1, sizeof(*pgxp));
    }

    return g_port_pgxp && (pgxp != NULL);
}

/* The vertex pool of a small model is on the scratchpad. All others, and the
 * polygons, are in PSX RAM. */
static PgxpPosition *position_at(unsigned int address)
{
    if (!pgxp_on())
    {
        return NULL;
    }

    if (address - PORT_PSX_RAM < PORT_PSX_RAM_SIZE)
    {
        return &pgxp->ram[(address - PORT_PSX_RAM) / 4];
    }

    if (address - PORT_PSX_SCRATCHPAD < sizeof(pgxp->scratchpad) / sizeof(pgxp->scratchpad[0]) * 4)
    {
        return &pgxp->scratchpad[(address - PORT_PSX_SCRATCHPAD) / 4];
    }

    return NULL;
}

struct PgxpPoint
{
    double x, y, z;     /* relative to the camera. z is the depth */
};

/* The GTE's rotation and translation, with the fraction that it drops. */
static PgxpPoint transform(int vx, int vy, int vz)
{
    PgxpPoint c = {
        C2_TRX + ((double)C2_R11 * vx + (double)C2_R12 * vy + (double)C2_R13 * vz) / 4096.0,
        C2_TRY + ((double)C2_R21 * vx + (double)C2_R22 * vy + (double)C2_R23 * vz) / 4096.0,
        C2_TRZ + ((double)C2_R31 * vx + (double)C2_R32 * vy + (double)C2_R33 * vz) / 4096.0,
    };

    return c;
}

/* The GTE's division and its limits: a depth of H / 2 or more, and 11 bits for x and y. */
static PgxpPosition place(PgxpPoint c, unsigned int word)
{
    PgxpPosition p = {word, 0.0f, 0.0f, 0.0f};
    double z = fmax(c.z, C2_H / 2.0);

    if (z > 0.0)
    {
        p.x = (float)fmin(fmax(C2_OFX / 65536.0 + c.x * C2_H / z, -1024.0), 1023.0);
        p.y = (float)fmin(fmax(C2_OFY / 65536.0 + c.y * C2_H / z, -1024.0), 1023.0);
        p.z = (float)z;
    }

    return p;
}

void port_pgxp_project(int vx, int vy, int vz)
{
    if (pgxp_on())
    {
        sxy[0] = sxy[1];
        sxy[1] = sxy[2];
        sxy[2] = place(transform(vx, vy, vz), (unsigned int)C2_SXY2);
    }
}

void port_pgxp_store(unsigned int address, int reg)
{
    PgxpPosition *p = position_at(address);

    if (p != NULL)
    {
        *p = sxy[reg - 12];
    }
}

void port_pgxp_load(unsigned int address, int reg)
{
    const PgxpPosition *p = position_at(address);

    if (p != NULL)
    {
        sxy[reg - 12] = *p;
    }
}

/* The near clip cuts the edge from vertex `n` to the next one. The game calls this
 * after it writes the rounded position. */
void port_pgxp_clip(void *corner, int n, const short *v0, const short *v1, const short *v2)
{
    PgxpPosition *p = position_at((unsigned int)corner);

    if (p != NULL)
    {
        const short *v[3] = {v0, v1, v2};
        const short *from = v[n], *to = v[(n + 1) % 3];
        PgxpPoint a = transform(from[0], from[1], from[2]);
        PgxpPoint b = transform(to[0], to[1], to[2]);
        double z = C2_H / 2.0;
        double part = (a.z != b.z) ? (z - a.z) / (b.z - a.z) : 0.0;
        PgxpPoint c = {a.x + (b.x - a.x) * part, a.y + (b.y - a.y) * part, z};

        *p = place(c, *(unsigned int *)corner);
    }
}

/* The game calls this after it swaps the words. */
void port_pgxp_swap(void *corner, void *other)
{
    PgxpPosition *p = position_at((unsigned int)corner);
    PgxpPosition *q = position_at((unsigned int)other);

    if ((p != NULL) && (q != NULL))
    {
        PgxpPosition was = *p;

        *p = *q;
        *q = was;
    }
}

/* Other code can write over a position, and a store can report a register that no
 * longer has one. The position counts only while the word is the same. */
void port_pgxp_vertex(char *index, const short *corner, float ofsX, float ofsY)
{
    const PgxpPosition *p = position_at((unsigned int)corner);

    if ((p != NULL) && (p->z > 0.0f) && (p->word == *(const unsigned int *)corner) && (exactCount < MAX_VERTEX_BUFFER_SIZE))
    {
        unsigned short i = (unsigned short)exactCount++;
        PgxpVertex v = {(p->x + ofsX) * p->z, (p->y + ofsY) * p->z, p->z};

        pgxp->exact[i] = v;
        memcpy(index, &i, sizeof(i));
    }
}

/* A triangle with one rounded corner would open a gap beside its neighbours, so it
 * gets `none` at all three. */
static void send(const GrVertex *vertices, int count, PgxpVertex none)
{
    PgxpVertex *stream = pgxp->stream;
    static GLuint buffer;
    GLint bound = 0;
    int i, k;

    for (i = 0; i + 2 < count; i += 3)
    {
        unsigned short index[3];

        for (k = 0; k < 3; k++)
        {
            memcpy(&index[k], &vertices[i + k]._p0, sizeof(index[k]));
        }

        for (k = 0; k < 3; k++)
        {
            stream[i + k] = (index[0] && index[1] && index[2]) ? pgxp->exact[index[k]] : none;
        }
    }

    if (buffer == 0)
    {
        glGenBuffers(1, &buffer);
    }

    /* PsyCross binds its vertex buffer only at start-up */
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &bound);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(stream[0]) * count, stream, GL_STREAM_DRAW);
    glVertexAttribPointer(a_zw, 3, GL_FLOAT, GL_FALSE, sizeof(stream[0]), NULL);
    glEnableVertexAttribArray(a_zw);
    glBindBuffer(GL_ARRAY_BUFFER, bound);
}

/* Where the game splits a polygon, single pixels beside its new corners can stay
 * empty. The first pass draws the edges of the opaque polygons, which fill them.
 * 2D polygons go off screen there: their edges show texels from beside them. */
int port_pgxp_pass(int pass, const GrVertex *vertices, int count)
{
    static const PgxpVertex offScreen = {-30000.0f, -30000.0f, 1.0f};
    static const PgxpVertex none = {0.0f, 0.0f, 0.0f};
    bool edges = (pass == 0);

    if (!pgxp_on())
    {
        return (pass == 0) ? PORT_PGXP_ALL : PORT_PGXP_DONE;
    }

    if (pass == 2)
    {
        glDisableVertexAttribArray(a_zw);
        exactCount = 1;
        return PORT_PGXP_DONE;
    }

    send(vertices, count, edges ? offScreen : none);
    glPolygonMode(GL_FRONT_AND_BACK, edges ? GL_LINE : GL_FILL);

    return edges ? PORT_PGXP_OPAQUE : PORT_PGXP_ALL;
}
