/*
 * C versions of the visibility routines in HASM_2.s.
 * port/tests/native/hasm.c compares them with the assembly.
 */
#include "common.h"
#include "Game/HASM.h"
#include "Game/GAMELOOP.h"
#include "hasm_bsp.h"
#include "hasm_math.h"

#define NODE_HAS_CHILDREN   0x1     /* a leaf does not */

#define MAX_NODES           1024    /* waiting. Two for each level of the tree at most */
#define MAX_LEAVES          1024    /* PolytopeList */

/* The view volume has five planes: the near one and two sides in one matrix, and
 * the other two sides in the next. A sphere is in front of a plane, or crosses
 * it, when its centre is less than its radius behind. */
static int in_front(const MATRIX *normals, int planes, const short *centre, const int *distances, int limit)
{
    int i;

    for (i = 0; i < planes; i++)
    {
        if (hasm_dot(normals->m[i], centre) - distances[i] <= limit)
        {
            return 0;
        }
    }

    return 1;
}

int hasm_sphere_in_view(const Position *centre, int radius, const CameraCore *camera)
{
    const MATRIX *normals = camera->vvNormalWorVecMat;
    const int *distances = (const int *)camera->vvPlaneConsts;
    int depth = hasm_dot(normals[0].m[0], &centre->x) - distances[0];

    return (depth < camera->farPlane + radius) &&
        in_front(&normals[0], 3, &centre->x, &distances[0], -radius) &&
        in_front(&normals[1], 2, &centre->x, &distances[3], -radius);
}

/* From the camera to the corners of the view volume's far side */
static void far_corners(const CameraCore *camera, short corners[4][3])
{
    int depth = (depthQFogFar < camera->farPlane) ? depthQFogFar : camera->farPlane;
    int scale = hasm_divide(depth << 15, camera->projDistance);
    short left = ((camera->leftX - 160) * scale) >> 15;
    short right = ((camera->rightX - 160) * scale) >> 15;
    short top = ((camera->topY - 120) * scale) >> 15;
    short bottom = ((camera->bottomY - 120) * scale) >> 15;
    short screen[4][3];
    int i;
    int j;

    screen[0][0] = left;
    screen[0][1] = top;
    screen[1][0] = right;
    screen[1][1] = top;
    screen[2][0] = right;
    screen[2][1] = bottom;
    screen[3][0] = left;
    screen[3][1] = bottom;

    for (i = 0; i < 4; i++)
    {
        screen[i][2] = depth;

        for (j = 0; j < 3; j++)
        {
            corners[i][j] = hasm_saturate16(hasm_dot(((const MATRIX *)camera->cwTransform2)->m[j], screen[i]));
        }
    }
}

/* Is all of the view on the camera's side of a node's plane, by more than `error`?
 * `height` is the camera's height over the plane. */
static int view_on_one_side(const BSPNode *node, short corners[4][3], int height, int error)
{
    int front = height >= 0;
    int i;

    if (front ? (height <= error) : (height >= error))
    {
        return 0;
    }

    for (i = 0; i < 4; i++)
    {
        int corner = hasm_dot(corners[i], &node->a) + height;

        if (front ? (corner <= error) : (corner >= error))
        {
            return 0;
        }
    }

    return 1;
}

/* Lists the leaves of a BSP tree that the camera can see, the nearest ones first */
void BSP_MarkVisibleLeaves_S(BSPTree *bsp, Camera *camera, PolytopeList *polytopeList)
{
    const CameraCore *core = &camera->core;
    const MATRIX *normals = core->vvNormalWorVecMat;
    BSPNode *waiting[MAX_NODES];
    int numWaiting = 0;
    int numLeaves = 0;
    int shifting = gameTrackerX.gameData.asmData.MorphTime != 1000;
    int spectral = shifting || (gameTrackerX.gameData.asmData.MorphType != 0);
    int distances[5];       /* of the planes, which here go through the camera */
    short corners[4][3];
    int i;

    for (i = 0; i < 5; i++)
    {
        distances[i] = hasm_dot(normals[i / 3].m[i % 3], &core->position.x);
    }

    far_corners(core, corners);

    waiting[numWaiting++] = bsp->bspRoot;

    while (numWaiting > 0)
    {
        BSPNode *node = waiting[--numWaiting];
        int limit = -(short)node->sphere.radius;
        int height;
        void *nearSide;
        void *farSide;
        int error;

        /* the terrain moves during a plane shift */
        if (shifting)
        {
            limit -= 2048;
        }

        if (!in_front(&normals[0], 3, &node->sphere.position.x, &distances[0], limit) ||
            !in_front(&normals[1], 2, &node->sphere.position.x, &distances[3], limit))
        {
            continue;
        }

        if (!(node->flags & NODE_HAS_CHILDREN))
        {
            if (numLeaves < MAX_LEAVES)
            {
                polytopeList->polytope[numLeaves++] = node;
            }

            continue;
        }

        height = hasm_dot(&core->position.x, &node->a) - node->d;

        if (height >= 0)
        {
            nearSide = node->front;
            farSide = node->back;
            error = spectral ? node->front_spectral_error : node->front_material_error;
        }
        else
        {
            nearSide = node->back;
            farSide = node->front;
            error = spectral ? node->back_spectral_error : node->back_material_error;
        }

        /* the last one in is the next one out */
        if ((farSide != NULL) && !view_on_one_side(node, corners, height, error))
        {
            waiting[numWaiting++] = farSide;
        }

        if (nearSide != NULL)
        {
            waiting[numWaiting++] = nearSide;
        }
    }

    polytopeList->numPolytopes = numLeaves;
}
