/*
 * The designated disc folder next to the exe: "disc" for the US release
 * (rewraithed.exe), where "Legacy of Kain - Soul Reaver (v1.1).cue" (or its
 * .bin) is looked for first; "proto\1999-07-14" for the July 14 prototype
 * (rewraithed-jly14.exe), where the launcher's Extract Earlier Areas unpacks
 * its archive, or the disc of that day anywhere in "proto".
 *
 * Otherwise the first .cue sheet found there is used, else the first raw
 * image (.bin / .img).
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <string.h>

#include "game_folders.h"
#include "proto_disc.h"

/* the folder rewraithed.exe is in, without a trailing separator */
void port_exe_folder(char *out, size_t size)
{
    char exe[MAX_PATH];
    char *slash;
    DWORD n = GetModuleFileNameA(NULL, exe, sizeof(exe));

    if ((n == 0) || (n >= sizeof(exe)))
    {
        snprintf(out, size, ".");
        return;
    }

    slash = strrchr(exe, '\\');

    if (slash != NULL)
    {
        *slash = '\0';
    }

    snprintf(out, size, "%s", exe);
}

/* the folder of the disc image: "<exe folder>\disc" or the July 14
 * prototype's "<proto folder>\1999-07-14", unless the launcher was told
 * where it is (game_folders.h) */
void port_disc_folder(char *out, size_t size)
{
#if PORT_RETAIL
    game_folder(FOLDER_DISC, out, size);
#else
    game_folder(FOLDER_JULY14, out, size);
#endif
}

static int find_first(const char *folder, const char *pattern, char *out, size_t size)
{
    char query[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE h;

    snprintf(query, sizeof(query), "%s\\%s", folder, pattern);

    h = FindFirstFileA(query, &found);

    if (h == INVALID_HANDLE_VALUE)
    {
        return 0;
    }

    do
    {
        if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
        {
            snprintf(out, size, "%s\\%s", folder, found.cFileName);
            FindClose(h);
            return 1;
        }
    } while (FindNextFileA(h, &found));

    FindClose(h);

    return 0;
}

static int find_image(const char *folder, char *out, size_t size)
{
#if PORT_RETAIL
    if (find_first(folder, "Legacy of Kain - Soul Reaver (v1.1).cue", out, size) ||
        find_first(folder, "Legacy of Kain - Soul Reaver (v1.1).bin", out, size))
    {
        return 1;
    }
#endif

    return find_first(folder, "*.cue", out, size) ||
        find_first(folder, "*.bin", out, size) ||
        find_first(folder, "*.img", out, size);
}

/* Path of the disc in the designated folder, or 0 if there is none. */
int port_find_disc(char *out, size_t size)
{
    char folder[MAX_PATH];

    port_disc_folder(folder, sizeof(folder));

#if PORT_RETAIL
    return find_image(folder, out, size);
#else
    return find_image(folder, out, size) || proto_disc_dated("1999-07-14", out, size);
#endif
}
