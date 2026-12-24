/*
 * When files of the user's own aren't where the launcher looks for them, it
 * asks where they are instead of only saying so: a folder picker, until the
 * folder chosen has them. The folder is remembered ([Folders] in
 * rewraithed.ini, game_folders.h) for the launcher and the game.
 */
#ifndef REWRAITHED_FIND_FOLDER_H
#define REWRAITHED_FIND_FOLDER_H

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "settings.h"

/* 1 if what's wanted is in the folder of its kind now (game_folder) */
typedef int (*FolderCheck)(void *ctx);

/* `what` says what was missing, as a sentence or two. Asks whether to look
 * for it; then a folder picker until `found` is satisfied or the player
 * gives up. The chosen folder goes into s->folders and rewraithed.ini; on
 * giving up the folder is left as it was. Returns 1 if found. */
int find_folder(HWND owner, PortSettings *s, int which, const wchar_t *title, const wchar_t *what,
    FolderCheck found, void *ctx);

/* 1 if `folder` has a disc image as the game opens one (.cue, .bin or .img) */
int disc_image_in_folder(const char *folder);

/* checks for find_folder: the US release's disc, the July 14 prototype's */
int retail_disc_found(void *ctx);
int july14_disc_found(void *ctx);

#endif
