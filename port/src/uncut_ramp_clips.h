/*
 * -uncut: the clips of a block on a ramp, in the disc's paths.drm
 * (uncut_ramp_clips.c).
 */
#ifndef REWRAITHED_UNCUT_RAMP_CLIPS_H
#define REWRAITHED_UNCUT_RAMP_CLIPS_H

#include <stddef.h>

#include "uncut_image.h"    /* UncutReadFile, UncutAddFile */

#define UNCUT_PATHS_DRM "\\kain2\\object\\paths\\paths.drm"

/* The disc's paths.drm (readMain) with April's six clips (readApril). It gives
 * the file to `add` and returns 1. Otherwise it returns 0, and `report` tells
 * why. */
int uncut_ramp_clips(UncutReadFile readMain, UncutReadFile readApril, UncutAddFile add, void *ctx,
                     char *report, size_t reportSize);

#endif
