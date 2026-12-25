/*
 * Earlier areas: the maps (stream units) of the prototypes of the game.
 *
 * The launcher's "Load Earlier Areas" unpacks each prototype's archive
 * (.7z or .zip, named with its date), from the proto folder next to the game or the
 * one that the user chose, into a folder named by that date in the first one
 * (proto\1999-06-18). The chosen folder is only read. A disc that is in either one
 * already can be in any folder: it has its date itself. Then it copies every map of each
 * disc's BIGFILE.DAT to proto\<date>\areas\kain2\area\<area>\bin\<unit>.drm
 * (and .crm, .snf, .smf), and the objects those maps name, with an index of
 * them. The game then serves those
 * files in place of the disc's (port/src/mod_files.c, EarlierAreas in
 * rewraithed.ini).
 */
#ifndef REWRAITHED_PROTO_AREAS_H
#define REWRAITHED_PROTO_AREAS_H

#include <stddef.h>

#include "proto_disc.h"  /* PROTO_DATE_SIZE */

#define PROTO_UNIT_SIZE 16

/* "<proto folder>\<date>\areas", in the proto folder that has them: the one next to
 * the game, or the one that the user chose (from older versions, which wrote there) */
void proto_areas_folder(const char *date, char *out, size_t size);

/* Unpacks the archives and extracts the maps of every prototype whose maps
 * aren't extracted yet. `progress` gets a line for each step. Returns how many
 * prototypes have their maps afterwards; `report` says what happened to each. */
typedef void (*ProtoAreasProgress)(void *ctx, const char *text);
int proto_areas_extract(ProtoAreasProgress progress, void *ctx, char *report, size_t reportSize);

/* The drive of the proto folder next to the game has the room that
 * proto_areas_extract takes: 1, or 0. In MB, what is still to be unpacked and extracted
 * and what is free; and the folder. Any of them may be NULL. */
int proto_areas_space(int *needed, int *available, char *folder, size_t size);

/* The prototypes whose maps are extracted, oldest first: their dates. */
int proto_areas_dates(char (*dates)[PROTO_DATE_SIZE], int max);

/* A prototype's index: each map's unit name (`startable`: Raziel has a place
 * to start in it), and each file with its game path
 * (\kain2\area\...), length and checksum. `object` marks the files of the
 * objects the maps name (\kain2\object\..., \kain2\sfx\object\...), for
 * those the July build lacks. Returns 1 when the game can load its maps as
 * they are, 0 when their level format is older than the game's, -1 when there
 * is no index. Either callback may be NULL. */
typedef void (*ProtoAreasUnit)(void *ctx, const char *unit, int startable);
typedef void (*ProtoAreasFile)(void *ctx, const char *gamePath, long length, unsigned long checksum, int object);
int proto_areas_read(const char *date, ProtoAreasUnit unitCb, ProtoAreasFile fileCb, void *ctx);

#endif
