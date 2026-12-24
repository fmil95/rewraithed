/* uncut_ramp_clips.c: April's six clips of a block on a ramp go into the disc's
 * paths.drm. The two objects are small ones of the test's own. The result goes
 * through the game's loader (RESOLVE.c). */
#include "common.h"
#include "Game/LOAD3D.h"

#include "uncut_ramp_clips.h"
#define OBJECT_PATH UNCUT_PATHS_DRM
#include "../common/object_files.h"

#include <stddef.h>

enum { CLIPS = 15, FIRST = 8, LAST = 13 };
enum { MISSING = 1, DAMAGED = 2, SHORT = 4, FEW = 8 };        /* what is wrong with a file */

static int keys(int april, int i)
{
    return ((i >= FIRST) && (i <= LAST)) ? (april ? 10 + i : 1 + i % 2) : 20 + i;
}

/* clip 10 has no sound. The bytes of a clip tell the build and the clip. */
static void make_object(int april, int wrong)
{
    Drm d = { 0 };
    long list;
    int count = (wrong & FEW) ? LAST : CLIPS, i;

    append(&d, sizeof(Object));
    list = append(&d, CLIPS * 4);
    point_at(&d, offsetof(Object, animList), list);
    p16(&d, offsetof(Object, numAnims), count);

    for (i = 0; i < CLIPS; i++)
    {
        int length = 4 * keys(april, i);
        long sound = (i != 10) ? append(&d, 8) : 0, clip;

        if (sound != 0)
        {
            memset(d.body + sound, (april ? 0x80 : 0x40) + i, 8);
        }

        clip = append(&d, sizeof(G2AnimKeylist) + 4 + length);
        d.body[clip] = 1;
        p16(&d, clip + offsetof(G2AnimKeylist, keyCount), ((wrong & SHORT) && (i == 11)) ? 1 : keys(april, i));
        point_at(&d, clip + sizeof(G2AnimKeylist), clip + sizeof(G2AnimKeylist) + 4);
        memset(d.body + clip + sizeof(G2AnimKeylist) + 4, (april ? 100 : 10) + i, (size_t)length);
        point_at(&d, list + i * 4, clip);

        if (sound != 0)
        {
            point_at(&d, clip + offsetof(G2AnimKeylist, fxList), sound);
        }
    }

    save_object(&d, april);

    size[april] /= (wrong & DAMAGED) ? 2 : 1;

    if (wrong & MISSING)
    {
        free(file[april]);
        file[april] = NULL;
    }
}

static int build(void)
{
    char report[200] = "";
    int ok;

    free(served);
    served = NULL;
    ok = uncut_ramp_clips(read_main, read_april, add_file, NULL, report, sizeof(report));
    CHECK(ok == (served != NULL));
    CHECK(strcmp(report, ok ? "blocks go over ramps" : "the block's clips on the disc or on the April disc are not as expected") == 0);

    return ok;
}

static void test_clips(void)
{
    Object *object;
    int i, k;

    scenario = "the six clips are April's";
    make_object(DISC, 0);
    make_object(APRIL, 0);
    CHECK(build());
    LOAD_RelocBinaryData((intptr_t *)served, servedSize);
    object = (Object *)served;
    CHECK(object->numAnims == CLIPS);

    for (i = 0; i < CLIPS; i++)
    {
        G2AnimKeylist *clip = object->animList[i];
        int april = (i >= FIRST) && (i <= LAST);

        CHECK((clip->sectionCount == 1) && (clip->keyCount == keys(april, i)));

        for (k = 0; k < 4 * keys(april, i); k++)
        {
            CHECK(((unsigned char *)clip->sectionData[0])[k] == (april ? 100 : 10) + i);
        }

        /* the sounds have the numbers of the disc's */
        CHECK((i == 10) ? (clip->fxList == NULL) : (*(unsigned char *)clip->fxList == 0x40 + i));
    }
}

static void test_refusals(void)
{
    static const struct
    {
        const char *name;
        int disc, april;
    } row[] =
    {
        { "no file on the disc", MISSING, 0 }, { "no file on the April disc", 0, MISSING }, { "a damaged file on the disc", DAMAGED, 0 },
        { "a damaged file on the April disc", 0, DAMAGED }, { "a clip of April is as short as the disc's", 0, SHORT }, { "too few clips on the disc", FEW, 0 },
        { "too few clips on the April disc", 0, FEW }
    };
    int i;

    for (i = 0; i < COUNT(row); i++)
    {
        scenario = row[i].name;
        make_object(DISC, row[i].disc);
        make_object(APRIL, row[i].april);
        CHECK(!build());
    }
}

int main(void)
{
    test_clips();
    test_refusals();
    free(file[0]);
    free(file[1]);
    puts("PASS ramp_clips");

    return 0;
}
