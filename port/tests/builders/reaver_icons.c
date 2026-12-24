/* uncut_reaver_icons.c: April's picture of the Reaver joins the disc's object, and the pause screen shows it six times. The two
 * objects are small ones of the test's own. The result goes through the game's loader (RESOLVE.c), its video memory code
 * (AdjustVramCoordsObject) and its HUD (GLYPH.c, HUD_Draw). */
#include "common.h"
#include "Game/CAMERA.h"
#include "Game/FONT.h"
#include "Game/FX.h"
#include "Game/GLYPH.h"
#include "Game/INSTANCE.h"
#include "Game/LOAD3D.h"
#include "Game/OBTABLE.h"
#include "Game/VRAM.h"

#include "uncut_reaver.h"
#include "uncut_reaver_icons.h"
#include "../common/object_files.h"

#include <stddef.h>

enum { TEXTURES = 6, FACES = 2, WIDTH = 16, HEIGHT = 34, CRM = 36 + WIDTH * HEIGHT * 2, TUNE = 0x60, PAUSE = 6 };

static unsigned char *picture, *served[2];      /* April's texture. The object and the texture that are served */
static long pictureSize, servedSize[2];

/* The colour of a corner of an icon (0 to 5) */
static long corner(int icon, int n)
{
    return 0x100000 * (n + 1) + 0x10 * icon + 1;
}

static void make_object(int april)
{
    Drm d = { 0 };
    long models, tune, model, faces, textures, i;

    append(&d, sizeof(Object));
    models = append(&d, 8);
    tune = append(&d, TUNE + (april ? TUNE : 0));
    p16(&d, offsetof(Object, numModels), april ? 2 : 1);
    point_at(&d, offsetof(Object, modelList), models);
    point_at(&d, offsetof(Object, data), tune);
    point_at(&d, models, append(&d, sizeof(Model)));

    for (i = 0; i < TUNE / 4; i++)
    {
        p32(&d, tune + i * 4, (april ? 0x5000 : 0x4000) + i);
    }

    for (i = 0; i < 4; i++)
    {
        p16(&d, offsetof(Object, vramSize) + i * 2, -1);
    }

    if (april)
    {
        model = append(&d, sizeof(Model));
        faces = append(&d, FACES * sizeof(MFace));
        textures = append(&d, TEXTURES * sizeof(TextureMT3));
        point_at(&d, models + 4, model);
        p32(&d, model + offsetof(Model, numVertices), 4);
        p32(&d, model + offsetof(Model, numFaces), FACES);
        point_at(&d, model + offsetof(Model, faceList), faces);
        point_at(&d, model + offsetof(Model, startTextures), textures);
        point_at(&d, model + offsetof(Model, endTextures), textures + TEXTURES * (long)sizeof(TextureMT3));

        for (i = 0; i < FACES; i++)
        {
            d.body[faces + i * (long)sizeof(MFace) + offsetof(MFace, flags)] = 7;
            point_at(&d, faces + i * (long)sizeof(MFace) + offsetof(MFace, color), textures + i * 3 * (long)sizeof(TextureMT3));
        }

        for (i = 0; i < TEXTURES; i++)
        {
            d.body[textures + i * (long)sizeof(TextureMT3) + offsetof(TextureMT3, u0)] = (unsigned char)(i * 8);
            p16(&d, textures + i * (long)sizeof(TextureMT3) + offsetof(TextureMT3, tpage), 0x8);        /* x 512 */
            p16(&d, textures + i * (long)sizeof(TextureMT3) + offsetof(TextureMT3, clut), 0x20);
        }

        for (i = 0; i < 24; i++)
        {
            p32(&d, tune + TUNE + i * 4, corner((int)i / 4, i % 4));
        }

        p16(&d, offsetof(Object, vramSize), 0);
        p16(&d, offsetof(Object, vramSize) + 2, 0);
        p16(&d, offsetof(Object, vramSize) + 4, WIDTH);
        p16(&d, offsetof(Object, vramSize) + 6, HEIGHT);
    }

    save_object(&d, april);
}

static void make_files(void)
{
    make_object(0);
    make_object(1);
    free(picture);
    picture = malloc(CRM);
    memset(picture, 0x5A, CRM);
    pictureSize = CRM;
}

static unsigned char *read_main(void *ctx, const char *path, long *length)
{
    (void)ctx;
    CHECK(strcmp(path, UNCUT_SREAVR_DRM) == 0);

    return copy_of(file[DISC], size[DISC], length);
}

static unsigned char *read_april(void *ctx, const char *path, long *length)
{
    int texture = strcmp(path, UNCUT_SREAVR_CRM) == 0;

    (void)ctx;
    CHECK(texture || (strcmp(path, UNCUT_SREAVR_DRM) == 0));

    return texture ? copy_of(picture, pictureSize, length) : copy_of(file[APRIL], size[APRIL], length);
}

static void add_file(void *ctx, const char *path, const unsigned char *data, long length)
{
    int texture = strcmp(path, UNCUT_SREAVR_CRM) == 0;

    (void)ctx;
    CHECK((served[texture] == NULL) && (texture || (strcmp(path, UNCUT_SREAVR_DRM) == 0)));
    served[texture] = copy_of(data, length, &servedSize[texture]);
}

static int build(void)
{
    char report[200] = "";
    int ok, i;

    for (i = 0; i < 2; i++)
    {
        free(served[i]);
        served[i] = NULL;
    }

    ok = uncut_reaver_icons(read_main, read_april, add_file, NULL, report, sizeof(report));
    CHECK((ok == (served[0] != NULL)) && (ok == (served[1] != NULL)));
    CHECK(strcmp(report, ok ? "the pictures of the Reavers in the pause screen" :
        "the Reaver of the disc or of the April disc is not as expected") == 0);

    return ok;
}

/* --- the game around the HUD --- */

GameTracker gameTrackerX;
FontTracker fontTracker;
Camera theCamera;
ObjectAccess objectAccess[32];
unsigned long debugRazielFlags1, debugRazielFlags2, debugRazielFlags3;

static Instance raziel;
static unsigned long abilities;
static ObjectTracker trackers[48];
static int uncut, slices;

int port_has_flag(const char *name)
{
    return uncut && (strcmp(name, "-uncut") == 0);
}

uintptr_t INSTANCE_Query(Instance *instance, int query)
{
    CHECK(instance == &raziel);

    return (query == queryRazielAbilities) ? abilities : 0;
}

int port_dc_is_external_model(Model *model)
{
    (void)model;

    return 0;
}

void __wrap_FX_DrawModel(Object *object, int model_num, SVector *rotation, SVector *position, SVector *offset, int transflag)
{
    (void)object;
    (void)model_num;
    (void)rotation;
    (void)position;
    (void)offset;
    (void)transflag;
    slices++;
}

void FONT_Flush(void) {}
void FONT_SetCursor(short x, short y) { (void)x; (void)y; }
void FONT_SetColorIndex(int index) { (void)index; }
void FONT_Print(const char *format, ...) { (void)format; }

static POLY_GT4 drawn[16];

/* One frame of the HUD: the pictures that it draws */
static int frame(int mode)
{
    static PrimPool pool;
    static unsigned long *ot[64];

    gameTrackerX.gameMode = mode;
    gameTrackerX.timeMult = 4096;
    gameTrackerX.primPool = &pool;
    gameTrackerX.drawOT = ot;
    pool.nextPrim = (unsigned long *)drawn;
    pool.lastPrim = (unsigned long *)&drawn[COUNT(drawn)];
    slices = 0;
    HUD_Draw();

    return (int)((POLY_GT4 *)pool.nextPrim - drawn);
}

static void frames(int mode, int n)
{
    while (n-- > 0)
    {
        frame(mode);
    }
}

static int is_dark(const POLY_GT4 *p)
{
    return (p->r0 == 0x18) && (p->g0 == 0x18) && (p->b0 == 0x18) && ((*(long *)&p->r3 & 0xFFFFFF) == 0x181818);
}

static void test_picture(void)
{
    ReaverTuneData *tune;
    Object *object;
    TextureMT3 *texture;
    int i;

    scenario = "the picture joins the disc's object";
    make_files();
    CHECK(build());
    CHECK((servedSize[1] == CRM) && (memcmp(served[1], picture, CRM) == 0));
    object = (Object *)served[0];
    LOAD_RelocBinaryData((long *)served[0], servedSize[0]);
    CHECK((object->numModels == 2) && (object->vramSize.x == 0) && (object->vramSize.y == 0));
    CHECK((object->vramSize.w == WIDTH) && (object->vramSize.h == HEIGHT));
    CHECK((object->modelList[0]->numFaces == 0) && (object->modelList[0]->startTextures == NULL));
    CHECK((object->modelList[1]->numSegments == 0) && (object->modelList[1]->numFaces == FACES));
    CHECK(object->modelList[1]->endTextures - object->modelList[1]->startTextures == TEXTURES);
    tune = (ReaverTuneData *)object->data;

    for (i = 0; i < TUNE / 4; i++)
    {
        CHECK(((long *)tune)[i] == 0x4000 + i);         /* the disc's colours stay */
    }

    /* The game moves the picture to its place in video memory, 64 to the right and 32 down */
    AdjustVramCoordsObject(512, 0, 576, 32, object);
    texture = FX_GetTextureObject(object, 1, 1);
    CHECK(texture == object->modelList[1]->startTextures + 5);
    CHECK((texture->u0 == 40) && (texture->v0 == 32) && ((texture->tpage & 0x1F) == 9));

    objectAccess[22].object = object;
    trackers[7].object = object;
    trackers[7].objectStatus = OBJECTTRACKER_USED;
    trackers[7].vramBlock = &trackers;
    gameTrackerX.GlobalObjects = trackers;
    gameTrackerX.playerInstance = &raziel;
}

static void test_pause(void)
{
    static const int element[] = { 3, 4, 5, 6, 7, 8 };  /* from left to right */
    int i, k;

    scenario = "the pause screen without -uncut";
    abilities = 0x3FC08;
    uncut = 0;
    frames(PAUSE, 60);
    CHECK((frame(PAUSE) == 0) && (slices == 5));
    frames(0, 60);
    CHECK((frame(0) == 0) && (slices == 0));

    scenario = "the pause screen";
    uncut = 1;
    CHECK(frame(0) == 0);                               /* not in play */
    CHECK(frame(PAUSE) != 0 || frame(PAUSE) != 0);
    CHECK(drawn[0].y0 < 0);                             /* they come from above */
    frames(PAUSE, 60);

    for (i = 0; i < COUNT(element); i++)
    {
        abilities = 0x8 | REAVER_BIT(element[i]);
        CHECK((frame(PAUSE) == 6) && (slices == 5));

        for (k = 0; k < 6; k++)
        {
            CHECK((drawn[k].x0 == 328 + k * 24) && (drawn[k].x3 == 352 + k * 24) && (drawn[k].y0 == 20) && (drawn[k].y3 == 52));
            CHECK(drawn[k].tpage == FX_GetTextureObject((Object *)objectAccess[22].object, 1, 1)->tpage);
            CHECK(is_dark(&drawn[k]) == (k != i));
        }

        CHECK(((*(long *)&drawn[i].r0 & 0xFFFFFF) == corner(i, 0)) && ((*(long *)&drawn[i].r1 & 0xFFFFFF) == corner(i, 1)));
        CHECK(((*(long *)&drawn[i].r2 & 0xFFFFFF) == corner(i, 2)) && ((*(long *)&drawn[i].r3 & 0xFFFFFF) == corner(i, 3)));
    }

    scenario = "no place in video memory";
    trackers[7].vramBlock = NULL;
    CHECK(frame(PAUSE) == 0);
    trackers[7].vramBlock = &trackers;
    trackers[7].objectStatus = OBJECTTRACKER_LOADING_VRAM;
    CHECK(frame(PAUSE) == 0);
    trackers[7].objectStatus = OBJECTTRACKER_USED;
    CHECK(frame(PAUSE) == 6);

    scenario = "the disc's own object";
    ((Object *)objectAccess[22].object)->numModels = 1;
    CHECK(frame(PAUSE) == 0);
    ((Object *)objectAccess[22].object)->numModels = 2;

    scenario = "back in play";
    frames(0, 60);
    CHECK(frame(0) == 0);
}

/* a file that is not as expected: nothing is served */
static void test_refusals(void)
{
    static const struct { const char *name; int april; long at; int value; } spoiled[] =
    {
        { "the disc's object has a picture", 0, offsetof(Object, vramSize), 0 },
        { "the disc's object has two models", 0, offsetof(Object, numModels), 2 },
        { "April's object has one model", 1, offsetof(Object, numModels), 1 },
        { "April's picture is wider", 1, offsetof(Object, vramSize) + 4, 32 },
        { "April's picture has another height", 1, offsetof(Object, vramSize) + 6, 33 },
        { "April's picture has another place", 1, offsetof(Object, vramSize), 4 }
    };
    Drm d = { 0 };
    int i;

    for (i = 0; i < COUNT(spoiled); i++)
    {
        scenario = spoiled[i].name;
        make_files();
        CHECK(drm_load(&d, file[spoiled[i].april], size[spoiled[i].april]));
        p16(&d, spoiled[i].at, spoiled[i].value);
        save_object(&d, spoiled[i].april);
        CHECK(!build());
    }

    for (i = 0; i < 4; i++)
    {
        static const char *const what[] = { "April's picture has another face", "a part of a texture at the end", "a face without a texture",
            "a face's texture after the last" };
        long model, textures, at;

        scenario = what[i];
        make_files();
        CHECK(drm_load(&d, file[APRIL], size[APRIL]));
        model = ptr(&d, ptr(&d, offsetof(Object, modelList)) + 4);
        textures = ptr(&d, model + offsetof(Model, startTextures));
        at = (i == 0) ? model + offsetof(Model, numFaces) : (i == 1) ? model + offsetof(Model, endTextures) :
            ptr(&d, model + offsetof(Model, faceList)) + (long)sizeof(MFace) + offsetof(MFace, color);
        append(&d, 8);
        p32(&d, at, (i == 0) ? 3 : (i == 1) ? textures + TEXTURES * (long)sizeof(TextureMT3) + 4 : (i == 2) ? 0 : textures + 4 * (long)sizeof(TextureMT3));
        save_object(&d, APRIL);
        CHECK(!build());
    }

    scenario = "the texture is cut short";
    make_files();
    pictureSize = CRM - 2;
    CHECK(!build());

    scenario = "no texture";
    free(picture);
    picture = NULL;
    CHECK(!build());

    for (i = 0; i < 2; i++)
    {
        scenario = "an object is cut short, or missing";
        make_files();
        size[i] -= 60;
        CHECK(!build());
        free(file[i]);
        file[i] = NULL;
        CHECK(!build());
    }
}

int main(void)
{
    test_picture();
    test_pause();
    test_refusals();
    puts("PASS reaver icons");

    return 0;
}
