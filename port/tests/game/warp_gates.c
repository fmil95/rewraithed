/*
 * The warp gates (STREAM.c and warpgate_hooks.c). Their order, with and without
 * -uncut's two rooms. The emblems of those two in another gate's room.
 */
#include "common.h"
#include "Game/STREAM.h"
#include "../common/check.h"

#include <assert.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

enum { WORDS = 512, LINES = 256, HEADER = 36 };

extern WarpRoom port_warp_rooms[16];
extern WarpGateLoadInformation WarpGateLoadInfo;

void port_warpgate_push_covers(void);

GameTracker gameTrackerX;
Camera theCamera;
ObjectAccess objectAccess[28];
int hud_warp_arrow_flash;

static int uncut, converted;
static char folder[64];                         /* the converted Lost Levels */
static unsigned short memory[LINES][WORDS];     /* the texture block of the room that Raziel is in */
static int copied;

int port_has_flag(const char *name)
{
    return uncut && (strcmp(name, "-uncut") == 0);
}

int port_mod_has_file(const char *game_path)
{
    return converted && (strstr(game_path, "retreat9.drm") != NULL);
}

unsigned long SndPlayVolPan(unsigned int sample, unsigned short vol, unsigned short pan, short pitch)
{
    (void)sample, (void)vol, (void)pan, (void)pitch;

    return 0;
}

void lost_levels_folder(char *out, size_t size)
{
    snprintf(out, size, "%s", folder);
}

int port_StoreImage(RECT16 *rect, u_long *p)
{
    int y;

    for (y = 0; y < rect->h; y++)
    {
        memcpy((unsigned short *)p + y * rect->w, &memory[rect->y + y][rect->x - 512], (size_t)rect->w * 2);
    }

    return 0;
}

int port_LoadImage(RECT16 *rect, u_long *p)
{
    int y;

    CHECK((rect->x >= 512) && (rect->x + rect->w <= 1024) && (rect->y >= 0) && (rect->y + rect->h <= LINES));

    for (y = 0; y < rect->h; y++)
    {
        memcpy(&memory[rect->y + y][rect->x - 512], (unsigned short *)p + y * rect->w, (size_t)rect->w * 2);
    }

    copied++;

    return 0;
}

/* `room` and the one after it, both ways */
static void check_step(char *room, char *next)
{
    static Instance face;

    WarpGateLoadInfo.warpFaceInstance = &face;
    WarpGateLoadInfo.loading = 4;
    CurrentWarpNumber = WARPGATE_GetWarpRoomIndex(room);
    WARPGATE_IncrementIndex();
    assert(strcmp(port_warp_rooms[CurrentWarpNumber].name, next) == 0);

    WarpGateLoadInfo.warpFaceInstance = &face;
    WarpGateLoadInfo.loading = 4;
    WARPGATE_DecrementIndex();
    assert(strcmp(port_warp_rooms[CurrentWarpNumber].name, room) == 0);
}

/* --- the emblems --- */

enum { GATES = 2, PLACES = 6 };

static const char *const gate[GATES] = { "undrct23", "retreat9" };

/* invented places, in the order of the converter: undrct23's six, then retreat9's */
static const short place[GATES][PLACES][4] =
{
    { { 32, 10, 16, 63 }, { 200, 240, 16, 1 }, { 64, 20, 16, 63 }, { 216, 240, 16, 1 }, { 496, 100, 16, 63 }, { 232, 240, 16, 1 } },
    { { 128, 0, 16, 63 }, { 200, 255, 16, 1 }, { 144, 0, 16, 63 }, { 216, 255, 16, 1 }, { 0, 180, 16, 63 }, { 232, 255, 16, 1 } }
};

/* each word of the block of gate `g`: never 0, and another one than its neighbours */
static unsigned short word(int g, int x, int y)
{
    return (unsigned short)(((y * 131 + x * 7 + g * 5000) % 65535) + 1);
}

/* lost\index.txt with `places` lines. `named`: the room's name is before the place. */
static void write_folder(int named, int places)
{
    char path[200];
    FILE *f;
    int g, i, x, y;

    strcpy(folder, "/tmp/warp_gates.XXXXXX");
    CHECK(mkdtemp(folder) != NULL);
    snprintf(path, sizeof(path), "mkdir -p %s/kain2/area/undrct/bin %s/kain2/area/retreat/bin", folder, folder);
    CHECK(system(path) == 0);
    snprintf(path, sizeof(path), "%s/index.txt", folder);
    CHECK((f = fopen(path, "w")) != NULL);
    fprintf(f, "objects 1\nversion 22\n");

    for (i = 0; i < places; i++)
    {
        const short *p = place[i / PLACES][i % PLACES];

        fprintf(f, "gate_vram %s%s%d %d %d %d\n", named ? gate[i / PLACES] : "", named ? " " : "", p[0], p[1], p[2], p[3]);
    }

    fclose(f);

    for (g = 0; g < GATES; g++)
    {
        snprintf(path, sizeof(path), "%s/kain2/area/%s/bin/%s.crm", folder, (g == 0) ? "undrct" : "retreat", gate[g]);
        CHECK((f = fopen(path, "wb")) != NULL);

        for (i = 0; i < HEADER; i++)
        {
            fputc(0, f);
        }

        for (y = 0; y < LINES; y++)
        {
            for (x = 0; x < WORDS; x++)
            {
                unsigned short w = word(g, x, y);

                fwrite(&w, 2, 1, f);
            }
        }

        fclose(f);
    }
}

static void remove_folder(void)
{
    char command[100];

    snprintf(command, sizeof(command), "rm -r %s", folder);
    CHECK(system(command) == 0);
}

/* a frame with Raziel in `room`. The gates of `seen` (bit g: gate g) are loaded. */
static void frame(const char *room, int seen)
{
    int g;

    strcpy(gameTrackerX.baseAreaName, room);

    for (g = 0; g < GATES; g++)
    {
        strcpy(StreamTracker.StreamList[2 + g].baseAreaName, gate[g]);
        StreamTracker.StreamList[2 + g].used = (seen & (1 << g)) ? 2 : 0;
    }

    copied = 0;
    port_warpgate_push_covers();
}

/* the block has the emblems of the gates in `there`, and nothing else */
static void check_memory(int there)
{
    static unsigned short want[LINES][WORDS];
    int g, i, x, y;

    memset(want, 0, sizeof(want));

    for (g = 0; g < GATES; g++)
    {
        for (i = 0; (there & (1 << g)) && (i < PLACES); i++)
        {
            const short *p = place[g][i];

            for (y = p[1]; y < p[1] + p[3]; y++)
            {
                for (x = p[0]; x < p[0] + p[2]; x++)
                {
                    want[y][x] = word(g, x, y);
                }
            }
        }
    }

    CHECK(memcmp(want, memory, sizeof(want)) == 0);
}

/* The file is read one time only, so each scenario is a process. Returns what it says. */
static const char *run(const char *name, void (*test)(void))
{
    static char said[2000];
    int out[2], status, n = 0, k;
    pid_t child;

    scenario = name;
    fflush(NULL);
    CHECK((pipe(out) == 0) && ((child = fork()) >= 0));

    if (child == 0)
    {
        dup2(out[1], STDOUT_FILENO);
        test();
        fflush(stdout);
        _exit(0);
    }

    close(out[1]);

    while ((n < (int)sizeof(said) - 1) && ((k = (int)read(out[0], said + n, sizeof(said) - 1 - n)) > 0))
    {
        n += k;
    }

    said[n] = '\0';
    close(out[0]);
    CHECK((waitpid(child, &status, 0) == child) && WIFEXITED(status) && (WEXITSTATUS(status) == 0));

    return said;
}

static void emblems(void)
{
    frame("under2", 3);         /* no gate here */
    check_memory(0);
    frame("under3", 0);
    check_memory(0);
    frame("under3", 1);
    check_memory(1);
    frame("under3", 1);
    CHECK(copied == 0);         /* they are there */
    frame("under3", 3);
    check_memory(3);
    memset(memory, 0, sizeof(memory));      /* the room's own block came after the warp */
    frame("undrct23", 2);
    check_memory(2);
}

static void no_emblems(void)
{
    frame("under3", 3);
    check_memory(0);
}

/* The log tells at the start, not first at a gate. */
static void start(void)
{
    frame("under1", 0);
}

static void test_emblems(void)
{
    static const char missing[] = "-uncut: no ";
    char command[120];

    uncut = converted = 1;
    write_folder(0, GATES * PLACES);
    CHECK(strstr(run("the places alone", emblems), missing) == NULL);
    remove_folder();
    write_folder(1, GATES * PLACES);
    CHECK(strstr(run("the places with their room", emblems), missing) == NULL);
    remove_folder();
    write_folder(0, 0);
    CHECK(strstr(run("no places", no_emblems), missing) != NULL);
    remove_folder();
    write_folder(0, GATES * PLACES);
    snprintf(command, sizeof(command), "rm %s/kain2/area/retreat/bin/retreat9.crm", folder);
    CHECK(system(command) == 0);
    CHECK(strstr(run("no block of retreat9", start), missing) != NULL);
    remove_folder();
    write_folder(0, GATES * PLACES - 1);
    CHECK(strstr(run("a place is missing", start), missing) != NULL);
    uncut = 0;
    CHECK(strstr(run("a place is missing, without -uncut", start), missing) == NULL);
    remove_folder();
}

int main(void)
{
    int i;

    for (i = 0; i < 3; i++)
    {
        uncut = i & 1;
        converted = i & 2;
        check_step("chrono17", "under3");
    }

    uncut = converted = 1;
    check_step("city6", "cathy58");
    check_step("chrono17", "undrct23");
    check_step("undrct23", "retreat9");
    check_step("retreat9", "under3");
    test_emblems();

    return 0;
}
