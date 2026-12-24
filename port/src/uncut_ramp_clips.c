/*
 * -uncut: the clips that move and tilt a block on a ramp (uncut_ramp.c).
 *
 * All blocks share the clips of the object `paths`. The disc has six of them
 * (8 to 13) with one or two keys only. April's disc has them complete. They go to
 * the end of the disc's paths.drm, and the disc's sounds of the six stay.
 *
 * Called from add_uncut_april_clips (mod_files.c) at start-up.
 */
#include "common.h"

#include "uncut_ramp_clips.h"
#include "uncut_spirit_cast.h"  /* copy_keylist, change_object */

#define FIRST_CLIP      8
#define LAST_CLIP       13
#define K_KEYS          0x04    /* G2AnimKeylist */

static int add_clips(Drm *d, Drm *april)
{
    long list = ptr(d, ANIM_LIST), aprilList = ptr(april, ANIM_LIST), old, clip, sounds;
    int i;

    if ((list == 0) || (aprilList == 0) || (g16(d, NUM_ANIMS) <= LAST_CLIP))
    {
        return 0;
    }

    for (i = FIRST_CLIP; i <= LAST_CLIP; i++)
    {
        old = ptr(d, list + i * 4);
        sounds = ptr(d, old + KEYLIST_FX);

        if ((old == 0) || (g16(d, old + K_KEYS) >= g16(april, ptr(april, aprilList + i * 4) + K_KEYS)) || ((clip = copy_keylist(d, april, i)) == 0))
        {
            return 0;
        }

        p32(d, clip + KEYLIST_FX, sounds);
        p32(d, list + i * 4, clip);

        if (sounds != 0)
        {
            add_reloc(d, clip + KEYLIST_FX);
        }
    }

    return !d->bad && !april->bad;
}

int uncut_ramp_clips(UncutReadFile readMain, UncutReadFile readApril, UncutAddFile add, void *ctx,
                     char *report, size_t reportSize)
{
    return change_object(readMain, readApril, add, ctx, UNCUT_PATHS_DRM, add_clips, "blocks go over ramps",
                         "the block's clips on the disc or on the April disc are not as expected", report, reportSize);
}
