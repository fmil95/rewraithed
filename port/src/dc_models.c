/*
 * Raziel's and Kain's models from the Dreamcast version, drawn with their
 * own 256 x 256 textures.
 *
 * With "Use DC models" on (DreamcastModels in rewraithed.ini), they are read
 * from the user's Dreamcast disc, a GDI dump in the "dreamcast" folder next
 * to the game (port/shared/dc_disc.c): the two object files from its
 * BIGFILE.DAT, the textures they use from TEXTURES.VQ. When the game has
 * loaded one of these objects
 * (STREAM_LoadObjectReturn, through a fixup), its model is replaced by the
 * Dreamcast one, which has the same skeleton (segments), so the game's own
 * animations drive it.
 *
 * The Dreamcast object files have the game's layout; only the texture
 * records of the faces differ. There, a record holds three UVs as the top
 * halves of floats (0 to 1) and a texture number, which is the 0x4800-byte
 * slot of TEXTURES.VQ at number * 0x4800. Each record is rewritten in place
 * as a PSX TextureMT3, which the drawing code copies into the primitives:
 * UVs 0-255 over the 256 x 256 texture, and a texture page with bit 15 set
 * and the port's texture number in its low 5 bits. PsyCross draws such
 * primitives from that texture (port/psycross/psyx_port.cpp,
 * PsyX_PortExtTexture) instead of from VRAM. The replacement model lives
 * outside the game's memory, so the object relocation and the VRAM moves
 * skip it (port_dc_is_external_model, fixups in MEMPACK.c and VRAM.c).
 *
 * These models have layers, such as the cape over the chest, and faces that turn
 * their back: the Dreamcast draws them with a depth buffer and from both sides. The
 * PSX sorts whole faces, and parts of a layer came through the next one, so the
 * drawing code knows these models by their address and does as the Dreamcast
 * (hasm_is_port_model, port/src/hasm/hasm_polygon.h; port/psycross/pgxp.cpp).
 */
#include "common.h"
#include "port/memory_map.h"
#include "settings.h"
#include "dc_disc.h"
#include "Game/OBTABLE.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* bigfile hashes of the two objects on the Dreamcast disc (its names do not
 * hash as the game's do), and the name each object file carries */
static const struct
{
    const char *name;
    unsigned long hash;
    const char *tag;
} dc_objects[] = {
    { "raziel", 0x90850620, "raziel__" },
    { "kain", 0x797909D0, "kain____" },
};

/* port/psycross/psyx_port.cpp */
void PsyX_PortSetExtTexture(int slot, const unsigned char *rgba, int width, int height);

#define DC_TEXTURE_SIZE   256
#define DC_TEXTURE_SLOT   0x4800
#define DC_MAX_TEXTURES   32
#define DC_MAX_MODELS     4

typedef struct
{
    char name[16];
    int tried;              /* the Dreamcast model was looked for */
    int failed;             /* not there, or not usable: not tried again */
    Model *model;
    Model *psx;             /* the object's own model, for F11 */
} DcModel;

static DcModel dc_models[DC_MAX_MODELS];
static int dc_model_count;

static int dc_texture_ids[DC_MAX_TEXTURES];    /* Dreamcast number of each port slot */
static int dc_texture_count;

int port_dc_is_external_model(Model *model)
{
    int i;

    for (i = 0; i < dc_model_count; i++)
    {
        if ((dc_models[i].model != NULL) && (dc_models[i].model == model))
        {
            return 1;
        }
    }

    return 0;
}

/* the Dreamcast disc, opened the first time a model is wanted */
static DcDisc *dc_disc;
static int dc_disc_tried;

static DcDisc *dc_open_disc(void)
{
    char gdi[600];
    char problem[700];

    if (!dc_disc_tried)
    {
        dc_disc_tried = 1;

        if (!dc_disc_locate(gdi, sizeof(gdi), problem, sizeof(problem)))
        {
            printf("[rewraithed] Dreamcast models: %s\n", problem);
        }
        else if ((dc_disc = dc_disc_open(gdi)) == NULL)
        {
            printf("[rewraithed] Dreamcast models: %s is not a readable Soul Reaver disc\n", gdi);
        }
        else
        {
            printf("[rewraithed] Dreamcast models from %s\n", gdi);
        }
    }

    return dc_disc;
}

/* Morton order, x in the even bits and y in the odd: the order of the
 * blocks in these textures (checked against the models' UVs) */
static int twiddle(int x, int y)
{
    int v = 0;
    int i;

    for (i = 0; i < 8; i++)
    {
        v |= ((x >> i) & 1) << (2 * i);
        v |= ((y >> i) & 1) << (2 * i + 1);
    }

    return v;
}

/* a 256 x 256 VQ texture (ARGB1555 codebook of 2x2 blocks) to RGBA */
static void decode_vq(const unsigned char *slot, unsigned char *rgba)
{
    const unsigned char *book = slot;
    const unsigned char *index = slot + 2048;
    int bx;
    int by;
    int k;

    for (by = 0; by < DC_TEXTURE_SIZE / 2; by++)
    {
        for (bx = 0; bx < DC_TEXTURE_SIZE / 2; bx++)
        {
            int entry = index[twiddle(bx, by)];

            /* the block's texels, in twiddled order (x first) */
            for (k = 0; k < 4; k++)
            {
                int x = bx * 2 + (k & 1);
                int y = by * 2 + (k >> 1);
                unsigned int c = book[(entry * 4 + k) * 2] | (book[(entry * 4 + k) * 2 + 1] << 8);
                unsigned char *p = &rgba[(y * DC_TEXTURE_SIZE + x) * 4];

                p[0] = (unsigned char)(((c >> 10) & 31) * 255 / 31);
                p[1] = (unsigned char)(((c >> 5) & 31) * 255 / 31);
                p[2] = (unsigned char)((c & 31) * 255 / 31);
                p[3] = (c & 0x8000) ? 255 : 0;
            }
        }
    }
}

/* the port's texture number for a Dreamcast one, loading it the first time;
 * -1 if it cannot be loaded */
static int dc_texture_slot(int id)
{
    unsigned char *slot;
    unsigned char *rgba;
    int i;

    for (i = 0; i < dc_texture_count; i++)
    {
        if (dc_texture_ids[i] == id)
        {
            return i;
        }
    }

    if (dc_texture_count >= DC_MAX_TEXTURES)
    {
        return -1;
    }

    slot = (unsigned char *)malloc(DC_TEXTURE_SLOT);

    if ((slot == NULL) || (dc_open_disc() == NULL) || !dc_disc_read_textures(dc_disc, (long)id * DC_TEXTURE_SLOT, DC_TEXTURE_SLOT, slot))
    {
        printf("[rewraithed] Dreamcast texture %d missing\n", id);
        free(slot);
        return -1;
    }

    rgba = (unsigned char *)malloc(DC_TEXTURE_SIZE * DC_TEXTURE_SIZE * 4);

    if (rgba == NULL)
    {
        free(slot);
        return -1;
    }

    decode_vq(slot, rgba);
    PsyX_PortSetExtTexture(dc_texture_count, rgba, DC_TEXTURE_SIZE, DC_TEXTURE_SIZE);

    free(slot);
    free(rgba);

    dc_texture_ids[dc_texture_count] = id;

    return dc_texture_count++;
}

/* a UV stored as the top half of a float, to 0-255 over the texture */
static unsigned char dc_uv(unsigned short half)
{
    unsigned int bits = (unsigned int)half << 16;
    float f;
    int v;

    memcpy(&f, &bits, sizeof(f));
    v = (int)floorf(f * DC_TEXTURE_SIZE);

    return (unsigned char)((v < 0) ? 0 : ((v > 255) ? 255 : v));
}

/* a Dreamcast texture record, rewritten in place as a PSX one */
static int dc_convert_texture(TextureMT3 *texture)
{
    unsigned short words[7];
    int slot;

    memcpy(words, texture, sizeof(words));

    slot = dc_texture_slot(words[6] & 0x1FFF);

    if (slot < 0)
    {
        return 0;
    }

    texture->u0 = dc_uv(words[0]);
    texture->v0 = dc_uv(words[1]);
    texture->u1 = dc_uv(words[2]);
    texture->v1 = dc_uv(words[3]);
    texture->u2 = dc_uv(words[4]);
    texture->v2 = dc_uv(words[5]);
    texture->clut = 0;

    /* 16-bit texture page (the GPU needs no palette); bit 15 and the slot
     * send it to the port's texture */
    texture->tpage = (unsigned short)(0x8000 | (2 << 7) | slot);
    texture->pad1 = 0;
    texture->sortPush = 0;

    /* the colour lighting starts from (GPU code of a lit textured triangle) */
    texture->color = 0x34808080;

    return 1;
}

/* --- joints --- */

/* Each vertex moves with one bone, and where a limb bends far the faces between two
 * bones fold: the cape's hem stood out from the raised arms as a hard corner. The
 * vertices of a limb whose neighbours are on the next bone of it follow both: half
 * their own bone, and half those of their neighbours, the nearest ones the most. Not
 * the chest, which would come through the cape over it. */
#define DC_VERTEX_BONES 4

typedef struct
{
    int vertex;
    int count;
    int bone[DC_VERTEX_BONES];          /* the first is its own */
    float weight[DC_VERTEX_BONES];
    float position[DC_VERTEX_BONES][3]; /* in the space of each of them */
} DcJointVertex;

/* the joints of Raziel's arms and legs: two bones each */
static const unsigned char dc_raziel_joints[][2] = {
    { 28, 29 }, { 29, 30 }, { 30, 31 }, { 38, 39 }, { 39, 40 }, { 40, 41 },
    { 5, 6 }, { 6, 7 }, { 7, 8 }, { 8, 9 }, { 5, 10 }, { 10, 11 }, { 11, 12 }, { 12, 13 },
};

static Model *dc_joint_model;
static DcJointVertex *dc_joint_vertices;
static int dc_joint_count;

/* 1: both are on one limb bone, 2: on two that a joint connects, 0: neither */
static int dc_connected(int a, int b)
{
    int i;

    for (i = 0; i < (int)(sizeof(dc_raziel_joints) / sizeof(dc_raziel_joints[0])); i++)
    {
        int j0 = dc_raziel_joints[i][0];
        int j1 = dc_raziel_joints[i][1];

        if ((a == b) && ((a == j0) || (a == j1)))
        {
            return 1;
        }

        if (((a == j0) && (b == j1)) || ((a == j1) && (b == j0)))
        {
            return 2;
        }
    }

    return 0;
}

static void dc_add_weight(DcJointVertex *joint, int bone, float weight)
{
    int i;

    for (i = 0; (i < joint->count) && (joint->bone[i] != bone); i++)
    {
    }

    if (i == DC_VERTEX_BONES)
    {
        i = 0;
    }
    else if (i == joint->count)
    {
        joint->bone[i] = bone;
        joint->weight[i] = 0.0f;
        joint->count++;
    }

    joint->weight[i] += weight;
}

static void dc_find_joint_vertices(Model *model)
{
    long n = model->numVertices;
    float (*pivot)[3] = calloc(model->numSegments, sizeof(*pivot));
    float (*rest)[3] = calloc(n, sizeof(*rest));
    int *bone = (int *)calloc(n, sizeof(int));
    unsigned char *neighbours = (unsigned char *)calloc(n * n, 1);
    DcJointVertex *joints = (DcJointVertex *)calloc(n, sizeof(DcJointVertex));
    long i;
    long j;
    int k;

    if ((pivot != NULL) && (rest != NULL) && (bone != NULL) && (neighbours != NULL) && (joints != NULL))
    {
        /* the model at rest: every bone at its pivot, without a rotation */
        for (i = 0; i < model->numSegments; i++)
        {
            Segment *segment = &model->segmentList[i];
            int parent = segment->parent;

            pivot[i][0] = segment->px + (((parent >= 0) && (parent < i)) ? pivot[parent][0] : 0.0f);
            pivot[i][1] = segment->py + (((parent >= 0) && (parent < i)) ? pivot[parent][1] : 0.0f);
            pivot[i][2] = segment->pz + (((parent >= 0) && (parent < i)) ? pivot[parent][2] : 0.0f);

            for (j = segment->firstVertex; (segment->lastVertex != -1) && (j <= segment->lastVertex) && (j < n); j++)
            {
                bone[j] = i;
                rest[j][0] = pivot[i][0] + model->vertexList[j].vertex.x;
                rest[j][1] = pivot[i][1] + model->vertexList[j].vertex.y;
                rest[j][2] = pivot[i][2] + model->vertexList[j].vertex.z;
            }
        }

        for (i = 0; i < model->numFaces; i++)
        {
            const Face *face = &model->faceList[i].face;

            neighbours[face->v0 * n + face->v1] = neighbours[face->v1 * n + face->v0] = 1;
            neighbours[face->v1 * n + face->v2] = neighbours[face->v2 * n + face->v1] = 1;
            neighbours[face->v2 * n + face->v0] = neighbours[face->v0 * n + face->v2] = 1;
        }

        for (i = 0; i < n; i++)
        {
            DcJointVertex *joint = &joints[dc_joint_count];
            float total = 0.0f;
            int bends = 0;
            int pass;

            memset(joint, 0, sizeof(*joint));
            joint->vertex = i;
            dc_add_weight(joint, bone[i], 0.5f);

            for (pass = 0; pass < 2; pass++)
            {
                for (j = 0; j < n; j++)
                {
                    int connected = neighbours[i * n + j] ? dc_connected(bone[i], bone[j]) : 0;
                    float x = rest[j][0] - rest[i][0];
                    float y = rest[j][1] - rest[i][1];
                    float z = rest[j][2] - rest[i][2];
                    float nearness = 1.0f / fmaxf(sqrtf(x * x + y * y + z * z), 4.0f);

                    if (connected == 0)
                    {
                        continue;
                    }

                    if (pass == 0)
                    {
                        total += nearness;
                        bends |= connected == 2;
                    }
                    else
                    {
                        dc_add_weight(joint, bone[j], 0.5f * nearness / total);
                    }
                }
            }

            if (!bends)
            {
                continue;
            }

            for (k = 0; k < joint->count; k++)
            {
                joint->position[k][0] = rest[i][0] - pivot[joint->bone[k]][0];
                joint->position[k][1] = rest[i][1] - pivot[joint->bone[k]][1];
                joint->position[k][2] = rest[i][2] - pivot[joint->bone[k]][2];
            }

            dc_joint_count++;
        }

        dc_joint_model = model;
        dc_joint_vertices = joints;
        joints = NULL;
    }

    free(pivot);
    free(rest);
    free(bone);
    free(neighbours);
    free(joints);
}

/* PIPE3D: before the model is drawn with these bones. The vertices at its joints go
 * to where all their bones take them, in the space of their own bone, so that whatever
 * draws the model needs to know nothing about it. */
void port_dc_pose(Model *model, MATRIX *bones)
{
    int i;

    if ((model != dc_joint_model) || (model == NULL))
    {
        return;
    }

    for (i = 0; i < dc_joint_count; i++)
    {
        const DcJointVertex *joint = &dc_joint_vertices[i];
        const MATRIX *own = &bones[joint->bone[0]];
        Position *vertex = (Position *)&model->vertexList[joint->vertex].vertex;
        float m[3][3];
        float d[3] = { 0.0f, 0.0f, 0.0f };      /* from the own bone's origin, in the world */
        float result[3];
        float det;
        int k;
        int r;

        for (k = 0; k < joint->count; k++)
        {
            const MATRIX *bone = &bones[joint->bone[k]];
            const float *p = joint->position[k];

            for (r = 0; r < 3; r++)
            {
                d[r] += joint->weight[k] * ((bone->m[r][0] * p[0] + bone->m[r][1] * p[1] + bone->m[r][2] * p[2]) / 4096.0f +
                    (float)(bone->t[r] - own->t[r]));
            }
        }

        for (r = 0; r < 3; r++)
        {
            m[r][0] = own->m[r][0] / 4096.0f;
            m[r][1] = own->m[r][1] / 4096.0f;
            m[r][2] = own->m[r][2] / 4096.0f;
        }

        /* the inverse, as bones can have a scale */
        det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) +
            m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);

        if (fabsf(det) < 0.001f)
        {
            memcpy(result, joint->position[0], sizeof(result));
        }
        else
        {
            result[0] = (d[0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) + d[1] * (m[0][2] * m[2][1] - m[0][1] * m[2][2]) +
                d[2] * (m[0][1] * m[1][2] - m[0][2] * m[1][1])) / det;
            result[1] = (d[0] * (m[1][2] * m[2][0] - m[1][0] * m[2][2]) + d[1] * (m[0][0] * m[2][2] - m[0][2] * m[2][0]) +
                d[2] * (m[0][2] * m[1][0] - m[0][0] * m[1][2])) / det;
            result[2] = (d[0] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]) + d[1] * (m[0][1] * m[2][0] - m[0][0] * m[2][1]) +
                d[2] * (m[0][0] * m[1][1] - m[0][1] * m[1][0])) / det;
        }

        vertex->x = (short)floorf(fmaxf(fminf(result[0], 32000.0f), -32000.0f) + 0.5f);
        vertex->y = (short)floorf(fmaxf(fminf(result[1], 32000.0f), -32000.0f) + 0.5f);
        vertex->z = (short)floorf(fmaxf(fminf(result[2], 32000.0f), -32000.0f) + 0.5f);
    }
}

/* --- the skin under the cowl --- */

/* Raziel's jaw, throat and shoulders under the cowl come through it when he moves, so
 * the game hides them until he lowers it to devour a soul. It has a list of their
 * numbers in the PlayStation model (cowlList, RAZIEL.c). In this one those are parts of
 * the cape and of the right leg, and the disc marks the skin itself: flag 0x10. */
#define DC_COVERED_FACES 64

static Model *dc_covered_model;
static MFace *dc_covered[DC_COVERED_FACES];
static int dc_covered_count;

static void dc_find_covered_skin(Model *model)
{
    long i;

    dc_covered_model = model;
    dc_covered_count = 0;

    for (i = 0; (i < model->numFaces) && (dc_covered_count < DC_COVERED_FACES); i++)
    {
        if (model->faceList[i].flags & 0x10)
        {
            dc_covered[dc_covered_count++] = &model->faceList[i];
        }
    }
}

/* razSetCowlNoDraw (RAZLIB.c). Returns 0 for a model that the game's list is for. */
int port_dc_hide_skin(Model *model, int hide)
{
    int i;

    if ((model == NULL) || (model != dc_covered_model))
    {
        return 0;
    }

    for (i = 0; i < dc_covered_count; i++)
    {
        dc_covered[i]->flags = (dc_covered[i]->flags & ~0x10) | (hide ? 0x10 : 0);
    }

    return 1;
}

static int dc_contains(const unsigned char *data, long size, const char *text)
{
    long n = (long)strlen(text);
    long i;

    for (i = 0; i + n <= size; i++)
    {
        if (memcmp(data + i, text, n) == 0)
        {
            return 1;
        }
    }

    return 0;
}

static Model *dc_load_model(const char *name)
{
    unsigned char *raw;
    unsigned char *data;
    unsigned char *converted;
    Object *object;
    Model *model;
    long size;
    long numRelocs;
    long table;
    long i;

    raw = NULL;

    if (dc_open_disc() == NULL)
    {
        return NULL;
    }

    for (i = 0; i < (long)(sizeof(dc_objects) / sizeof(dc_objects[0])); i++)
    {
        if (_stricmp(dc_objects[i].name, name) == 0)
        {
            raw = dc_disc_read_bigfile(dc_disc, dc_objects[i].hash, &size);

            /* the object's own name inside: another release of the disc
             * may have other files at that hash */
            if ((raw != NULL) && !dc_contains(raw, size, dc_objects[i].tag))
            {
                printf("[rewraithed] Dreamcast %s: not found on this disc\n", name);
                free(raw);
                raw = NULL;
            }
        }
    }

    if (raw == NULL)
    {
        return NULL;
    }

    /* the relocation table (LOAD_RelocBinaryData): a count, the offsets of
     * the pointers in the data, padded to whole 2048-byte blocks */
    numRelocs = *(long *)raw;
    table = ((numRelocs + 512) / 512) * 512 * 4;

    if ((numRelocs <= 0) || (table >= size))
    {
        free(raw);
        return NULL;
    }

    /* at a PSX-style address: the drawing code tells texture pointers from
     * colours by their sign */
    data = (unsigned char *)port_extra_alloc(size - table);

    if (data == NULL)
    {
        printf("[rewraithed] Dreamcast %s: no room left for it\n", name);
        free(raw);
        return NULL;
    }

    memcpy(data, raw + table, size - table);

    for (i = 0; i < numRelocs; i++)
    {
        long offset = ((long *)raw)[1 + i];

        if ((offset >= 0) && (offset + 4 <= size - table))
        {
            *(intptr_t *)(data + offset) += (intptr_t)data;
        }
    }

    free(raw);

    object = (Object *)data;

    if (object->numModels < 1)
    {
        return NULL;
    }

    model = object->modelList[0];

    /* each record once: faces share them */
    converted = (unsigned char *)calloc((model->endTextures - model->startTextures) + 1, 1);

    for (i = 0; i < model->numFaces; i++)
    {
        MFace *face = &model->faceList[i];
        TextureMT3 *texture = (TextureMT3 *)face->color;
        long index;

        if (!(face->flags & 0x2) || (texture < model->startTextures) || (texture >= model->endTextures))
        {
            continue;
        }

        index = texture - model->startTextures;

        if ((converted != NULL) && !converted[index])
        {
            converted[index] = 1;

            if (!dc_convert_texture(texture))
            {
                free(converted);
                printf("[rewraithed] Dreamcast %s: a texture is missing, keeping the PlayStation model\n", name);
                return NULL;
            }
        }
    }

    free(converted);

    /* Lit from the vertex normals, as the PlayStation model's faces are (flag
     * 0x1, smooth shading). Without it the drawing code lit each face flat
     * from its face normal, a darker path; the Dreamcast vertex normals are
     * the game's own normal table, as the PlayStation ones. Those with flag 0x10
     * stay hidden: port_dc_hide_skin. */
    for (i = 0; i < model->numFaces; i++)
    {
        model->faceList[i].flags |= 0x1;
    }

    if ((_stricmp(name, "raziel") == 0) && (model->numSegments > 41))
    {
        dc_find_joint_vertices(model);
        dc_find_covered_skin(model);
    }

    /* the rest of the object file (animations, scripts) stays unused */
    return model;
}

/* the Dreamcast model for one of the two objects, loaded the first time */
static void dc_try_load(DcModel *dc, Model *psx)
{
    if (dc->tried)
    {
        return;
    }

    dc->tried = 1;
    dc->model = dc_load_model(dc->name);
    dc->failed = (dc->model == NULL);

    if ((dc->model != NULL) && (dc->model->numSegments != psx->numSegments))
    {
        printf("[rewraithed] Dreamcast %s has %ld segments, not %ld: not used\n", dc->name,
            (long)dc->model->numSegments, (long)psx->numSegments);
        dc->failed = 1;
    }

    if (!dc->failed)
    {
        printf("[rewraithed] Dreamcast model for %s: %ld vertices, %ld faces\n", dc->name,
            (long)dc->model->numVertices, (long)dc->model->numFaces);
    }
}

/* STREAM_LoadObjectReturn: an object has been loaded */
void port_dc_object_loaded(char *name, Object *object)
{
    DcModel *dc = NULL;
    int i;

    /* a level's object list may spell the name in either case (the game
     * compares object names with strcmpi) */
    if ((_stricmp(name, "raziel") != 0) && (_stricmp(name, "kain") != 0))
    {
        return;
    }

    if ((object == NULL) || (object->numModels < 1))
    {
        return;
    }

    for (i = 0; i < dc_model_count; i++)
    {
        if (_stricmp(dc_models[i].name, name) == 0)
        {
            dc = &dc_models[i];
        }
    }

    if (dc == NULL)
    {
        if (dc_model_count >= DC_MAX_MODELS)
        {
            return;
        }

        dc = &dc_models[dc_model_count++];
        memset(dc, 0, sizeof(*dc));
        snprintf(dc->name, sizeof(dc->name), "%s", name);
    }

    /* kept even with the models off, so that F11 can turn them on */
    dc->psx = object->modelList[0];

    if (!port_settings.dcModels)
    {
        return;
    }

    dc_try_load(dc, dc->psx);

    if (!dc->failed)
    {
        object->modelList[0] = dc->model;
    }
}

/* F11 (video_hotkeys.c): the Dreamcast models on or off while playing. The
 * objects are looked up again, as Kain's may have gone with its level. */
void port_dc_set_enabled(int on)
{
    int i;

    port_settings.dcModels = on;

    for (i = 0; i < dc_model_count; i++)
    {
        DcModel *dc = &dc_models[i];
        char objectName[9];
        Object *object;
        size_t n = strlen(dc->name);

        /* object names are 8 characters, padded with '_' */
        memset(objectName, '_', 8);
        objectName[8] = 0;
        memcpy(objectName, dc->name, (n < 8) ? n : 8);

        for (n = 0; n < 8; n++)
        {
            objectName[n] = (char)tolower((unsigned char)objectName[n]);
        }

        object = OBTABLE_FindObject(objectName);

        if ((object == NULL) || (object->numModels < 1) || (dc->psx == NULL))
        {
            continue;
        }

        if (on)
        {
            dc_try_load(dc, dc->psx);

            if (!dc->failed)
            {
                object->modelList[0] = dc->model;
            }
        }
        else
        {
            object->modelList[0] = dc->psx;
        }
    }
}
