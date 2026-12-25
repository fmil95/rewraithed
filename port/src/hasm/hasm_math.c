/*
 * C versions of the maths routines in HASM_2.s: sines, rotation matrices and
 * scale. port/tests/native/hasm.c compares them with the assembly.
 *
 * The libgte names are port_<name> here (port/include/port/libgte_game.h).
 */
#include "common.h"
#include "Game/HASM.h"
#include "hasm_math.h"

int rsin(int angle)
{
    return hasm_sin(angle);
}

int rcos(int angle)
{
    return hasm_cos(angle);
}

/* Binary search of the table for the angle that has this cosine */
short MATH3D_racos_S(long cosine)
{
    int target = (cosine >= 0) ? cosine : -cosine;
    int angle = 512;
    int step;

    for (step = 256; step != 0; step >>= 1)
    {
        int found = ecostable[angle + 1024];

        if (found == target)
        {
            break;
        }

        angle += (found > target) ? step : -step;
    }

    return (short)((cosine >= 0) ? angle : 2048 - angle);
}

/* A rotation about z alone */
static MATRIX *rotation_z(int s, int c, MATRIX *m)
{
    m->m[0][0] = c;
    m->m[0][1] = -s;
    m->m[0][2] = 0;

    m->m[1][0] = s;
    m->m[1][1] = c;
    m->m[1][2] = 0;

    m->m[2][0] = 0;
    m->m[2][1] = 0;
    m->m[2][2] = 4096;

    return m;
}

MATRIX *RotMatrix(SVECTOR *rotation, MATRIX *m)
{
    const SVECTOR *r = hasm_input(rotation);
    int sx = hasm_sin(r->vx), cx = hasm_cos(r->vx);
    int sy = hasm_sin(r->vy), cy = hasm_cos(r->vy);
    int sz = hasm_sin(r->vz), cz = hasm_cos(r->vz);
    int cxcz, cxsz, sxcz, sxsz;

    if ((r->vx == 0) && (r->vy == 0))
    {
        return rotation_z(sz, cz, m);
    }

    cxcz = hasm_scale(cx, cz);
    cxsz = hasm_scale(cx, sz);
    sxcz = hasm_scale(sx, cz);
    sxsz = hasm_scale(sx, sz);

    m->m[0][0] = hasm_scale(cy, cz);
    m->m[0][1] = -hasm_scale(cy, sz);
    m->m[0][2] = sy;

    m->m[1][0] = hasm_scale(sy, sxcz) + cxsz;
    m->m[1][1] = cxcz - hasm_scale(sy, sxsz);
    m->m[1][2] = -hasm_scale(sx, cy);

    m->m[2][0] = sxsz - hasm_scale(sy, cxcz);
    m->m[2][1] = hasm_scale(sy, cxsz) + sxcz;
    m->m[2][2] = hasm_scale(cx, cy);

    return m;
}

MATRIX *RotMatrixZYX(SVECTOR *rotation, MATRIX *m)
{
    const SVECTOR *r = hasm_input(rotation);
    int sx = hasm_sin(r->vx), cx = hasm_cos(r->vx);
    int sy = hasm_sin(r->vy), cy = hasm_cos(r->vy);
    int sz = hasm_sin(r->vz), cz = hasm_cos(r->vz);
    int cxcz, cxsz, sxcz, sxsz;

    if ((r->vx == 0) && (r->vy == 0))
    {
        return rotation_z(sz, cz, m);
    }

    cxcz = hasm_scale(cx, cz);
    cxsz = hasm_scale(cx, sz);
    sxcz = hasm_scale(sx, cz);
    sxsz = hasm_scale(sx, sz);

    m->m[0][0] = hasm_scale(cy, cz);
    m->m[0][1] = hasm_scale(sy, sxcz) - cxsz;
    m->m[0][2] = hasm_scale(sy, cxcz) + sxsz;

    m->m[1][0] = hasm_scale(cy, sz);
    m->m[1][1] = hasm_scale(sy, sxsz) + cxcz;
    m->m[1][2] = hasm_scale(sy, cxsz) - sxcz;

    m->m[2][0] = -sy;
    m->m[2][1] = hasm_scale(sx, cy);
    m->m[2][2] = hasm_scale(cx, cy);

    return m;
}

/* Turn two rows of a matrix: a = a * cos - b * sin, b = a * sin + b * cos */
static void rotate_rows(short *a, short *b, int s, int c)
{
    int i;

    for (i = 0; i < 3; i++)
    {
        int x = a[i];
        int y = b[i];

        a[i] = hasm_scale(c, x) - hasm_scale(s, y);
        b[i] = hasm_scale(s, x) + hasm_scale(c, y);
    }
}

MATRIX *RotMatrixX(long r, MATRIX *m)
{
    rotate_rows(m->m[1], m->m[2], hasm_sin(r), hasm_cos(r));

    return m;
}

MATRIX *RotMatrixY(long r, MATRIX *m)
{
    rotate_rows(m->m[2], m->m[0], hasm_sin(r), hasm_cos(r));

    return m;
}

MATRIX *RotMatrixZ(long r, MATRIX *m)
{
    rotate_rows(m->m[0], m->m[1], hasm_sin(r), hasm_cos(r));

    return m;
}

/* Scale the columns. PsyCross's ScaleMatrix scales the rows. */
MATRIX *ScaleMatrix(MATRIX *m, VECTOR *scale)
{
    const VECTOR *v = hasm_input(scale);
    int i;

    for (i = 0; i < 3; i++)
    {
        m->m[i][0] = hasm_scale(v->vx, m->m[i][0]);
        m->m[i][1] = hasm_scale(v->vy, m->m[i][1]);
        m->m[i][2] = hasm_scale(v->vz, m->m[i][2]);
    }

    return m;
}
