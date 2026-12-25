/*
 * -uncut: ways between rooms as in the prototypes, in seven groups:
 *
 *  - The snow canyon leads to the Smokestack (uncut_smokestack.c), with two
 *    caves beside it (uncut_morlock_caves.c). The Oracle's Cave opens from
 *    Dumah's area (uncut_oracle_route.c), which also has the Stone Forge
 *    (uncut_stone_forge.c). In the retail game the canyon leads to the
 *    Oracle's Cave, and nothing leads to the Smokestack. The first way takes
 *    the canyon's doorway from the Oracle's Cave, so the two come together or
 *    not at all.
 *  - The Human Citadel leads to the Undercity (uncut_undercity.c). In the
 *    retail game nothing does.
 *  - The Spirit Forge is in the Human Citadel (uncut_spirit_forge.c).
 *  - The tomb at the Pillars leads to the Sound Glyph (uncut_sound_way.c).
 *  - The bars in the road from the Underworld lead to the Sunlight Glyph
 *    (uncut_sunlight_way.c).
 *  - A pipe in the Drowned Abbey leads to the Force Glyph (uncut_force_altar.c).
 *  - The web tower in the Cathedral leads to the Sound Forge (uncut_sound_forge.c).
 *
 * This file reads the rooms of a group and lets its ways change them in memory.
 * It serves them when nothing is wrong. A fault in one group leaves the others.
 *
 * Called from mod_files.c at start-up.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "proto_convert.h"
#include "uncut_routes.h"

typedef struct
{
    unsigned char *data;
    long size;
} File;

typedef struct
{
    Drm level[ROUTE_FILES];
    LinkRoom room[ROUTE_FILES];
    File block[ROUTE_FILES], out[ROUTE_FILES];
    Bank sounds[ROUTE_FILES];
} RouteLoad;

static void file_path(const RouteFile *file, const char *ext, int served, char *path, size_t size)
{
    const char *name = (served && (file->newName != NULL)) ? file->newName : file->name;

    if (file->newName != NULL)
    {
        snprintf(path, size, "\\kain2\\object\\%s\\%s.%s", name, name, ext);
    }
    else
    {
        area_path(name, ext, path, size);
    }
}

static long header_word(const File *block, int at)
{
    const unsigned char *p = block->data + at;

    return p[0] | (p[1] << 8) | (p[2] << 16) | ((long)p[3] << 24);
}

/* A February block can have fewer columns than the game's. It gets the rest of
 * the 512, empty. 1, or 0 for a file that is not as expected. */
static int widen_block(File *block)
{
    long w = (block->size >= CRM_HEADER) ? header_word(block, 28) : 0;
    unsigned char *wide;
    int y;

    if ((w <= 0) || (w > BLOCK_W) || (header_word(block, 20) != 0) || (header_word(block, 24) != 0) ||
        (header_word(block, 32) != BLOCK_H) || (block->size != CRM_HEADER + w * BLOCK_H * 2) ||
        ((wide = (unsigned char *)calloc(CRM_SIZE, 1)) == NULL))
    {
        return 0;
    }

    memcpy(wide, block->data, CRM_HEADER);
    wide[28] = (unsigned char)BLOCK_W;
    wide[29] = BLOCK_W >> 8;

    for (y = 0; y < BLOCK_H; y++)
    {
        memcpy(wide + CRM_HEADER + y * BLOCK_W * 2, block->data + CRM_HEADER + y * w * 2, (size_t)w * 2);
    }

    free(block->data);
    block->data = wide;
    block->size = CRM_SIZE;

    return 1;
}

/* the file's level, textures and sounds: 1, or 0 */
static int load_file(const RouteFile *file, RouteRead read, void *ctx, Drm *level, LinkRoom *room, File *block, Bank *sounds)
{
    File drm = { NULL, 0 };
    char path[64];
    /* a prototype's room. The game loads April's objects as they are. */
    int old = (file->build != NULL) && (strcmp(file->build, LOST) != 0) && (file->newName == NULL), ok = 1;

    if ((file->parts & (READ_BLOCK | NEW_BLOCK)) || old)
    {
        file_path(file, "crm", 0, path, sizeof(path));
        block->data = read(ctx, file->build, path, &block->size);
        ok = (block->data != NULL) && (old ? widen_block(block) : (file->newName != NULL) || (block->size == CRM_SIZE));
        room->image = (file->newName == NULL) ? block->data : NULL;     /* an object's is no block of a room */
    }

    if (ok && (file->parts & (READ_LEVEL | NEW_LEVEL)))
    {
        file_path(file, "drm", 0, path, sizeof(path));
        drm.data = read(ctx, file->build, path, &drm.size);

        if ((drm.data != NULL) && old)
        {
            unsigned char *before = drm.data;

            drm.data = proto_convert_level(file->build, before, drm.size, block->data, block->size, NULL, NULL, &drm.size);
            free(before);
        }

        ok = (drm.data != NULL) && ((file->newName != NULL) ? drm_load : level_load)(level, drm.data, drm.size);
        free(drm.data);

        if (file->parts & NEW_LEVEL)
        {
            room->level = level;
            room->object = (file->newName != NULL);
            room->some = 1;
        }
    }

    if (ok && (file->parts & READ_SOUNDS))
    {
        file_path(file, "snf", 0, path, sizeof(path));
        sounds->snf = read(ctx, file->build, path, &sounds->snfSize);
        file_path(file, "smf", 0, path, sizeof(path));
        sounds->smf = read(ctx, file->build, path, &sounds->smfSize);
        ok = (sounds->snf != NULL) && (sounds->smf != NULL);
    }

    return ok;
}

/* A group's ways come together or not at all */
static const struct
{
    const Route *route[2];
    const char *made;           /* the report for all of them */
} group[UNCUT_WAYS] =
{
    [WAY_SMOKESTACK] = { { &oracle_route, &smokestack_route }, "the canyon leads to the Smokestack, and Dumah's area to the Oracle's Cave" },
    [WAY_UNDERCITY] = { { &undercity_route }, "through the cistern and the pipe, and out by April's city9" },
    [WAY_SPIRIT_FORGE] = { { &spirit_forge_route }, "city4 is the Spirit Forge" },
    [WAY_SOUND_GLYPH] = { { &sound_way_route }, "the tomb at the Pillars leads to the Sound Glyph" },
    [WAY_SUNLIGHT_GLYPH] = { { &sunlight_way_route }, "the bars in train9 lead to the Sunlight Glyph" },
    [WAY_FORCE_GLYPH] = { { &force_altar_route }, "the pipe behind aluka7 leads to the Force Glyph" },
    [WAY_SOUND_FORGE] = { { &sound_forge_route }, "the tower cathy42 leads to the Sound Forge" }
};

int uncut_way(UncutWay way, RouteRead read, UncutAddFile add, void *ctx, char *report, size_t reportSize)
{
    const Route *const *route = group[way].route;
    int routes = (route[1] != NULL) ? 2 : 1;
    RouteLoad *load = (RouteLoad *)calloc((size_t)routes, sizeof(*load));
    const char *why = (load == NULL) ? "no memory" : NULL, *name = "";
    char path[64];
    int r, i;

    for (r = 0; (why == NULL) && (r < routes); r++)
    {
        for (i = 0; (why == NULL) && (i < route[r]->files); i++)
        {
            name = route[r]->file[i].name;
            why = load_file(&route[r]->file[i], read, ctx, &load[r].level[i], &load[r].room[i], &load[r].block[i], &load[r].sounds[i]) ?
                NULL : " is missing or not as expected";
        }
    }

    for (r = 0; (why == NULL) && (r < routes); r++)
    {
        name = "";
        why = route[r]->change(load[r].level, load[r].room, load[r].sounds);

        for (i = 0; (why == NULL) && (i < route[r]->files); i++)
        {
            name = route[r]->file[i].name;

            if (route[r]->file[i].music != NULL)
            {
                name_music(&load[r].level[i], route[r]->file[i].music);
            }

            if (load[r].level[i].bad || ((route[r]->file[i].parts & NEW_LEVEL) &&
                ((load[r].out[i].data = drm_save(&load[r].level[i], &load[r].out[i].size)) == NULL)))
            {
                why = " is not as expected";
            }
        }
    }

    for (r = 0; (load != NULL) && (r < routes); r++)
    {
        for (i = 0; i < route[r]->files; i++)
        {
            if ((why == NULL) && (load[r].out[i].data != NULL))
            {
                file_path(&route[r]->file[i], "drm", 1, path, sizeof(path));
                add(ctx, path, load[r].out[i].data, load[r].out[i].size);
            }

            if ((why == NULL) && (route[r]->file[i].parts & NEW_BLOCK))
            {
                file_path(&route[r]->file[i], "crm", 1, path, sizeof(path));
                add(ctx, path, load[r].block[i].data, load[r].block[i].size);
            }

            if ((why == NULL) && (route[r]->file[i].parts & NEW_SOUNDS))
            {
                file_path(&route[r]->file[i], "snf", 1, path, sizeof(path));
                add(ctx, path, load[r].sounds[i].snf, load[r].sounds[i].snfSize);
                file_path(&route[r]->file[i], "smf", 1, path, sizeof(path));
                add(ctx, path, load[r].sounds[i].smf, load[r].sounds[i].smfSize);
            }

            free(load[r].sounds[i].snf);
            free(load[r].sounds[i].smf);
            free(load[r].out[i].data);
            free(load[r].block[i].data);
            drm_free(&load[r].level[i]);
        }
    }

    free(load);
    snprintf(report, reportSize, "%s%s", (why == NULL) ? "" : name,
        (why == NULL) ? group[way].made : why);

    return why == NULL;
}
