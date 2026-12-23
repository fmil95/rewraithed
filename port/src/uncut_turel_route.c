/*
 * -uncut: Turel's way through the Smokestack arena (mrlock6).
 *
 * Two shelves go down to the pit in steps of 320, and one ramp joins all of
 * it. The game's planner takes such a step for clear ground, because it
 * looks 256 over and under a line. So Turel finds his own way, as Dumah does.
 *
 * uncut_turel_scene.c gives the arena markers with the flag of the bosses'
 * own markers (0x1000), which the planner does not read. The rest of a
 * marker's number is the index of the next marker on the way to the first
 * one, which is on the ramp. No marker is on the narrow steps: their ends are
 * too tight for him. A throw can land him there, and then he steps down.
 *
 * Called from uncut_turel.c.
 */
#include "uncut_turel.h"
#include "Game/COLLIDE.h"
#include "Game/MATH3D.h"
#include "Game/STREAM.h"

#include <stdlib.h>

#define BOSS_MARKER         0x1000      /* PlanMkr.id */
#define WALK_STEP           50          /* between two looks at the floor */
#define WALK_RISE           60          /* the floor can rise or drop so much in one: a monster slides from 40 on */
#define CHEST               300         /* the height where a pillar stops him */
#define FAR_BELOW           3000        /* the floor under a Raziel in the air */
#define ANY_HEIGHT          0x7FFF
#define STEP_DOWN           300         /* a step of the arena is 320 high */

int port_uncut_turel_line(Level *level, Position *start, Position *end, int type)
{
    PCollideInfo pcollideInfo;
    SVECTOR oldPoint;
    SVECTOR newPoint;

    oldPoint.vx = start->x;
    oldPoint.vy = start->y;
    oldPoint.vz = start->z;

    newPoint.vx = end->x;
    newPoint.vy = end->y;
    newPoint.vz = end->z;

    pcollideInfo.oldPoint = &oldPoint;
    pcollideInfo.newPoint = &newPoint;

    pcollideInfo.collideType = type;

    pcollideInfo.instance = NULL;
    pcollideInfo.inst = NULL;

    COLLIDE_PointAndWorld(&pcollideInfo, level);

    end->z = newPoint.vz;

    return pcollideInfo.type != 0;
}

/* `at` goes to the floor, from `up` over it to `down` under it */
static int find_floor(Level *level, Position *at, int up, int down)
{
    Position start;

    start = *at;

    start.z += up;
    at->z -= down;

    return port_uncut_turel_line(level, &start, at, 1);
}

static int can_walk(Level *level, Position *from, Position *to)
{
    Position at;
    Position end;
    int count;
    int i;

    at = *from;
    end = *to;

    at.z += CHEST;
    end.z += CHEST;

    if (port_uncut_turel_line(level, &at, &end, 1) != 0)
    {
        return 0;
    }

    count = (MATH3D_LengthXY(to->x - from->x, to->y - from->y) / WALK_STEP) + 1;

    at.z = from->z;

    for (i = 1; i <= count; i++)
    {
        at.x = from->x + (((to->x - from->x) * i) / count);
        at.y = from->y + (((to->y - from->y) * i) / count);

        if (find_floor(level, &at, WALK_RISE, WALK_RISE) == 0)
        {
            return 0;
        }
    }

    return abs(at.z - to->z) < WALK_RISE;
}

/* the index of the nearest of his markers that is not over `height`, or -1.
 * With `free` he can walk between it and `at`. */
static int nearest_marker(Level *level, Position *at, int height, int free)
{
    PlanMkr *marker;
    long dist;
    long best;
    int found;
    int i;

    marker = level->PlanMarkerList;

    best = 0x7FFFFFFF;

    found = -1;

    for (i = 0; i < level->NumberOfPlanMarkers; i++, marker++)
    {
        dist = MATH3D_LengthXYZ(marker->pos.x - at->x, marker->pos.y - at->y, marker->pos.z - at->z);

        if (((marker->id & BOSS_MARKER)) && (marker->pos.z <= height) && (dist < best) && ((free == 0) || (can_walk(level, at, &marker->pos) != 0)))
        {
            best = dist;

            found = i;
        }
    }

    return found;
}

/* the marker after `from` on the way to `to` */
static int marker_after(PlanMkr *marker, int from, int to)
{
    int next;

    for (; (next = marker[to].id & ~BOSS_MARKER) != to; to = next)
    {
        if (next == from)
        {
            return to;
        }
    }

    return marker[from].id & ~BOSS_MARKER;
}

int port_uncut_turel_route(Instance *instance, Instance *enemy, Position *next)
{
    Level *level;
    PlanMkr *marker;
    int at;
    int goal;
    int after;
    int way;

    level = STREAM_GetLevelWithID(instance->currentStreamUnitID);

    *next = enemy->position;

    if (find_floor(level, next, WALK_RISE, FAR_BELOW) == 0)
    {
        return TUREL_NO_WAY;
    }

    if (can_walk(level, &instance->position, next) != 0)
    {
        return TUREL_WAY;
    }

    marker = level->PlanMarkerList;

    at = nearest_marker(level, &instance->position, ANY_HEIGHT, 1);

    if (at < 0)
    {
        at = nearest_marker(level, &instance->position, instance->position.z - STEP_DOWN, 0);

        if (at < 0)
        {
            return TUREL_NO_WAY;
        }

        *next = marker[at].pos;

        return TUREL_WAY_DOWN;
    }

    way = TUREL_WAY;

    goal = nearest_marker(level, next, ANY_HEIGHT, 1);

    if (goal < 0)
    {
        goal = nearest_marker(level, next, ANY_HEIGHT, 0);

        way = TUREL_WAY_NEAR;
    }

    /* the last marker on the way that he can walk to from here */
    while (at != goal)
    {
        after = marker_after(marker, at, goal);

        if (can_walk(level, &instance->position, &marker[after].pos) == 0)
        {
            break;
        }

        at = after;
    }

    *next = marker[at].pos;

    return way;
}
