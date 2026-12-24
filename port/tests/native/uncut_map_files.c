/*
 * The files that -uncut writes for the level viewer
 * (port/src/native/uncut_map_files.c), in a game folder of the test's own. Each
 * start of the game is a process, as the list of served files is made once.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "check.h"
#include "native/uncut_map_files.h"

#define CITY        "\\kain2\\area\\city\\bin\\"
#define CITY_DISK   "uncut/kain2/area/city/bin/"
#define OLD_TIME    1000000000

typedef struct Served
{
    const char *path, *bytes;
} Served;

static const Served two_rooms[] = {
    { CITY "city1.drm", "one" }, { CITY "city1.crm", "picture" }, { CITY "city2.drm", "two" }, { NULL, NULL } };
static const Served one_room[] = { { CITY "city1.drm", "one" }, { CITY "city1.crm", "picture" }, { NULL, NULL } };

static char report[512];

/* the result of a start that serves these files, with its report */
static int start(const Served *served)
{
    int ends[2], status;
    pid_t child;
    ssize_t n;

    CHECK(pipe(ends) == 0);
    child = fork();
    CHECK(child >= 0);

    if (child == 0)
    {
        int written;

        for (; served->path != NULL; served++)
        {
            uncut_map_files_add(served->path, (const unsigned char *)served->bytes, (long)strlen(served->bytes));
        }

        written = uncut_map_files_write(report, sizeof(report));
        _exit((write(ends[1], report, strlen(report)) >= 0) ? written : 2);
    }

    close(ends[1]);
    n = read(ends[0], report, sizeof(report) - 1);
    report[(n > 0) ? n : 0] = '\0';
    close(ends[0]);
    CHECK((waitpid(child, &status, 0) == child) && WIFEXITED(status) && (WEXITSTATUS(status) < 2));

    return WEXITSTATUS(status);
}

static void put(const char *path, const char *bytes)
{
    FILE *f = fopen(path, "wb");

    CHECK(f != NULL);
    fputs(bytes, f);
    fclose(f);
}

static int has(const char *path, const char *bytes)
{
    char data[512];
    size_t n;
    FILE *f = fopen(path, "rb");

    if (f == NULL)
    {
        return 0;
    }

    n = fread(data, 1, sizeof(data) - 1, f);
    data[n] = '\0';
    fclose(f);

    return strcmp(data, bytes) == 0;
}

static int is_there(const char *path)
{
    struct stat st;

    return stat(path, &st) == 0;
}

static void make_old(const char *path)
{
    struct timespec when[2] = { { OLD_TIME, 0 }, { OLD_TIME, 0 } };

    CHECK(utimensat(AT_FDCWD, path, when, 0) == 0);
}

static int is_old(const char *path)
{
    struct stat st;

    CHECK(stat(path, &st) == 0);

    return st.st_mtime == OLD_TIME;
}

/* a folder that the start with two rooms made, a long time ago */
static void begin(const char *name)
{
    scenario = name;
    CHECK(system("chmod -R u+w . && rm -rf uncut mods") == 0);
    CHECK(start(two_rooms) == 1);
    make_old("uncut/index.txt");
    make_old(CITY_DISK "city1.drm");
    make_old(CITY_DISK "city1.crm");
    make_old(CITY_DISK "city2.drm");
}

static void only_the_rooms(void)
{
    static const Served served[] = {
        { CITY "city1.drm", "one" }, { "\\kain2\\object\\raziel\\raziel.drm", "object" }, { "\\units.txt", "units" },
        { CITY "city1.pcm", "sound" }, { "\\KAIN2\\Area\\City\\bin\\CITY1.DRM", "later" }, { NULL, NULL } };

    begin("only the rooms are written, and the first file for a path counts");
    CHECK(system("rm -rf uncut") == 0);
    CHECK(start(served) == 1);
    CHECK(has(CITY_DISK "city1.drm", "one"));
    CHECK(has("uncut/index.txt", CITY "city1.drm\n"));
    CHECK(!is_there("uncut/kain2/object") && !is_there("uncut/units.txt") && !is_there(CITY_DISK "city1.pcm"));
    CHECK(!is_there("uncut/index.old") && !is_there("uncut/index.new"));
}

static void the_same_rooms(void)
{
    begin("the same rooms are not written again");
    CHECK(start(two_rooms) == 1);
    CHECK(is_old(CITY_DISK "city1.drm") && is_old(CITY_DISK "city1.crm") && is_old(CITY_DISK "city2.drm"));
    CHECK(is_old("uncut/index.txt"));
}

static void a_changed_room(void)
{
    static const Served served[] = {
        { CITY "city1.drm", "ONE" }, { CITY "city1.crm", "picture, longer" }, { CITY "city2.drm", "two" }, { NULL, NULL } };

    begin("only a changed room is written");
    CHECK(start(served) == 1);
    CHECK(has(CITY_DISK "city1.drm", "ONE") && has(CITY_DISK "city1.crm", "picture, longer"));
    CHECK(is_old(CITY_DISK "city2.drm"));
}

static void a_room_that_is_gone(void)
{
    begin("a room that is no longer served goes away, and a file of the player stays");
    put(CITY_DISK "city9.drm", "the player's");
    CHECK(start(one_room) == 1);
    CHECK(!is_there(CITY_DISK "city2.drm"));
    CHECK(has(CITY_DISK "city9.drm", "the player's"));
    CHECK(is_old(CITY_DISK "city1.drm"));
    CHECK(has("uncut/index.txt", CITY "city1.drm\n" CITY "city1.crm\n"));
}

static void an_edited_index(void)
{
    begin("an index cannot name a file outside the areas");
    CHECK(system("mkdir -p mods uncut/kain2/object") == 0);
    put("mods/city3.drm", "a mod");
    put("uncut/kain2/object/raziel.drm", "an object");
    put("uncut/notes.txt", "notes");
    put(CITY_DISK "notes", "no ending");
    put("uncut/index.txt", "\\kain2\\area\\..\\..\\..\\mods\\city3.drm\n\\kain2\\object\\raziel.drm\n\\notes.txt\n"
        CITY "notes\n\n");
    CHECK(start(two_rooms) == 1);
    CHECK(is_there("mods/city3.drm") && is_there("uncut/kain2/object/raziel.drm") && is_there("uncut/notes.txt"));
    CHECK(is_there(CITY_DISK "notes"));
}

/* index.txt says that the folder is complete, so it is not there after a start that could not write */
static void a_start_that_breaks_off(void)
{
    static const Served served[] = {
        { CITY "city3.drm", "three" }, { CITY "city4.drm", "four" }, { NULL, NULL } };

    begin("a start that breaks off is not complete, and the next one cleans up after it");
    CHECK(mkdir(CITY_DISK "city4.drm", 0700) == 0);
    CHECK(start(served) == 0);
    CHECK(strstr(report, "city4.drm") != NULL);
    CHECK(!is_there("uncut/index.txt"));
    CHECK(has(CITY_DISK "city3.drm", "three"));

    CHECK(rmdir(CITY_DISK "city4.drm") == 0);
    CHECK(start(one_room) == 1);
    CHECK(!is_there(CITY_DISK "city2.drm") && !is_there(CITY_DISK "city3.drm"));
    CHECK(has("uncut/index.txt", CITY "city1.drm\n" CITY "city1.crm\n") && !is_there("uncut/index.old"));
}

static void a_folder_without_rights(void)
{
    begin("the game goes on when it cannot write");
    CHECK(chmod("uncut", 0500) == 0);

    /* root can write in each folder */
    if (geteuid() != 0)
    {
        CHECK(start(one_room) == 0);
        CHECK(strstr(report, "index.old") != NULL);
        CHECK(is_there(CITY_DISK "city2.drm") && is_old("uncut/index.txt"));
    }

    CHECK(chmod("uncut", 0700) == 0);
}

int main(void)
{
    char root[] = "/tmp/uncut_map_files.XXXXXX";
    char exe[256];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);

    /* the uncut folder is the one next to the AppImage */
    scenario = "a folder for the test";
    CHECK(n > 0);
    exe[n] = '\0';
    *strrchr(exe, '/') = '\0';
    CHECK((mkdtemp(root) != NULL) && (chdir(root) == 0));
    setenv("APPDIR", exe, 1);
    snprintf(exe, sizeof(exe), "%s/Rewraithed", root);
    setenv("APPIMAGE", exe, 1);

    only_the_rooms();
    the_same_rooms();
    a_changed_room();
    a_room_that_is_gone();
    an_edited_index();
    a_start_that_breaks_off();
    a_folder_without_rights();

    snprintf(exe, sizeof(exe), "rm -rf %s", root);
    return system(exe) != 0;
}
