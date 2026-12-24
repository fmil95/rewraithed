/*
 * -uncut: objects of uncut rooms get UniqueIDs that no other object has
 * (uncut_ids.c).
 */
#ifndef REWRAITHED_UNCUT_IDS_H
#define REWRAITHED_UNCUT_IDS_H

/* Changes the file `data` of the game path `path` in its place. Returns how many
 * objects have a new ID, 0 for a file that needs none, or -1 for a damaged room.
 * Such a file stays as it is. An object that a mod took out stops no other one. */
int uncut_new_ids(const char *path, unsigned char *data, long size);

#endif
