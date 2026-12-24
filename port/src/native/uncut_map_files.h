/* -uncut's rooms as files in "uncut" next to the exe (uncut_map_files.c). */
#ifndef REWRAITHED_UNCUT_MAP_FILES_H
#define REWRAITHED_UNCUT_MAP_FILES_H

#include <stddef.h>

/* One served file, in the game's order: the first for a path counts. Takes only
 * the .drm and .crm of an area. `path` and `data` must stay until the write. */
void uncut_map_files_add(const char *path, const unsigned char *data, long size);

/* Brings the folder up to date. 0 if it cannot: `report` has the reason. */
int uncut_map_files_write(char *report, size_t reportSize);

#endif
