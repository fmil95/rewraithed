/*
 * -uncut: the Fire Forge as huba12, in huba18's place, and the Sunlight
 * Forge as forge6, in bonus1's place (uncut_forges.c).
 */
#ifndef REWRAITHED_UNCUT_FORGES_H
#define REWRAITHED_UNCUT_FORGES_H

#include <stddef.h>

/* a file of the disc by game path ("\kain2\area\..."): malloc'd, or NULL */
typedef unsigned char *(*UncutReadFile)(void *ctx, const char *path, long *size);

/* a file to serve in its place (copied) */
typedef void (*UncutAddFile)(void *ctx, const char *path, const unsigned char *data, long size);

/* huba12's files and huba11's changed ones, from the disc's: 1, or 0 with
 * why in `report` (on success, what was made) */
int uncut_fire_forge(UncutReadFile read, UncutAddFile add, void *ctx, char *report, size_t reportSize);

/* forge6's files and conecte1's changed ones, as uncut_fire_forge; the
 * Lost Levels' forge6 is read by its game path too (the caller finds it) */
int uncut_sunlight_forge(UncutReadFile read, UncutAddFile add, void *ctx, char *report, size_t reportSize);

/* huba16's health upgrade (healthu, on its ledge) and its scene, as
 * uncut_fire_forge */
int uncut_huba16(UncutReadFile read, UncutAddFile add, void *ctx, char *report, size_t reportSize);

/* --- a level's memory image, for the files that change one (uncut_kain2.c) --- */

#define INTRO_SIZE      0x4C

/* a .drm: the body (Level at 0) and the body offsets that hold pointers */
typedef struct
{
    unsigned char *body;
    long size;
    long *relocs;       /* sorted body offsets of the pointers */
    long count;
    int bad;            /* a read or a write outside the body, or no memory */
} Drm;

int drm_load(Drm *d, const unsigned char *data, long size);
unsigned char *drm_save(Drm *d, long *outSize);
void drm_free(Drm *d);

long g32(Drm *d, long off);
void p32(Drm *d, long off, long v);
int g16(Drm *d, long off);
void p16(Drm *d, long off, int v);

/* a pointer, or 0 where the word isn't one */
long ptr(Drm *d, long off);
void add_reloc(Drm *d, long off);

/* `n` zero bytes at the end of the body, 4-byte aligned: their offset */
long append(Drm *d, long n);

/* the intro list grown by `more` at the body's end: its new place */
long grow_intros(Drm *d, int more);

/* a unit's stream unit ID, from its name */
long hash_unit(const char *name);

/* `name` joins the object list */
void add_object_name(Drm *d, const char *name);

#endif
