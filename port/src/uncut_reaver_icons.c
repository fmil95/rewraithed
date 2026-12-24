/*
 * -uncut: the six Reavers in the pause screen, as in the April 14, 1999 prototype.
 * Each element has a small picture. It has its colours when Raziel has the element,
 * else it is dark grey.
 *
 * April's sreavr.drm has the picture as a second model, a texture (sreavr.crm)
 * and the colours of its corners after the colours of the blades. At start-up
 * the three go into the disc's object, which has none of them. The picture
 * takes 16 x 34 of the video memory for objects. Without a place there, or
 * without the April disc, the pause screen has no pictures.
 *
 * April's test of the abilities is two bits off, and lights Sunlight for the
 * Spectral Reaver. Here each picture shows its own element.
 *
 * Called from add_uncut_april_clips (mod_files.c) at start-up, and from HUD_Draw
 * (GLYPH.c, fixup).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common.h"
#include "Game/CAMERA.h"
#include "Game/FX.h"
#include "Game/INSTANCE.h"
#include "Game/OBTABLE.h"

#include "uncut_reaver.h"
#include "uncut_reaver_icons.h"

extern GameTracker gameTrackerX;

int port_has_flag(const char *name);  /* pc_main.c */

#define ICONS           (REAVER_LAST - REAVER_FIRST + 1)
#define ICON_WIDTH      24
#define ICON_HEIGHT     32
#define ICON_X          328
#define ICON_Y          20      /* in the pause screen */
#define ICON_AWAY       -64
#define ICON_DARK       0x181818
#define ICON_MODEL      1
#define ICON_TEXTURE    1
#define SREAVR          22      /* objectAccess */
#define PAUSE           6       /* gameMode */

/* the texture, in halfwords */
#define BLOCK_WIDTH     16
#define BLOCK_HEIGHT    34
#define TEXTURE_FACES   2
#define FACE_TEXTURES   3

/* --- start-up --- */

static int has_block(Drm *d, int x, int y, int w, int h)
{
    long at = offsetof(Object, vramSize);

    return (g16(d, at) == x) && (g16(d, at + 2) == y) && (g16(d, at + 4) == w) && (g16(d, at + 6) == h);
}

/* a pointer in the copy to the place in it that April's pointer had */
static void copy_ptr(Drm *d, long at, long to)
{
    p32(d, at, to);
    add_reloc(d, at);
}

static int add_picture(Drm *d, Drm *april)
{
    long from, first, bytes, model, faces, textures, models, tune, i;

    if ((g16(d, offsetof(Object, numModels)) != 1) || !has_block(d, -1, -1, -1, -1) ||
        (g16(april, offsetof(Object, numModels)) != ICON_MODEL + 1) || !has_block(april, 0, 0, BLOCK_WIDTH, BLOCK_HEIGHT))
    {
        return 0;
    }

    from = ptr(april, ptr(april, offsetof(Object, modelList)) + ICON_MODEL * 4);
    first = ptr(april, from + offsetof(Model, startTextures));
    bytes = ptr(april, from + offsetof(Model, endTextures)) - first;

    if ((bytes <= 0) || (bytes % (long)sizeof(TextureMT3) != 0) || (g32(april, from + offsetof(Model, numFaces)) != TEXTURE_FACES))
    {
        return 0;
    }

    /* FX_GetTextureObject needs the faces and the textures alone, so the copy has
     * no vertices and no segments */
    model = append(d, sizeof(Model));
    faces = copy_in(d, april, ptr(april, from + offsetof(Model, faceList)), TEXTURE_FACES * (long)sizeof(MFace));
    textures = copy_in(d, april, first, bytes);
    p32(d, model + offsetof(Model, numFaces), TEXTURE_FACES);
    copy_ptr(d, model + offsetof(Model, faceList), faces);
    copy_ptr(d, model + offsetof(Model, startTextures), textures);
    copy_ptr(d, model + offsetof(Model, endTextures), textures + bytes);

    for (i = 0; i < TEXTURE_FACES; i++)
    {
        long color = i * (long)sizeof(MFace) + offsetof(MFace, color);
        long texture = ptr(april, ptr(april, from + offsetof(Model, faceList)) + color) - first;

        if ((texture < 0) || (texture > bytes - FACE_TEXTURES * (long)sizeof(TextureMT3)))
        {
            return 0;
        }

        copy_ptr(d, faces + color, textures + texture);
    }

    models = move_to_end(d, offsetof(Object, modelList), 4, (ICON_MODEL + 1) * 4);
    add_reloc(d, models);
    copy_ptr(d, models + ICON_MODEL * 4, model);
    p16(d, offsetof(Object, numModels), ICON_MODEL + 1);

    /* the disc's data ends before the colours of the pictures */
    tune = move_to_end(d, offsetof(Object, data), offsetof(ReaverTuneData, icon_colors), sizeof(ReaverTuneData));

    for (i = offsetof(ReaverTuneData, icon_colors); i < (long)sizeof(ReaverTuneData); i += 4)
    {
        p32(d, tune + i, g32(april, ptr(april, offsetof(Object, data)) + i));
    }

    p16(d, offsetof(Object, vramSize), 0);
    p16(d, offsetof(Object, vramSize) + 2, 0);
    p16(d, offsetof(Object, vramSize) + 4, BLOCK_WIDTH);
    p16(d, offsetof(Object, vramSize) + 6, BLOCK_HEIGHT);

    return !d->bad && !april->bad;
}

int uncut_reaver_icons(UncutReadFile readMain, UncutReadFile readApril, UncutAddFile add, void *ctx,
                       char *report, size_t reportSize)
{
    long mainSize = 0, aprilSize = 0, textureSize = 0, size;
    unsigned char *mainFile = readMain(ctx, UNCUT_SREAVR_DRM, &mainSize), *aprilFile = readApril(ctx, UNCUT_SREAVR_DRM, &aprilSize);
    unsigned char *texture = readApril(ctx, UNCUT_SREAVR_CRM, &textureSize), *out = NULL;
    Drm d = { 0 }, april = { 0 };

    if ((texture != NULL) && (textureSize == CRM_HEADER + BLOCK_WIDTH * BLOCK_HEIGHT * 2) && drm_load(&d, mainFile, mainSize) &&
        drm_load(&april, aprilFile, aprilSize) && add_picture(&d, &april) && ((out = drm_save(&d, &size)) != NULL))
    {
        add(ctx, UNCUT_SREAVR_DRM, out, size);
        add(ctx, UNCUT_SREAVR_CRM, texture, textureSize);
    }

    snprintf(report, reportSize, "%s", (out != NULL) ? "the pictures of the Reavers in the pause screen" :
        "the Reaver of the disc or of the April disc is not as expected");
    free(out);
    drm_free(&d);
    drm_free(&april);
    free(mainFile);
    free(aprilFile);
    free(texture);

    return out != NULL;
}

/* --- in play --- */

/* the Reaver's object, when its picture is in video memory */
static Object *picture(void)
{
    Object *object = (Object *)objectAccess[SREAVR].object;
    int i;

    for (i = 0; (object != NULL) && (object->numModels > ICON_MODEL) && (i < 48); i++)
    {
        ObjectTracker *tracker = &gameTrackerX.GlobalObjects[i];

        if ((tracker->object == object) && (tracker->objectStatus == OBJECTTRACKER_USED) && (tracker->vramBlock != NULL))
        {
            return object;
        }
    }

    return NULL;
}

void port_uncut_reaver_hud(void)
{
    static short y = ICON_AWAY, speed;
    short accl;
    unsigned long has;
    Object *object;
    int i;

    if (!port_has_flag("-uncut"))
    {
        return;
    }

    CriticalDampValue(5, &y, (gameTrackerX.gameMode == PAUSE) ? ICON_Y : ICON_AWAY, &speed, &accl, 8);

    if ((y <= ICON_AWAY) || ((object = picture()) == NULL))
    {
        return;
    }

    has = INSTANCE_Query(gameTrackerX.playerInstance, queryRazielAbilities);

    for (i = 0; i < ICONS; i++)
    {
        const unsigned long *c = &((ReaverTuneData *)object->data)->icon_colors[i * 4];
        int x = ICON_X + i * ICON_WIDTH, lit = (has & REAVER_BIT(REAVER_FIRST + i)) != 0;

        FX_SetupPolyGT4(x, y, x + ICON_WIDTH, y + ICON_HEIGHT, 2, FX_GetTextureObject(object, ICON_MODEL, ICON_TEXTURE),
            lit ? c[0] : ICON_DARK, lit ? c[1] : ICON_DARK, lit ? c[2] : ICON_DARK, lit ? c[3] : ICON_DARK);
    }
}
