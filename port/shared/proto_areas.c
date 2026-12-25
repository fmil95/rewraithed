/*
 * Earlier areas: unpacking the prototypes and extracting their maps
 * (proto_areas.h).
 *
 * A prototype's BIGFILE.DAT keys its files by a hash of their paths, so the
 * maps are found by name: every unit name of the known areas, with numbers
 * from 0 to 399, and the areas named by the maps' portals ("<unit>,<n>").
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "proto_areas.h"
#include "game_folders.h"
#include "proto_disc.h"
#include "proto_convert.h"

#define MAX_PREFIXES    256
#define MAX_UNITS       1024
#define MAX_UNIT_NUMBER 400
#define MAX_OBJECTS     1024
#define MAX_PROTOTYPES  64
#define INDEX_NAME      "index.txt"
#define INDEX_VERSION   4

/* the areas of the prototypes and the July build */
static const char *const known_areas[] = {
    "add", "adda", "aluka", "bonus", "boss", "cathy", "chapel", "chrono", "city", "cityout", "clfpil",
    "clfsubb", "cliff", "conect", "conecta", "conectb", "conectc", "conectd", "conecte", "conectg", "demo",
    "fill", "filtuna", "filtunb", "fire", "forge", "htorm", "htotun", "huba", "hubb", "hunt", "intvaly",
    "lair", "litein", "litetun", "mrlock", "nighta", "nightb", "oracle", "out", "pillar", "pillars",
    "pisaira", "pistair", "piston", "pistunl", "push", "skinnr", "soundg", "stone", "sunrm", "suntnl",
    "suntnlb", "test", "tomb", "tompil", "tower", "train", "under", "undrct",
};

static const char *const unit_extensions[] = { "drm", "crm", "snf", "smf" };

/* an object's files, by its name */
static const char *const object_paths[] = {
    "\\kain2\\object\\%s\\%s.drm", "\\kain2\\object\\%s\\%s.crm",
    "\\kain2\\sfx\\object\\%s\\%s.snf", "\\kain2\\sfx\\object\\%s\\%s.smf",
};

static const char *const month_names[] = {
    "jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec",
};

static int maps_are_ready(const char *date);

static long le32(const unsigned char *p)
{
    return (long)((unsigned long)p[0] | ((unsigned long)p[1] << 8) | ((unsigned long)p[2] << 16) | ((unsigned long)p[3] << 24));
}

void proto_areas_folder(const char *date, char *out, size_t size)
{
    char folders[PROTO_FOLDERS][FOLDER_PATH];
    int count = proto_folders(folders);
    int i;

    for (i = 0; i < count; i++)
    {
        char index[MAX_PATH];

        snprintf(index, sizeof(index), "%s\\%s\\areas\\%s", folders[i], date, INDEX_NAME);

        if (GetFileAttributesA(index) != INVALID_FILE_ATTRIBUTES)
        {
            break;
        }
    }

    snprintf(out, size, "%s\\%s\\areas", folders[(i < count) ? i : 0], date);
}

static void say(ProtoAreasProgress progress, void *ctx, const char *format, ...)
{
    char text[512];
    va_list args;

    if (progress == NULL)
    {
        return;
    }

    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);

    progress(ctx, text);
}

static void append(char *report, size_t size, const char *format, ...)
{
    size_t used = strlen(report);
    va_list args;

    if (used + 1 >= size)
    {
        return;
    }

    va_start(args, format);
    vsnprintf(report + used, size - used, format, args);
    va_end(args);
}

/* --- archives --- */

/* The date in an archive's name, as YYYY-MM-DD: "...-1999-01-23.7z" or
 * "... (Jun 18, 1999 prototype).7z". 0 if it has none. */
static int archive_date(const char *name, char *out, size_t size)
{
    const char *p;
    int m;

    for (p = name; *p != '\0'; p++)
    {
        if (isdigit((unsigned char)p[0]) && isdigit((unsigned char)p[1]) && isdigit((unsigned char)p[2]) &&
            isdigit((unsigned char)p[3]) && (p[4] == '-') && isdigit((unsigned char)p[5]) &&
            isdigit((unsigned char)p[6]) && (p[7] == '-') && isdigit((unsigned char)p[8]) && isdigit((unsigned char)p[9]))
        {
            snprintf(out, size, "%.10s", p);
            return 1;
        }
    }

    for (p = name; *p != '\0'; p++)
    {
        for (m = 0; m < 12; m++)
        {
            int day;
            int year;

            if ((_strnicmp(p, month_names[m], 3) == 0) && ((p == name) || !isalpha((unsigned char)p[-1])))
            {
                const char *q = p + 3;

                while (isalpha((unsigned char)*q) || (*q == '.'))
                {
                    q++;
                }

                if ((sscanf(q, " %d , %d", &day, &year) == 2) && (day >= 1) && (day <= 31) && (year >= 1990) && (year < 2100))
                {
                    snprintf(out, size, "%04d-%02d-%02d", year, m + 1, day);
                    return 1;
                }
            }
        }
    }

    return 0;
}

static int run_and_wait(char *commandLine)
{
    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    DWORD code = 1;

    memset(&si, 0, sizeof(si));
    si.cb = sizeof(si);

    if (!CreateProcessA(NULL, commandLine, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi))
    {
        return 0;
    }

    WaitForSingleObject(pi.hProcess, INFINITE);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    return code == 0;
}

/* Windows' own tar (libarchive) reads .7z and .zip; 7-Zip if it's installed,
 * for what tar can't. Only the disc images and their .cue files are needed. */
static int unpack(const char *archive, const char *folder)
{
    char command[3 * MAX_PATH];
    char system[MAX_PATH];
    char sevenZip[MAX_PATH];
    DWORD size = sizeof(sevenZip);

    GetSystemDirectoryA(system, sizeof(system));
    snprintf(command, sizeof(command),
        "\"%s\\tar.exe\" -x -f \"%s\" -C \"%s\" --exclude *.sub --exclude *.img.bin --exclude *.lic",
        system, archive, folder);

    if (run_and_wait(command))
    {
        return 1;
    }

    if (RegGetValueA(HKEY_LOCAL_MACHINE, "SOFTWARE\\7-Zip", "Path", RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, NULL,
            sevenZip, &size) == ERROR_SUCCESS)
    {
        snprintf(command, sizeof(command), "\"%s\\7z.exe\" x \"%s\" -o\"%s\" -y -x!*.sub -x!*.img.bin -x!*.lic",
            sevenZip, archive, folder);

        return run_and_wait(command);
    }

    return 0;
}

/* That day's disc is unpacked already, in one of the proto folders. */
static int is_unpacked(const char *date)
{
    char folders[PROTO_FOLDERS][FOLDER_PATH];
    char folder[MAX_PATH];
    char image[MAX_PATH];
    int count = proto_folders(folders);
    int i;

    for (i = 0; i < count; i++)
    {
        snprintf(folder, sizeof(folder), "%s\\%s", folders[i], date);

        if (proto_disc_image_in(folder, image, sizeof(image)))
        {
            return 1;
        }
    }

    return 0;
}

/* Moves the files of a folder to another one, or deletes them if `to` is NULL,
 * and removes the folder. */
static void empty_folder(const char *from, const char *to)
{
    char path[MAX_PATH];
    char target[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE h;

    snprintf(path, sizeof(path), "%s\\*", from);
    h = FindFirstFileA(path, &found);

    if (h == INVALID_HANDLE_VALUE)
    {
        return;
    }

    do
    {
        if (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        {
            continue;
        }

        snprintf(path, sizeof(path), "%s\\%s", from, found.cFileName);

        if (to != NULL)
        {
            snprintf(target, sizeof(target), "%s\\%s", to, found.cFileName);
            MoveFileExA(path, target, MOVEFILE_REPLACE_EXISTING);
        }
        else
        {
            DeleteFileA(path);
        }
    } while (FindNextFileA(h, &found));

    FindClose(h);
    RemoveDirectoryA(from);
}

/* Unpacks into "<proto>\<date>.part" first: an image cut short, by a full drive for
 * one, would be taken for the disc from then on. */
static int unpack_disc(const char *archive, const char *proto, const char *date)
{
    char part[MAX_PATH];
    char folder[MAX_PATH];
    char image[MAX_PATH];

    snprintf(folder, sizeof(folder), "%s\\%s", proto, date);
    snprintf(part, sizeof(part), "%s.part", folder);
    empty_folder(part, NULL);
    CreateDirectoryA(proto, NULL);
    CreateDirectoryA(part, NULL);

    if (!unpack(archive, part) || !proto_disc_image_in(part, image, sizeof(image)))
    {
        empty_folder(part, NULL);
        return 0;
    }

    CreateDirectoryA(folder, NULL);
    empty_folder(part, folder);

    return proto_disc_image_in(folder, image, sizeof(image));
}

/* Calls `each` with every archive in the proto folders. `date` is "" if its name has none. */
static void each_archive(void (*each)(void *ctx, const char *path, const char *name, const char *date), void *ctx)
{
    static const char *const patterns[] = { "*.7z", "*.zip" };
    char folders[PROTO_FOLDERS][FOLDER_PATH];
    int count = proto_folders(folders);
    int i;

    for (i = 0; i < count * 2; i++)
    {
        char path[MAX_PATH];
        WIN32_FIND_DATAA found;
        HANDLE h;

        snprintf(path, sizeof(path), "%s\\%s", folders[i / 2], patterns[i % 2]);
        h = FindFirstFileA(path, &found);

        if (h == INVALID_HANDLE_VALUE)
        {
            continue;
        }

        do
        {
            char date[PROTO_DATE_SIZE];

            if (!archive_date(found.cFileName, date, sizeof(date)))
            {
                date[0] = '\0';
            }

            snprintf(path, sizeof(path), "%s\\%s", folders[i / 2], found.cFileName);
            each(ctx, path, found.cFileName, date);
        } while (FindNextFileA(h, &found));

        FindClose(h);
    }
}

typedef struct
{
    ProtoAreasProgress progress;
    void *ctx;
    char *report;
    size_t reportSize;
} Unpacking;

static void unpack_archive(void *ctx, const char *path, const char *name, const char *date)
{
    Unpacking *u = (Unpacking *)ctx;
    char folders[PROTO_FOLDERS][FOLDER_PATH];

    if (date[0] == '\0')
    {
        append(u->report, u->reportSize, "%s: no date in its name, left alone.\n", name);
        return;
    }

    if (is_unpacked(date))
    {
        return;
    }

    say(u->progress, u->ctx, "Unpacking %s...", name);
    proto_folders(folders);

    if (!unpack_disc(path, folders[0], date))
    {
        append(u->report, u->reportSize, "%s: could not be unpacked%s.\n", name,
            proto_areas_space(NULL, NULL, NULL, 0) ? "" : " (the drive has too little free space)");
    }
}

/* What each prototype takes: its disc unpacked, and its maps. In MB */
static const struct
{
    const char *date;
    int disc;
    int maps;
} disc_sizes[] = {
    { "1999-01-23", 149, 117 }, { "1999-02-04", 234, 123 }, { "1999-02-16", 241, 126 }, { "1999-04-14", 485, 135 },
    { "1999-05-12", 607, 146 }, { "1999-06-01", 594, 147 }, { "1999-06-10", 669, 148 }, { "1999-06-18", 655, 133 },
};

#define LARGEST_DISC 700    /* for any other one */
#define LARGEST_MAPS 150

typedef struct
{
    char dates[MAX_PROTOTYPES][PROTO_DATE_SIZE];
    int count;
    int megabytes;
} Space;

static void add_space(void *ctx, const char *path, const char *name, const char *date)
{
    Space *space = (Space *)ctx;
    int disc = LARGEST_DISC;
    int maps = LARGEST_MAPS;
    int i;

    (void)path;
    (void)name;

    /* once if both folders have it */
    for (i = 0; (i < space->count) && (strcmp(space->dates[i], date) != 0); i++)
    {
    }

    if ((date[0] == '\0') || (i < space->count) || (space->count >= MAX_PROTOTYPES))
    {
        return;
    }

    snprintf(space->dates[space->count++], PROTO_DATE_SIZE, "%s", date);

    for (i = 0; i < (int)(sizeof(disc_sizes) / sizeof(disc_sizes[0])); i++)
    {
        if (strcmp(disc_sizes[i].date, date) == 0)
        {
            disc = disc_sizes[i].disc;
            maps = disc_sizes[i].maps;
        }
    }

    space->megabytes += (is_unpacked(date) ? 0 : disc) + (maps_are_ready(date) ? 0 : maps);
}

int proto_areas_space(int *needed, int *available, char *folder, size_t size)
{
    char folders[PROTO_FOLDERS][FOLDER_PATH];
    ULARGE_INTEGER bytes;
    Space space;
    int megabytes;

    memset(&space, 0, sizeof(space));
    each_archive(add_space, &space);
    proto_folders(folders);
    CreateDirectoryA(folders[0], NULL);

    /* a drive that does not say is taken to have it */
    megabytes = GetDiskFreeSpaceExA(folders[0], &bytes, NULL, NULL) ? (int)(bytes.QuadPart >> 20) : space.megabytes;

    if (needed != NULL)
    {
        *needed = space.megabytes;
    }

    if (available != NULL)
    {
        *available = megabytes;
    }

    if (folder != NULL)
    {
        snprintf(folder, size, "%s", folders[0]);
    }

    return megabytes >= space.megabytes;
}

/* --- maps --- */

typedef struct
{
    char prefixes[MAX_PREFIXES][PROTO_UNIT_SIZE];
    int prefixCount;
    char units[MAX_UNITS][PROTO_UNIT_SIZE];
    int unitCount;
    char objects[MAX_OBJECTS][PROTO_UNIT_SIZE];
    int objectCount;
} UnitSearch;

static void add_prefix(UnitSearch *s, const char *prefix, size_t length)
{
    int i;

    if ((length == 0) || (length >= PROTO_UNIT_SIZE - 4) || (s->prefixCount >= MAX_PREFIXES))
    {
        return;
    }

    for (i = 0; i < s->prefixCount; i++)
    {
        if ((strlen(s->prefixes[i]) == length) && (_strnicmp(s->prefixes[i], prefix, length) == 0))
        {
            return;
        }
    }

    memcpy(s->prefixes[s->prefixCount], prefix, length);
    s->prefixes[s->prefixCount][length] = '\0';
    _strlwr(s->prefixes[s->prefixCount]);
    s->prefixCount++;
}

/* the areas a map's portals lead to: "<letters><digits>,<digits>\0" */
static void add_portal_areas(UnitSearch *s, const unsigned char *data, long size)
{
    long i;

    for (i = 1; i + 2 < size; i++)
    {
        long end;
        long start;
        long letters;

        if ((data[i] != ',') || !isdigit(data[i - 1]) || !isdigit(data[i + 1]))
        {
            continue;
        }

        for (end = i + 1; (end < size) && isdigit(data[end]); end++)
        {
        }

        if ((end >= size) || (data[end] != '\0'))
        {
            continue;
        }

        for (start = i - 1; (start > 0) && isdigit(data[start - 1]); start--)
        {
        }

        for (letters = start; (letters > 0) && islower(data[letters - 1]); letters--)
        {
        }

        if (start - letters >= 2)
        {
            add_prefix(s, (const char *)data + letters, (size_t)(start - letters));
        }
    }
}

/* \kain2\area\<area>\bin\<unit>.<ext>, the area being the unit's name up to its first digit */
static void unit_path(const char *unit, const char *ext, char *out, size_t size)
{
    size_t n = strcspn(unit, "0123456789");

    snprintf(out, size, "\\kain2\\area\\%.*s\\bin\\%s.%s", (int)n, unit, unit, ext);
}

/* The game reads a level whose Terrain has the July layout: its word at 0x2C
 * is padding. The builds up to May have a pointer there (and a different
 * layout after it). */
static int loads_as_is(const unsigned char *drm, long size)
{
    long numRelocs;
    long dataStart;
    long terrain;
    long i;

    if (size < 4)
    {
        return 0;
    }

    numRelocs = le32(drm);
    dataStart = ((numRelocs + 512) / 512) * 512 * 4;

    if ((numRelocs <= 0) || (4 + numRelocs * 4 > size) || (dataStart + 4 > size))
    {
        return 0;
    }

    terrain = le32(drm + dataStart);

    for (i = 0; i < numRelocs; i++)
    {
        if (le32(drm + 4 + i * 4) == terrain + 0x2C)
        {
            return 0;
        }
    }

    return 1;
}

/* whether a level has an intro for Raziel (the game needs one in the map it
 * starts in) */
static int level_startable(const unsigned char *drm, long size)
{
    long numRelocs = le32(drm);
    long dataStart = ((numRelocs + 512) / 512) * 512 * 4;
    const unsigned char *body = drm + dataStart;
    long bodySize = size - dataStart;
    long intros, numIntros, i;

    if (bodySize < 0x80)
    {
        return 0;
    }

    intros = le32(body + 0x7C);
    numIntros = le32(body + 0x78);

    for (i = 0; (intros > 0) && (i < numIntros) && (intros + (i + 1) * 0x4C <= bodySize); i++)
    {
        if (_strnicmp((const char *)body + intros + i * 0x4C, "raziel", 7) == 0)
        {
            return 1;
        }
    }

    return 0;
}

/* the objects a level that loads as it is names: Level.objectNameList (0x8C),
 * 16-byte names up to a 0xFF */
static void add_object(UnitSearch *s, const unsigned char *at)
{
    char name[PROTO_UNIT_SIZE];
    int i;

    memcpy(name, at, 15);
    name[15] = '\0';

    for (i = 0; name[i] != '\0'; i++)
    {
        if (!isalnum((unsigned char)name[i]) && (name[i] != '_'))
        {
            return;
        }
    }

    if (i == 0)
    {
        return;
    }

    for (i = 0; i < s->objectCount; i++)
    {
        if (_stricmp(s->objects[i], name) == 0)
        {
            return;
        }
    }

    if (s->objectCount < MAX_OBJECTS)
    {
        snprintf(s->objects[s->objectCount++], PROTO_UNIT_SIZE, "%s", name);
    }
}

/* ... and its intros (Level.introList, 0x7C, of Level.numIntros, 0x78,
 * 0x4C bytes each, the name first) */
static void add_level_objects(UnitSearch *s, const unsigned char *drm, long size)
{
    long numRelocs = le32(drm);
    long dataStart = ((numRelocs + 512) / 512) * 512 * 4;
    const unsigned char *body = drm + dataStart;
    long bodySize = size - dataStart;
    long list;
    long intros;
    long numIntros;
    long i;

    if (bodySize < 0x90)
    {
        return;
    }

    intros = le32(body + 0x7C);
    numIntros = le32(body + 0x78);

    for (i = 0; (intros > 0) && (i < numIntros) && (intros + (i + 1) * 0x4C <= bodySize); i++)
    {
        add_object(s, body + intros + i * 0x4C);
    }

    if (((list = le32(body + 0x8C)) <= 0) || (list >= bodySize))
    {
        return;
    }

    for (; (list + 16 <= bodySize) && (body[list] != 0xFF); list += 16)
    {
        char name[PROTO_UNIT_SIZE];
        int i;

        memcpy(name, body + list, 15);
        name[15] = '\0';

        for (i = 0; name[i] != '\0'; i++)
        {
            if (!isalnum((unsigned char)name[i]) && (name[i] != '_'))
            {
                break;
            }
        }

        if ((i == 0) || (name[i] != '\0'))
        {
            continue;
        }

        for (i = 0; i < s->objectCount; i++)
        {
            if (_stricmp(s->objects[i], name) == 0)
            {
                break;
            }
        }

        if ((i == s->objectCount) && (s->objectCount < MAX_OBJECTS))
        {
            snprintf(s->objects[s->objectCount++], PROTO_UNIT_SIZE, "%s", name);
        }
    }
}

static int make_folders(const char *path)
{
    char partial[MAX_PATH];
    const char *p;

    for (p = strchr(path + 3, '\\'); p != NULL; p = strchr(p + 1, '\\'))
    {
        snprintf(partial, sizeof(partial), "%.*s", (int)(p - path), path);
        CreateDirectoryA(partial, NULL);
    }

    return 1;
}

static unsigned long checksum(const unsigned char *data, long size)
{
    unsigned int sum = 0;
    long i;

    for (i = 0; i + 4 <= size; i += 4)
    {
        sum += (unsigned long)le32(data + i);
    }

    if (i < size)
    {
        unsigned char last[4] = { 0, 0, 0, 0 };

        memcpy(last, data + i, (size_t)(size - i));
        sum += (unsigned long)le32(last);
    }

    return sum;
}

static int compare_units(const void *a, const void *b)
{
    const char *x = (const char *)a;
    const char *y = (const char *)b;
    size_t nx = strcspn(x, "0123456789");
    size_t ny = strcspn(y, "0123456789");
    int c = strncmp(x, y, (nx < ny) ? nx : ny);

    if (c != 0)
    {
        return c;
    }

    if (nx != ny)
    {
        return (nx < ny) ? -1 : 1;
    }

    return atoi(x + nx) - atoi(y + ny);
}

/* data as a file of the areas folder, and its index line */
/* a file of the prototype being extracted could not be written */
static int write_failed;

static int write_file(const char *folder, const char *path, const char *kind, FILE *index,
    const unsigned char *data, long size)
{
    char disk[MAX_PATH];
    FILE *f;
    int ok = 0;

    snprintf(disk, sizeof(disk), "%s%s", folder, path);
    make_folders(disk);
    f = fopen(disk, "wb");

    if ((f != NULL) && (fwrite(data, 1, (size_t)size, f) == (size_t)size))
    {
        fprintf(index, "%s %s %ld %lu\n", kind, path, size, checksum(data, size));
        ok = 1;
    }

    if ((f != NULL) && (fclose(f) != 0))
    {
        ok = 0;
    }

    write_failed |= !ok;

    return ok;
}

/* The games' discs: the US release's in disc next to the launcher, and the
 * July 14 prototype's in the proto folder. A converted map keeps only the
 * objects every one of them has, so it loads in either game. */
#define MAX_GAME_DISCS 2

typedef struct
{
    ProtoBigFile *discs[MAX_GAME_DISCS];
    int count;
} GameDiscs;

static int games_have_object(void *ctx, const char *name)
{
    GameDiscs *g = (GameDiscs *)ctx;
    char path[MAX_PATH];
    int i;

    snprintf(path, sizeof(path), "\\kain2\\object\\%s\\%s.drm", name, name);

    for (i = 0; i < g->count; i++)
    {
        if (!proto_bigfile_has(g->discs[i], path))
        {
            return 0;
        }
    }

    return 1;
}

static void open_game_discs(GameDiscs *g)
{
    char folder[MAX_PATH];
    char image[MAX_PATH];
    int i;

    g->count = 0;

    for (i = 0; i < MAX_GAME_DISCS; i++)
    {
        ProtoBigFile *bf;
        int found;

        game_folder((i == 0) ? FOLDER_DISC : FOLDER_JULY14, folder, sizeof(folder));
        found = proto_disc_image_in(folder, image, sizeof(image)) ||
            ((i != 0) && proto_disc_dated("1999-07-14", image, sizeof(image)));
        bf = found ? proto_bigfile_open(image) : NULL;

        if (bf != NULL)
        {
            g->discs[g->count++] = bf;
        }
    }
}

static void close_game_discs(GameDiscs *g)
{
    int i;

    for (i = 0; i < g->count; i++)
    {
        proto_bigfile_close(g->discs[i]);
    }

    g->count = 0;
}

/* one file of the prototype's bigfile into the areas folder, and its index line */
static int copy_file(ProtoBigFile *bf, const char *folder, const char *path, const char *kind, FILE *index,
    unsigned char **keep, long *keepSize)
{
    char disk[MAX_PATH];
    unsigned char *data;
    long size = 0;
    FILE *f;
    int ok = 0;

    data = proto_bigfile_read(bf, path, &size);

    if (data == NULL)
    {
        return 0;
    }

    snprintf(disk, sizeof(disk), "%s%s", folder, path);
    make_folders(disk);
    f = fopen(disk, "wb");

    if ((f != NULL) && (fwrite(data, 1, (size_t)size, f) == (size_t)size))
    {
        fprintf(index, "%s %s %ld %lu\n", kind, path, size, checksum(data, size));
        ok = 1;
    }

    if ((f != NULL) && (fclose(f) != 0))
    {
        ok = 0;
    }

    write_failed |= !ok;

    if (keep != NULL)
    {
        *keep = data;
        *keepSize = size;
    }
    else
    {
        free(data);
    }

    return ok;
}

/* the maps of one prototype's disc image into proto\<date>\areas, next to the game */
static int extract_maps(const char *date, const char *image, ProtoAreasProgress progress, void *ctx,
    char *report, size_t reportSize)
{
    char folders[PROTO_FOLDERS][FOLDER_PATH];
    char folder[MAX_PATH];
    char indexPath[MAX_PATH];
    char tempPath[MAX_PATH];
    UnitSearch *s = (UnitSearch *)calloc(1, sizeof(UnitSearch));
    ProtoBigFile *bf = proto_bigfile_open(image);
    FILE *index;
    GameDiscs games;
    int format = 1;
    int convert;
    int left = 0;
    int done;
    int i;

    games.count = 0;

    if ((s == NULL) || (bf == NULL))
    {
        append(report, reportSize, "%s: its disc image could not be read.\n", date);
        proto_bigfile_close(bf);
        free(s);
        return 0;
    }

    say(progress, ctx, "Finding the maps of the %s prototype...", date);

    for (i = 0; i < (int)(sizeof(known_areas) / sizeof(known_areas[0])); i++)
    {
        add_prefix(s, known_areas[i], strlen(known_areas[i]));
    }

    /* the list grows as the portals name more areas */
    for (done = 0; done < s->prefixCount; done++)
    {
        int n;

        for (n = 0; n < MAX_UNIT_NUMBER; n++)
        {
            char unit[PROTO_UNIT_SIZE];
            char path[MAX_PATH];
            unsigned char *drm;
            long size = 0;

            snprintf(unit, sizeof(unit), "%s%d", s->prefixes[done], n);
            unit_path(unit, "drm", path, sizeof(path));

            if (!proto_bigfile_has(bf, path) || (s->unitCount >= MAX_UNITS))
            {
                continue;
            }

            drm = proto_bigfile_read(bf, path, &size);

            if (drm == NULL)
            {
                continue;
            }

            add_portal_areas(s, drm, size);
            free(drm);
            snprintf(s->units[s->unitCount++], PROTO_UNIT_SIZE, "%s", unit);
        }
    }

    qsort(s->units, s->unitCount, PROTO_UNIT_SIZE, compare_units);

    proto_folders(folders);
    snprintf(folder, sizeof(folder), "%s\\%s\\areas", folders[0], date);
    snprintf(indexPath, sizeof(indexPath), "%s\\%s", folder, INDEX_NAME);
    snprintf(tempPath, sizeof(tempPath), "%s\\%s.part", folder, INDEX_NAME);
    make_folders(tempPath);

    write_failed = 0;
    index = fopen(tempPath, "w");

    if (index == NULL)
    {
        append(report, reportSize, "%s: cannot write to %s.\n", date, folder);
        proto_bigfile_close(bf);
        free(s);
        return 0;
    }

    convert = proto_convert_known(date);

    if (convert)
    {
        open_game_discs(&games);
    }
    else if (proto_bigfile_early(bf))
    {
        format = 0;
    }

    say(progress, ctx, "Extracting the %d maps of the %s prototype%s...", s->unitCount, date,
        convert ? " (and converting them to the game's level format)" : "");

    for (i = 0; i < s->unitCount; i++)
    {
        char path[MAX_PATH];
        unsigned char *level;
        long size = 0;
        int e;

        unit_path(s->units[i], "drm", path, sizeof(path));
        level = proto_bigfile_read(bf, path, &size);

        if (level == NULL)
        {
            continue;
        }

        if (convert)
        {
            char crmPath[MAX_PATH];
            long crmSize = 0;
            long fresh = 0;
            unsigned char *crm;
            unsigned char *converted;

            unit_path(s->units[i], "crm", crmPath, sizeof(crmPath));
            crm = proto_bigfile_read(bf, crmPath, &crmSize);
            converted = proto_convert_level(date, level, size, crm, crmSize, (games.count > 0) ? games_have_object : NULL,
                &games, &fresh);
            free(crm);
            free(level);

            /* a file that isn't a map, or one the converter can't follow */
            if (converted == NULL)
            {
                left++;
                continue;
            }

            level = converted;
            size = fresh;
        }
        else if (!loads_as_is(level, size))
        {
            format = 0;
        }

        fprintf(index, "unit %s %d\n", s->units[i], format ? level_startable(level, size) : 0);
        write_file(folder, path, "file", index, level, size);

        if (format)
        {
            add_level_objects(s, level, size);
        }

        free(level);

        for (e = 1; e < 4; e++)
        {
            unit_path(s->units[i], unit_extensions[e], path, sizeof(path));
            copy_file(bf, folder, path, "file", index, NULL, NULL);
        }
    }

    close_game_discs(&games);

    /* the objects the maps name, for those the July build lacks (the
     * prototypes' up to February have another layout and are left out) */
    for (i = 0; (i < s->objectCount) && proto_convert_objects_load(date); i++)
    {
        int e;

        for (e = 0; e < 4; e++)
        {
            char path[MAX_PATH];

            snprintf(path, sizeof(path), object_paths[e], s->objects[i], s->objects[i]);
            copy_file(bf, folder, path, "object", index, NULL, NULL);
        }
    }

    fprintf(index, "version %d\n", INDEX_VERSION);
    fprintf(index, "format %d\n", format);

    /* without its index, it is extracted again the next time */
    if ((fclose(index) != 0) || write_failed)
    {
        append(report, reportSize, "%s: its maps could not be written to %s. Is the drive full?\n", date, folder);
        DeleteFileA(tempPath);
        proto_bigfile_close(bf);
        free(s);
        return 0;
    }

    MoveFileExA(tempPath, indexPath, MOVEFILE_REPLACE_EXISTING);

    if (!format)
    {
        append(report, reportSize, "%s: %d maps (an older level format the game can't load).\n", date, s->unitCount);
    }
    else if (convert)
    {
        append(report, reportSize, "%s: %d maps, converted to the game's level format%s.\n", date, s->unitCount - left,
            left ? " (some files that weren't maps left out)" : "");
    }
    else
    {
        append(report, reportSize, "%s: %d maps.\n", date, s->unitCount);
    }

    proto_bigfile_close(bf);
    free(s);

    return 1;
}

/* The maps of that prototype are all there, from this version's extraction. */
static int maps_are_ready(const char *date)
{
    char path[MAX_PATH];
    char line[128];
    int version = 0;
    FILE *f;

    proto_areas_folder(date, path, sizeof(path));
    strncat(path, "\\" INDEX_NAME, sizeof(path) - strlen(path) - 1);
    f = fopen(path, "r");

    while ((f != NULL) && (fgets(line, sizeof(line), f) != NULL))
    {
        sscanf(line, "version %d", &version);
    }

    if (f != NULL)
    {
        fclose(f);
    }

    return (version >= INDEX_VERSION) && (proto_areas_read(date, NULL, NULL, NULL) >= 0);
}

/* the maps of every disc in a proto folder that aren't extracted yet */
static void extract_folder(const char *proto, ProtoAreasProgress progress, void *ctx, char *report, size_t reportSize)
{
    char pattern[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE h;

    snprintf(pattern, sizeof(pattern), "%s\\*", proto);
    h = FindFirstFileA(pattern, &found);

    if (h == INVALID_HANDLE_VALUE)
    {
        return;
    }

    do
    {
        char image[MAX_PATH];
        char path[MAX_PATH];
        char date[PROTO_DATE_SIZE];
        int dated = archive_date(found.cFileName, date, sizeof(date)) && (strcmp(date, found.cFileName) == 0);

        snprintf(path, sizeof(path), "%s\\%s", proto, found.cFileName);

        /* a disc can also be in the proto folder itself */
        if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
        {
            snprintf(image, sizeof(image), "%s", path);
            dated = 0;
        }
        else if ((found.cFileName[0] == '.') || !proto_disc_image_in(path, image, sizeof(image)))
        {
            continue;
        }

        /* a folder named by its date is that prototype's. For any other name, the disc has the date */
        if ((dated || proto_disc_date(image, date, sizeof(date))) && !maps_are_ready(date))
        {
            extract_maps(date, image, progress, ctx, report, reportSize);
        }
    } while (FindNextFileA(h, &found));

    FindClose(h);
}

int proto_areas_extract(ProtoAreasProgress progress, void *ctx, char *report, size_t reportSize)
{
    char folders[PROTO_FOLDERS][FOLDER_PATH];
    int count = proto_folders(folders);
    Unpacking u;
    int i;

    if ((report != NULL) && (reportSize > 0))
    {
        report[0] = '\0';
    }

    u.progress = progress;
    u.ctx = ctx;
    u.report = report;
    u.reportSize = reportSize;
    each_archive(unpack_archive, &u);

    for (i = 0; i < count; i++)
    {
        extract_folder(folders[i], progress, ctx, report, reportSize);
    }

    return proto_areas_dates(NULL, 0);
}

static int compare_dates(const void *a, const void *b)
{
    return strcmp((const char *)a, (const char *)b);
}

int proto_areas_dates(char (*dates)[PROTO_DATE_SIZE], int max)
{
    char folders[PROTO_FOLDERS][FOLDER_PATH];
    char all[MAX_PROTOTYPES][PROTO_DATE_SIZE];
    int folderCount = proto_folders(folders);
    int count = 0;
    int i;

    for (i = 0; i < folderCount; i++)
    {
        char path[MAX_PATH];
        WIN32_FIND_DATAA found;
        HANDLE h;

        snprintf(path, sizeof(path), "%s\\*", folders[i]);
        h = FindFirstFileA(path, &found);

        if (h == INVALID_HANDLE_VALUE)
        {
            continue;
        }

        do
        {
            int k;

            if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || (found.cFileName[0] == '.') ||
                (strlen(found.cFileName) >= PROTO_DATE_SIZE))
            {
                continue;
            }

            snprintf(path, sizeof(path), "%s\\%s\\areas\\%s", folders[i], found.cFileName, INDEX_NAME);

            /* once if both folders have it */
            for (k = 0; (k < count) && (strcmp(all[k], found.cFileName) != 0); k++)
            {
            }

            if ((k == count) && (count < MAX_PROTOTYPES) && (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES))
            {
                snprintf(all[count++], PROTO_DATE_SIZE, "%s", found.cFileName);
            }
        } while (FindNextFileA(h, &found));

        FindClose(h);
    }

    qsort(all, count, PROTO_DATE_SIZE, compare_dates);

    for (i = 0; (dates != NULL) && (i < count) && (i < max); i++)
    {
        snprintf(dates[i], PROTO_DATE_SIZE, "%s", all[i]);
    }

    return count;
}

int proto_areas_read(const char *date, ProtoAreasUnit unitCb, ProtoAreasFile fileCb, void *ctx)
{
    char folder[MAX_PATH];
    char path[MAX_PATH];
    char line[512];
    int format = -1;
    FILE *f;

    proto_areas_folder(date, folder, sizeof(folder));
    snprintf(path, sizeof(path), "%s\\%s", folder, INDEX_NAME);
    f = fopen(path, "r");

    if (f == NULL)
    {
        return -1;
    }

    while (fgets(line, sizeof(line), f) != NULL)
    {
        char a[300];
        long length;
        unsigned long sum;
        int value;

        if (sscanf(line, "unit %15s", a) == 1)
        {
            int startable = 1;

            sscanf(line, "unit %*s %d", &startable);

            if (unitCb != NULL)
            {
                unitCb(ctx, a, startable);
            }
        }
        else if (sscanf(line, "file %299s %ld %lu", a, &length, &sum) == 3)
        {
            if (fileCb != NULL)
            {
                fileCb(ctx, a, length, sum, 0);
            }
        }
        else if (sscanf(line, "object %299s %ld %lu", a, &length, &sum) == 3)
        {
            if (fileCb != NULL)
            {
                fileCb(ctx, a, length, sum, 1);
            }
        }
        else if (sscanf(line, "format %d", &value) == 1)
        {
            format = value ? 1 : 0;
        }
    }

    fclose(f);

    /* an index without its last line was cut short */
    return format;
}
