/* The disc's and April's file of one object, for the builders that join two builds of it (uncut_image.h). */
#ifndef REWRAITHED_TEST_OBJECT_FILES_H
#define REWRAITHED_TEST_OBJECT_FILES_H

#include "uncut_image.h"
#include "check.h"

#include <stdlib.h>
#include <string.h>

enum { DISC, APRIL };

static unsigned char *file[2];
static long size[2];

static void point_at(Drm *d, long at, long target)
{
    p32(d, at, target);
    add_reloc(d, at);
}

static void save_object(Drm *d, int which)
{
    CHECK(!d->bad);
    free(file[which]);
    file[which] = drm_save(d, &size[which]);
    drm_free(d);
}

/* a reader's answer: a copy, which the caller frees, or NULL */
static unsigned char *copy_of(const unsigned char *data, long length, long *copied)
{
    unsigned char *copy = (data != NULL) ? malloc((size_t)length) : NULL;

    if (copy != NULL)
    {
        memcpy(copy, data, (size_t)length);
        *copied = length;
    }

    return copy;
}

#endif
