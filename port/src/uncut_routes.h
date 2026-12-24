/*
 * -uncut: the ways to the Oracle's Cave, the Smokestack and the Undercity, and
 * the Spirit Forge, as in the prototypes (uncut_routes.c).
 */
#ifndef REWRAITHED_UNCUT_ROUTES_H
#define REWRAITHED_UNCUT_ROUTES_H

#include <stddef.h>

#include "uncut_link.h"     /* Drm, LinkRoom */
#include "uncut_script.h"   /* Bank */

/* A file by its game path: malloc'd, or NULL. `build` is a prototype's date,
 * LOST, or NULL for the disc and then the Lost Levels. */
typedef unsigned char *(*RouteRead)(void *ctx, const char *build, const char *path, long *size);

/* The ways to the Oracle's Cave and to the Smokestack, the way through the
 * Undercity, and the Spirit Forge. Each changes its rooms and gives them to `add`,
 * or none of them when a file is missing or not as expected. Returns 1, or 0.
 * `report` tells what was made or why not. */
int uncut_routes(RouteRead read, UncutAddFile add, void *ctx, char *report, size_t reportSize);
int uncut_undercity(RouteRead read, UncutAddFile add, void *ctx, char *report, size_t reportSize);
int uncut_spirit_forge(RouteRead read, UncutAddFile add, void *ctx, char *report, size_t reportSize);

/* --- the parts of a way, for uncut_routes.c --- */

#define READ_LEVEL      1       /* the .drm */
#define NEW_LEVEL       2       /* the .drm, which the way changes */
#define READ_BLOCK      4       /* the .crm */
#define NEW_BLOCK       8       /* the .crm, which the way changes */
#define READ_SOUNDS     16      /* the .snf and the .smf */
#define NEW_SOUNDS      32      /* the two for a room that has none, which the way makes */

#define FEBRUARY        "1999-02-04"
#define FEBRUARY_16     "1999-02-16"
#define APRIL           "1999-04-14"
#define LOST            "lost"          /* the Lost Levels' room, where the disc has one with that name */

typedef struct
{
    const char *name;           /* a room, or an object with a new name */
    const char *newName;
    const char *build;          /* as in RouteRead */
    short parts;
    const char *music;          /* the area's (name_music), or NULL: the file's own */
} RouteFile;

#define ROUTE_FILES     31      /* each has a bit in ImageMove.rooms */

typedef struct
{
    RouteFile file[ROUTE_FILES];
    int files;

    /* changes the files, in the order of the list: NULL, or what is not as
     * expected. In `room`, `level` is NULL for a level that does not change.
     * `sounds` is empty for a file without them. */
    const char *(*change)(Drm *level, LinkRoom *room, Bank *sounds);
} Route;

extern const Route oracle_route;        /* uncut_oracle_route.c */
extern const Route smokestack_route;    /* uncut_smokestack.c */
extern const Route undercity_route;     /* uncut_undercity.c */
extern const Route spirit_forge_route;  /* uncut_spirit_forge.c */

/* The files of the Undercity: a place in its list, and a bit of ImageMove.rooms */
enum
{
    CITY8, CITY9, CITY10, CITY11, CITY12, CITY16, UNDRCT1, UNDRCT2, UNDRCT3, UNDRCT4, UNDRCT5, UNDRCT8, UNDRCT9, UNDRCT10, UNDRCT11,
    UNDRCT12, UNDRCT15, UNDRCT16, UNDRCT17, UNDRCT20, UNDRCT21, UNDRCT22, UNDRCT23, UNDRCT24, UNDRCT25, UNDRCT26,
    DISC_CITY9,                 /* the disc's, for its contents */
    UNDERCITY_FILES
};

/* Its rooms show the right textures through their doorways, and the pipe has
 * undrct1's stones (uncut_undercity_rooms.c). 1, or 0. */
int undercity_textures(Drm *level, LinkRoom *room);

/* undrct17's two switches open its upper doors, and the main chamber's water
 * falls when undrct5's gate shuts (uncut_undercity_rooms.c). 1, or 0. */
int undercity_scripts(Drm *level);

/* The prototypes' rooms get their doorways and contents, and city20 its wall
 * (uncut_morlock_caves.c). The last three are the disc's rooms. 1, or 0. */
int morlock_caves(Drm *mrlock1, Drm *mrlock7, Drm *mrlock8, Drm *city20, Drm *disc1, Drm *disc7, Drm *disc8);

/* mrlock4's puzzle (uncut_morlock_water.c). `sounds` gets those of nighta5
 * (`crank`), whose crank moves water too. `image` has the blocks of mrlock4 and
 * of the two rooms that show it. 1, or 0. */
#define WATER_ROOMS     3
int morlock_water(Drm *d, unsigned char *const image[WATER_ROOMS], Bank *sounds, Drm *crank, const Bank *crankSounds);

#endif
