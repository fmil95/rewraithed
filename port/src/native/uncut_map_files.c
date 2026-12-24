/*
 * The rooms that -uncut serves, as files in "uncut" next to the exe, laid out
 * as the mods folder. The game never reads them: they show a level viewer what
 * the start-up makes in memory (port/src/mod_files.c).
 *
 * index.txt lists them and exists only while the folder is complete. During a
 * change it is index.old, with each path that can be in the folder. If a start
 * breaks off, the next one knows what to remove.
 *
 * Called from write_uncut_map_files (port/src/mod_files.c), at each start.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "uncut_map_files.h"

#define MAX_FILES 4096      /* as many as mod_files.c serves */

void port_exe_folder(char *out, size_t size);   /* disc_folder_win32.c */

typedef struct MapFile
{
    const char *path;
    const unsigned char *data;
    long size;
    int same;               /* the folder has it already */
} MapFile;

static MapFile files[MAX_FILES];
static int file_count;

/* The only paths that this file writes or removes: a player can edit the index. */
static int is_map_file(const char *path)
{
    const char *end = strrchr(path, '.');

    return (_strnicmp(path, "\\kain2\\area\\", 12) == 0) && (strstr(path, "..") == NULL) && (end != NULL) &&
           ((_stricmp(end, ".drm") == 0) || (_stricmp(end, ".crm") == 0));
}

static int is_served(const char *path)
{
    int i;

    for (i = 0; i < file_count; i++)
    {
        if (_stricmp(files[i].path, path) == 0)
        {
            return 1;
        }
    }

    return 0;
}

void uncut_map_files_add(const char *path, const unsigned char *data, long size)
{
    if ((file_count < MAX_FILES) && is_map_file(path) && !is_served(path))
    {
        files[file_count].path = path;
        files[file_count].data = data;
        files[file_count++].size = size;
    }
}

static void disk_path(char *out, const char *path)
{
    char exe[MAX_PATH];

    port_exe_folder(exe, sizeof(exe));
    snprintf(out, MAX_PATH, "%s\\uncut%s", exe, path);
}

/* The whole file with a 0 after it, or NULL. */
static char *read_file(const char *path, long *size)
{
    FILE *f = fopen(path, "rb");
    char *data;

    if (f == NULL)
    {
        return NULL;
    }

    fseek(f, 0, SEEK_END);
    *size = ftell(f);
    fseek(f, 0, SEEK_SET);
    data = (*size >= 0) ? calloc((size_t)*size + 1, 1) : NULL;

    if ((data != NULL) && (fread(data, 1, (size_t)*size, f) != (size_t)*size))
    {
        free(data);
        data = NULL;
    }

    fclose(f);

    return data;
}

static int has_bytes(const char *path, const MapFile *m)
{
    long size;
    char *data = read_file(path, &size);
    int same = (data != NULL) && (size == m->size) && (memcmp(data, m->data, (size_t)size) == 0);

    free(data);

    return same;
}

static void make_folders(const char *path)
{
    char p[MAX_PATH];
    char *s;

    snprintf(p, sizeof(p), "%s", path);

    for (s = p + 3; *s != '\0'; s++)
    {
        if (*s == '\\')
        {
            *s = '\0';
            CreateDirectoryA(p, NULL);
            *s = '\\';
        }
    }
}

static int write_file(const char *path, const MapFile *m)
{
    FILE *f;
    int ok;

    make_folders(path);
    f = fopen(path, "wb");

    if (f == NULL)
    {
        return 0;
    }

    ok = (fwrite(m->data, 1, (size_t)m->size, f) == (size_t)m->size);

    return (fclose(f) == 0) && ok;
}

static int write_index(const char *path, const char *mode)
{
    FILE *f;
    int i, ok = 1;

    make_folders(path);
    f = fopen(path, mode);

    if (f == NULL)
    {
        return 0;
    }

    for (i = 0; i < file_count; i++)
    {
        ok = (fprintf(f, "%s\n", files[i].path) > 0) && ok;
    }

    return (fclose(f) == 0) && ok;
}

/* `stale` are the files of an earlier start that are no longer served. */
static int update(const char *index, const char *old, int complete, char **stale, int staleCount, char *failed)
{
    char next[MAX_PATH];
    int i;

    snprintf(failed, MAX_PATH, "%s", old);

    if ((complete && !MoveFileExA(index, old, MOVEFILE_REPLACE_EXISTING)) || !write_index(old, "ab"))
    {
        return 0;
    }

    for (i = 0; i < file_count; i++)
    {
        disk_path(failed, files[i].path);

        if (!files[i].same && !write_file(failed, &files[i]))
        {
            return 0;
        }
    }

    for (i = 0; i < staleCount; i++)
    {
        disk_path(failed, stale[i]);

        if (!DeleteFileA(failed) && (GetFileAttributesA(failed) != INVALID_FILE_ATTRIBUTES))
        {
            return 0;
        }
    }

    disk_path(next, "\\index.new");
    snprintf(failed, MAX_PATH, "%s", index);

    if (!write_index(next, "wb") || !MoveFileExA(next, index, MOVEFILE_REPLACE_EXISTING))
    {
        return 0;
    }

    DeleteFileA(old);

    return 1;
}

int uncut_map_files_write(char *report, size_t reportSize)
{
    static char *stale[MAX_FILES];
    char index[MAX_PATH], old[MAX_PATH], path[MAX_PATH];
    char *text, *line;
    long size;
    int complete, staleCount = 0, changed = 0, i;

    disk_path(index, "\\index.txt");
    disk_path(old, "\\index.old");
    text = read_file(index, &size);
    complete = (text != NULL);

    if (!complete)
    {
        text = read_file(old, &size);
    }

    for (line = (text != NULL) ? strtok(text, "\r\n") : NULL; line != NULL; line = strtok(NULL, "\r\n"))
    {
        if ((staleCount < MAX_FILES) && is_map_file(line) && !is_served(line))
        {
            stale[staleCount++] = line;
        }
    }

    for (i = 0; i < file_count; i++)
    {
        disk_path(path, files[i].path);
        files[i].same = has_bytes(path, &files[i]);
        changed += !files[i].same;
    }

    if ((!complete || (changed > 0) || (staleCount > 0)) && !update(index, old, complete, stale, staleCount, path))
    {
        snprintf(report, reportSize, "cannot change %s", path);
        free(text);
        return 0;
    }

    snprintf(report, reportSize, "%d files, %d written, %d removed", file_count, changed, staleCount);
    free(text);

    return 1;
}
