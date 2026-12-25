/*
 * C versions of the collision routines in HASM_2.s.
 * port/tests/native/hasm.c compares them with the assembly.
 *
 * The assembly also left its vectors in the GTE's rotation matrix. These do not
 * touch the GTE. The game loads the matrix again after each call.
 */
#include "common.h"
#include "Game/HASM.h"
#include "hasm_math.h"

/* The plane is the points p with normal . p == distance */
void COLLIDE_NearestPointOnPlane_S(SVector *planePoint, SVector *normal, long distance, Position *position)
{
    const Position *p = hasm_input(position);
    const SVector *n = hasm_input(normal);
    int away = distance - hasm_dot(&p->x, &n->x);
    int x = p->x + hasm_scale(away, n->x);
    int y = p->y + hasm_scale(away, n->y);
    int z = p->z + hasm_scale(away, n->z);

    planePoint->x = x;
    planePoint->y = y;
    planePoint->z = z;
}

/* Where the line from oldPos to position crosses the plane. 0: it does not. */
long COLLIDE_IntersectLineAndPlane_S(SVector *planePoint, Position *oldPos, Position *position, SVector *normal, long distance)
{
    Position start = *(const Position *)hasm_input(oldPos);
    const Position *end = hasm_input(position);
    const SVector *n = hasm_input(normal);
    short line[3];
    int height;
    int slope;
    int t;

    line[0] = end->x - start.x;
    line[1] = end->y - start.y;
    line[2] = end->z - start.z;

    height = hasm_dot(&start.x, &n->x) - distance;
    slope = hasm_dot(line, &n->x);

    if (slope == 0)
    {
        return 0;
    }

    t = hasm_divide(-(height << 12), slope);

    if ((t < 0) || (t > 4096))
    {
        return 0;
    }

    planePoint->x = start.x + hasm_scale(t, line[0]);
    planePoint->y = start.y + hasm_scale(t, line[1]);
    planePoint->z = start.z + hasm_scale(t, line[2]);

    return 1;
}

/* Returns how far along the line the point is: 0 is oldPoint and 4096 newPoint */
int COLLIDE_NearestPointOnLine_S(SVector *linePoint, SVECTOR *oldPoint, SVECTOR *newPoint, Position *position)
{
    SVECTOR start = *(const SVECTOR *)hasm_input(oldPoint);
    SVECTOR end = *(const SVECTOR *)hasm_input(newPoint);
    const Position *point = hasm_input(position);
    short line[3];
    int startDot;
    int pointDot;
    int lengthSquared;
    int t;

    line[0] = end.vx - start.vx;
    line[1] = end.vy - start.vy;
    line[2] = end.vz - start.vz;

    startDot = hasm_dot(&start.vx, line);
    pointDot = hasm_dot(&point->x, line);
    lengthSquared = hasm_dot(line, line);

    if (lengthSquared != 0)
    {
        t = hasm_divide(-((startDot - pointDot) << 12), lengthSquared);
    }
    else
    {
        /* A line shorter than 64 units. The assembly does not divide, and goes on
         * with what its registers have: x and y of the line as t, and the three
         * products as the line. */
        t = (int)(((unsigned int)line[1] << 16) | (unsigned short)line[0]);

        line[0] = hasm_saturate16(startDot);
        line[1] = hasm_saturate16(pointDot);
        line[2] = 0;
    }

    if ((t < 0) || (t > 4096))
    {
        SVECTOR *nearest = (t > 0) ? &end : &start;

        linePoint->x = nearest->vx;
        linePoint->y = nearest->vy;
        linePoint->z = nearest->vz;

        return t;
    }

    linePoint->x = start.vx + hasm_scale(t, line[0]);
    linePoint->y = start.vy + hasm_scale(t, line[1]);
    linePoint->z = start.vz + hasm_scale(t, line[2]);

    return t;
}
