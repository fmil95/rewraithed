/*
 * -uncut: levers, doors and monsters of the uncut rooms are there also in a late
 * save.
 *
 * A save knows an object by its UniqueID, in the whole game. Nothing is made with
 * the ID of an object that died or that has a record of its own
 * (INSTANCE_Introduced). The disc gave IDs of the cut rooms to other objects: a
 * dead enemy of city2 had the ID of undrct3's lever. Without its `raziel` a room
 * cannot be the first one that the game loads. Each object here gets an ID
 * that no room has. The ones that a save cannot confuse keep theirs.
 *
 * Called from add_uncut_ids (mod_files.c) at start-up, for each file that the
 * builders made or that comes from the Lost Levels.
 */
#include <stdlib.h>
#include <string.h>

#include "common.h"

#include "uncut_ids.h"
#include "uncut_script.h"

static const struct
{
    const char *room;
    short from, to;
} new_id[] =
{
    { "aluka13", 1333, 96 }, { "lair1", 412, 107 }, { "lair1", 415, 108 }, { "lair2", 432, 109 },
    { "lair2", 434, 129 }, { "lair4", 526, 130 }, { "lair4", 527, 131 }, { "lair4", 529, 132 },
    { "lair4", 530, 133 }, { "lair7", 541, 165 }, { "lair7", 543, 225 }, { "lair10", 506, 242 },
    { "lair10", 507, 260 }, { "lair10", 512, 278 }, { "lair10", 513, 296 }, { "lair10", 514, 314 },
    { "lair10", 515, 334 }, { "lair10", 516, 350 }, { "lair10", 517, 367 }, { "lair10", 518, 384 },
    { "lair11", 473, 671 }, { "lair13", 478, 1032 }, { "lair21", 502, 1038 }, { "lair21", 503, 1215 },
    { "lair21", 504, 1216 }, { "lair21", 505, 1217 }, { "lair25", 468, 1218 }, { "lair30", 463, 1221 },
    { "mrlock3", 902, 1236 }, { "mrlock4", 903, 1248 }, { "mrlock6", 925, 1354 }, { "mrlock6", 993, 1355 },
    { "mrlock9", 1005, 1356 }, { "mrlock10", 1006, 1357 }, { "mrlock12", 1009, 1358 }, { "mrlock12", 1010, 1359 },
    { "retreat3", 597, 1360 }, { "treat12", 594, 1361 }, { "undrct1", 690, 1362 }, { "undrct1", 691, 1363 },
    { "undrct1", 693, 1370 }, { "undrct1", 697, 1408 }, { "undrct1", 698, 1421 }, { "undrct1", 704, 1592 },
    { "undrct1", 706, 2310 }, { "undrct1", 707, 2406 }, { "undrct1", 715, 2407 }, { "undrct2", 736, 2408 },
    { "undrct3", 812, 2409 }, { "undrct3", 815, 2410 }, { "undrct4", 735, 2433 }, { "undrct5", 799, 2537 },
    { "undrct5", 800, 2550 }, { "undrct5", 801, 2551 }, { "undrct5", 803, 2552 }, { "undrct5", 804, 2563 },
    { "undrct9", 840, 2736 }, { "undrct9", 841, 2837 }, { "undrct9", 842, 2838 }, { "undrct9", 843, 2839 },
    { "undrct9", 844, 2840 }, { "undrct12", 833, 2841 }, { "undrct12", 834, 2842 }, { "undrct12", 835, 2843 },
    { "undrct12", 836, 2923 }, { "undrct15", 734, 2924 }, { "undrct17", 744, 2925 }, { "undrct17", 745, 2969 },
    { "undrct17", 746, 2970 }, { "undrct17", 757, 2971 }, { "undrct17", 761, 2997 }, { "undrct17", 762, 2998 },
    { "undrct17", 765, 3026 }, { "undrct17", 766, 3027 }, { "undrct17", 767, 3028 }, { "undrct17", 769, 3029 },
    { "undrct17", 777, 3039 }, { "undrct17", 778, 3229 }, { "undrct17", 785, 3230 }, { "undrct17", 789, 3231 },
    { "undrct17", 796, 3232 }, { "undrct17", 797, 3233 }, { "undrct17", 798, 3234 }, { "undrct20", 737, 3235 },
    { "undrct22", 726, 3246 }, { "undrct22", 727, 3247 }, { "undrct22", 728, 3445 }, { "undrct22", 729, 5463 },
    { "undrct22", 732, 5464 }, { "undrct22", 733, 5465 }
};

int uncut_new_ids(const char *path, unsigned char *data, long size)
{
    unsigned char *file;
    int i, changed = 0;
    char room[64];
    Drm d = { 0 };

    for (i = 0; i < (int)(sizeof(new_id) / sizeof(new_id[0])); i++)
    {
        area_path(new_id[i].room, "drm", room, sizeof(room));

        if (_stricmp(room, path) == 0)
        {
            if ((d.body == NULL) && !level_load(&d, data, size))
            {
                drm_free(&d);
                return -1;
            }

            changed += renumber_intro(&d, new_id[i].from, new_id[i].to);
        }
    }

    file = ((changed > 0) && !d.bad) ? drm_save(&d, &size) : NULL;
    drm_free(&d);

    if (file != NULL)
    {
        memcpy(data, file, (size_t)size);       /* no list grew */
        free(file);
    }

    return ((changed > 0) && (file == NULL)) ? -1 : changed;
}
