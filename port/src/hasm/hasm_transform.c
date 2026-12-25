/*
 * C version of the routine in HASM_1.s that puts an animated model's vertices on
 * the screen and lights them.
 * port/tests/native/hasm.c compares it with the assembly.
 */
#include "common.h"
#include "Game/HASM.h"
#include "Game/VM.h"
#include "hasm_math.h"

#define WHITE               0x34FFFFFF
#define COLOR_IS_FINAL      0x40000000  /* in Instance.perVertexColor: takes no light */

/* a * b. The bones have scales, so the result can be out of range. */
static void multiply(const MATRIX *a, const MATRIX *b, MATRIX *result)
{
    int i;
    int j;

    for (j = 0; j < 3; j++)
    {
        short column[3];

        column[0] = b->m[0][j];
        column[1] = b->m[1][j];
        column[2] = b->m[2][j];

        for (i = 0; i < 3; i++)
        {
            result->m[i][j] = hasm_saturate16(hasm_dot(a->m[i], column));
        }
    }
}

/* The GTE takes the vertices of a bone to the camera. */
static void set_bone(const MATRIX *camera, const MATRIX *bone)
{
    MATRIX m;
    short position[3];
    int t[3];
    int i;

    multiply(camera, bone, &m);

    for (i = 0; i < 3; i++)
    {
        position[i] = bone->t[i];
    }

    for (i = 0; i < 3; i++)
    {
        t[i] = hasm_saturate16(camera->t[i] + hasm_dot(camera->m[i], position));
    }

    gte_SetRotMatrix(&m);
    gte_ldtr(t[0], t[1], t[2]);
}

static void set_bone_light(const MATRIX *light, const MATRIX *bone)
{
    MATRIX m;

    multiply(light, bone, &m);
    gte_SetLightMatrix(&m);
}

/* How far the colours go to the fog's: by the depth of the last vertex, or all of
 * the model alike while it fades */
static int set_fog(void)
{
    if (modelFadeValue != 0)
    {
        gte_lddp(modelFadeValue);

        return modelFadeValue;
    }

    return MFC2(8);
}

static void project_three(const MVertex *vertex, PVertex *out, long *flag)
{
    gte_ldv3(&vertex[0], &vertex[1], &vertex[2]);
    gte_rtpt();
    gte_stsxy3(&out[0], &out[1], &out[2]);
    gte_stsz3(&out[0].otz, &out[1].otz, &out[2].otz);
    gte_stflg(flag);
}

static void project_one(const MVertex *vertex, PVertex *out, long *flag)
{
    gte_ldv0(vertex);
    gte_rtps();
    gte_stsxy(out);
    gte_stsz(&out->otz);
    gte_stflg(flag);
}

/* A white model in the instance's light */
static void light_three(const MVertex *vertex, CVECTOR *out)
{
    int fog = set_fog();

    gte_ldv3(&gNormalList[vertex[0].normal], &gNormalList[vertex[1].normal], &gNormalList[vertex[2].normal]);

    if (fog != 0)
    {
        gte_ncdt();
    }
    else
    {
        gte_nct();
    }

    gte_strgb3(&out[0], &out[1], &out[2]);
}

static void light_one(const MVertex *vertex, CVECTOR *out)
{
    int fog = set_fog();

    gte_ldv0(&gNormalList[vertex->normal]);

    if (fog != 0)
    {
        gte_ncds();
    }
    else
    {
        gte_ncs();
    }

    gte_strgb(out);
}

/* A vertex with a colour of its own */
static void light_colored(const MVertex *vertex, const CVECTOR *color, int fog, CVECTOR *out)
{
    if (*(const unsigned int *)color & COLOR_IS_FINAL)
    {
        *out = *color;
        return;
    }

    gte_ldv0(&gNormalList[vertex->normal]);
    gte_ldrgb(color);

    if (fog != 0)
    {
        gte_ncds();
    }
    else
    {
        gte_nccs();
    }

    gte_strgb(out);
}

/*
 * Each segment's vertices go to `poolVertex`, and their colours to `vertexColor` if
 * there is one. Returns the GTE's error flags that all of the vertices have.
 *
 * Three vertices at a time share the errors of any of them, and the fog of the
 * third one. The game looks like this, so the groups stay as they are.
 */
long PIPE3D_TransformAnimatedInstanceVertices_S(VertexPool *vertexPool, PVertex *poolVertex, Model *model, MATRIX *wcTransform,
    MATRIX *matrixPool, MATRIX *lm, CVECTOR *vertexColor, CVECTOR *perVertexColor)
{
    const MVertex *vertices = (const MVertex *)vertexPool;
    long flags = -1;
    int i;

    if (vertexColor != NULL)
    {
        MTC2(WHITE, 6);
    }

    for (i = 0; i < model->numSegments; i++)
    {
        const Segment *segment = &model->segmentList[i];
        const MVertex *vertex = &vertices[(unsigned short)segment->firstVertex];
        int left = segment->lastVertex - (unsigned short)segment->firstVertex + 1;
        int fog = 0;
        int single;

        if (segment->lastVertex == -1)
        {
            continue;
        }

        if (vertexColor != NULL)
        {
            set_bone_light(lm, &matrixPool[i]);
        }

        set_bone(wcTransform, &matrixPool[i]);

        for (; left >= 3; left -= 3)
        {
            long flag;

            project_three(vertex, poolVertex, &flag);
            flags &= flag;

            if ((vertexColor != NULL) && (perVertexColor != NULL))
            {
                fog = set_fog();
                light_colored(&vertex[0], &perVertexColor[0], fog, &vertexColor[0]);
                light_colored(&vertex[1], &perVertexColor[1], fog, &vertexColor[1]);
                light_colored(&vertex[2], &perVertexColor[2], fog, &vertexColor[2]);
                perVertexColor += 3;
                vertexColor += 3;
            }
            else if (vertexColor != NULL)
            {
                light_three(vertex, vertexColor);
                vertexColor += 3;
            }

            vertex += 3;
            poolVertex += 3;
        }

        for (single = 0; single < left; single++)
        {
            long flag;

            project_one(vertex, poolVertex, &flag);
            flags &= flag;

            if ((vertexColor != NULL) && (perVertexColor != NULL))
            {
                /* The assembly does not do this again for the second one, which so has
                 * the fog of its own depth while the model fades. */
                if (single == 0)
                {
                    fog = set_fog();
                }

                light_colored(vertex, perVertexColor, fog, vertexColor);
                perVertexColor++;
                vertexColor++;
            }
            else if (vertexColor != NULL)
            {
                light_one(vertex, vertexColor);
                vertexColor++;
            }

            vertex++;
            poolVertex++;
        }
    }

    return flags;
}
