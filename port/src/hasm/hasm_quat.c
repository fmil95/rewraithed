/*
 * C versions of the quaternion routines in HASM_2.s.
 * port/tests/native/hasm.c compares them with the assembly.
 */
#include "common.h"
#include "Game/HASM.h"
#include "Game/MATH3D.h"
#include "hasm_math.h"

void G2Quat_ToMatrix_S(G2Quat *quat, G2Matrix *matrix)
{
    const G2Quat *q = hasm_input(quat);
    int x = q->x;
    int y = q->y;
    int z = q->z;
    int w = q->w;
    /* 16 bits, as in the GTE */
    short x2 = x << 1;
    short y2 = y << 1;
    short z2 = z << 1;

    int xx = (x2 * x) >> 12;
    int xw = (x2 * w) >> 12;
    int xy = (x2 * y) >> 12;
    int yy = (y2 * y) >> 12;
    int yw = (y2 * w) >> 12;
    int yz = (y2 * z) >> 12;
    int zz = (z2 * z) >> 12;
    int zw = (z2 * w) >> 12;
    int zx = (z2 * x) >> 12;

    matrix->rotScale[0][0] = 4096 - (yy + zz);
    matrix->rotScale[0][1] = xy - zw;
    matrix->rotScale[0][2] = zx + yw;

    matrix->rotScale[1][0] = xy + zw;
    matrix->rotScale[1][1] = 4096 - (xx + zz);
    matrix->rotScale[1][2] = yz - xw;

    matrix->rotScale[2][0] = zx - yw;
    matrix->rotScale[2][1] = yz + xw;
    matrix->rotScale[2][2] = 4096 - (xx + yy);
}

void G2Quat_FromMatrix_S(G2Quat *quat, G2Matrix *matrix)
{
    const short (*m)[3] = hasm_input(matrix);
    int trace = m[0][0] + m[1][1] + m[2][2];
    int root;
    int scale;

    if (trace > 0)
    {
        root = MATH3D_FastSqrt(trace + 4096);
        scale = hasm_divide(0x800000, root);

        quat->x = hasm_scale(scale, m[2][1] - m[1][2]);
        quat->y = hasm_scale(scale, m[0][2] - m[2][0]);
        quat->z = hasm_scale(scale, m[1][0] - m[0][1]);
        quat->w = root >> 1;
    }
    else
    {
        /* start from the largest of x, y and z */
        short *q = &quat->x;
        int i = 0;
        int j;
        int k;

        if (m[0][0] < m[1][1])
        {
            i = 1;
        }

        if (m[i][i] < m[2][2])
        {
            i = 2;
        }

        j = (i + 1) % 3;
        k = (i + 2) % 3;

        root = MATH3D_FastSqrt(m[i][i] - (m[j][j] + m[k][k]) + 4096);
        scale = hasm_divide(0x800000, root);

        q[i] = root >> 1;
        q[j] = hasm_scale(scale, m[j][i] + m[i][j]);
        q[k] = hasm_scale(scale, m[k][i] + m[i][k]);
        quat->w = hasm_scale(scale, m[k][j] - m[j][k]);
    }
}

/*
 * The bits of the order: 0 swaps the first and the last angle, 1 repeats the
 * first axis (as in XYX), 2 is an odd order of the axes, and 3-4 are the first
 * axis.
 */
void G2Quat_FromEuler_S(G2Quat *quat, G2EulerAngles *angles)
{
    const G2EulerAngles *euler = hasm_input(angles);
    int order = euler->order;
    int odd = (order >> 2) & 1;
    int first = (order & 1) ? euler->z : euler->x;
    int second = odd ? -euler->y : euler->y;
    int third = (order & 1) ? euler->x : euler->z;
    int s1 = hasm_sin(first >> 1), c1 = hasm_cos(first >> 1);
    int s2 = hasm_sin(second >> 1), c2 = hasm_cos(second >> 1);
    int s3 = hasm_sin(third >> 1), c3 = hasm_cos(third >> 1);
    int cc = hasm_scale(c1, c3);
    int cs = hasm_scale(c1, s3);
    int sc = hasm_scale(s1, c3);
    int ss = hasm_scale(s1, s3);
    int i = (order >> 3) & 3;
    int j = i + 1 + odd;
    int k = i + 2 - odd;
    short *q = &quat->x;
    int qi, qj, qk, qw;

    if (order & 2)
    {
        qi = hasm_scale(c2, cs + sc);
        qj = hasm_scale(s2, cc + ss);
        qk = hasm_scale(s2, cs - sc);
        qw = hasm_scale(c2, cc - ss);
    }
    else
    {
        /* rounded once, after the sum */
        qi = ((c2 * sc) - (s2 * cs)) >> 12;
        qj = ((c2 * ss) + (s2 * cc)) >> 12;
        qk = ((c2 * cs) - (s2 * sc)) >> 12;
        qw = ((c2 * cc) + (s2 * ss)) >> 12;
    }

    if (j > 2)
    {
        j -= 3;
    }

    if (k > 2)
    {
        k -= 3;
    }

    q[i] = qi;
    q[j] = odd ? -qj : qj;
    q[k] = qk;
    quat->w = qw;
}
