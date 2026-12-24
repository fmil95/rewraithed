/*
 * A room change (LoadLevels in GAMELOOP.c, and the load queue of STRMLOAD.c).
 * With -uncut or with earlier areas, the texture block of the room that Raziel
 * enters is there before the next frame. When the queue cannot go on, the game
 * must not wait for it. With the disc's rooms, the block takes its turn.
 */
#include "common.h"
#include "Game/GAMELOOP.h"
#include "Game/DEBUG.h"
#include "Game/DRAW.h"
#include "Game/EVENT.h"
#include "Game/FONT.h"
#include "Game/LOAD3D.h"
#include "Game/MEMPACK.h"
#include "Game/SIGNAL.h"
#include "Game/STREAM.h"
#include "Game/STRMLOAD.h"
#include "Game/VOICEXA.h"
#include "Game/VRAM.h"
#include "../common/check.h"

#include <string.h>

enum { HOME = 1, NEXT, READS = 6, HOLD_LOADS = 0x800, ENOUGH = 5000 };

StreamUnit *LoadLevels(char *baseAreaName, GameTracker *gameTracker);
void LOAD_ProcessReadQueue_psx(void);

GameTracker gameTrackerX;

static BSPNode root;
static BSPTree tree = { .bspRoot = &root };
static Terrain terrain = { .BSPTreeArray = &tree };
static Level level = { .terrain = &terrain };
static StreamUnit unit;

static int order[16], loaded;       /* the files, in the order in which they came: 0 for a block, else the number of the file */
static int directory;               /* the drive has the list of this room's files */
static int no_block;                /* the disc has no block for the room */
static int reading;                 /* steps until the drive has read the file */
static int change;                  /* the file is in another directory */
static int rooms_changed = 1;
static int steps, voice;            /* steps of the queue, and those until the voice line ends */
static unsigned int clock_ms;
static NonBlockLoadEntry file;

/* --- the drive --- */

static int start(NonBlockLoadEntry *entry, int missing)
{
    change = missing || (entry->dirHash != directory);

    if (!change)
    {
        file = *entry;
        reading = READS;
    }

    return change;
}

void LOAD_CD_ReadPartOfFile(NonBlockLoadEntry *entry)
{
    start(entry, no_block);
}

void LOAD_NonBlockingReadFile(NonBlockLoadEntry *entry)
{
    static char memory[64];

    if (!start(entry, 0))
    {
        entry->loadAddr = (void *)memory;
    }
}

int LOAD_ChangeDirectoryByID(int id)
{
    directory = id;
    reading = 1;

    return 1;
}

int LOAD_ChangeDirectoryFlag(void) { return change; }
int LOAD_IsFileLoading(void) { return reading > 0; }

void LOAD_ProcessReadQueue_psx(void)
{
    steps++;
    clock_ms++;
    voice -= voice > 0;
    CHECK(steps < ENOUGH);

    if ((reading > 0) && (--reading == 0) && (file.fileHash != 0))
    {
        CHECK(loaded < COUNT(order));
        order[loaded++] = (file.retFunc == (void *)VRAM_TransferBufferToVram) ? 0 : (int)file.fileHash;
        file.fileHash = 0;
    }
}

Uint32 __wrap_SDL_GetTicks(void) { return clock_ms; }
void port_cd_pump(void) { }
int port_rooms_changed(void) { return rooms_changed; }
int VOICEXA_IsPlaying() { return voice > 0; }
int VOICEXA_IsPlayingOrPaused() { return voice > 0; }
void VOICEXA_Play(int number, int queued) { (void)number, (void)queued; voice = 600; }
void LOAD_InitCdStreamMode(void) { }

/* "room1.x": the last figure of the name is the file's number */
long LOAD_HashName(char *name) { return name[strlen(name) - 1] - '0'; }
long LOAD_HashUnit(char *name) { return name[strlen(name) - 1] - '0'; }

static intptr_t buffers[2];
void *LOAD_InitBuffers() { return buffers; }
void LOAD_CleanUpBuffers() { }
long LOAD_GetSearchDirectory() { return 0; }
void LOAD_SetSearchDirectory(long id) { (void)id; }
void LOAD_StopLoad() { reading = 0; file.fileHash = 0; }
void MEMPACK_SetMemoryBeingStreamed(char *address) { (void)address; }
void MEMPACK_SetMemoryDoneStreamed(char *address) { (void)address; }
void VRAM_TransferBufferToVram(void *data, long size, short status, void *data1, void *data2)
{
    (void)data, (void)size, (void)status, (void)data1, (void)data2;
}
void VRAM_LoadReturn(void *data, void *data1, void *data2) { (void)data, (void)data1, (void)data2; }
long TIMER_GetTimeMS() { return (long)clock_ms; }

void LOAD_InitCdLoader(char *bigFile, char *voiceFile) { (void)bigFile, (void)voiceFile; }

/* no scenario comes here */
void DEBUG_FatalError(const char *format, ...) { (void)format; CHECK(!"called"); }
void DRAW_LoadingMessage() { CHECK(!"called"); }
void VOICEXA_Tick() { CHECK(!"called"); }
void FONT_Print(const char *format, ...) { (void)format; CHECK(!"called"); }
long LOAD_RelocBinaryData(intptr_t *data, long size) { (void)data, (void)size; CHECK(!"called"); return 0; }
void MEMPACK_Return(char *address, long size) { (void)address, (void)size; CHECK(!"called"); }
void EVENT_AddSignalToReset(MultiSignal *signal) { (void)signal; CHECK(!"called"); }
void SIGNAL_HandleSignal(Instance *instance, Signal *signal, int now) { (void)instance, (void)signal, (void)now; CHECK(!"called"); }

/* --- STREAM.c: the room is loaded already, as a neighbour of the one before --- */

StreamUnit *STREAM_GetStreamUnitWithName(char *name) { (void)name; return &unit; }
StreamUnit *STREAM_LoadLevel(char *name, StreamUnitPortal *portal, int next) { (void)name, (void)portal, (void)next; return &unit; }
void STREAM_AbortAreaLoad(char *name) { (void)name; }
void STREAM_DumpLoadingObjects() { }

void STREAM_LoadMainVram(GameTracker *gameTracker, char *name, StreamUnit *streamUnit)
{
    (void)gameTracker, (void)name, (void)streamUnit;
    LOAD_NonBlockingBufferedLoad("room2", (void *)VRAM_TransferBufferToVram, buffers, NULL);
}

static int unneeded, came_in, aborted;      /* a room that the new one does not need, and what became of it */

static void finish_room(void *data, void *data1, void *data2) { (void)data, (void)data1, (void)data2; came_in++; }
static void abort_room(void *data, void *data1, void *data2) { (void)data, (void)data1, (void)data2; aborted++; }

/* as STREAM_DumpUnit does for a room that is still in the queue */
void PreloadAllConnectedUnits(StreamUnit *streamUnit, SVector *offset)
{
    (void)streamUnit, (void)offset;

    if (unneeded)
    {
        LOAD_AbortFileLoad("room3", abort_room);
    }

    LOAD_NonBlockingFileLoad("neighbour9", NULL, NULL, NULL, NULL, 1);
}

/* --- the scenarios --- */

static void set(const char *name)
{
    while (STREAM_PollLoadQueue() != 0)
    {
    }

    scenario = name;
    steps = loaded = voice = no_block = unneeded = came_in = aborted = 0;
    directory = HOME;
    gameTrackerX.gameFlags = 0;
    unit.used = 2;
    unit.level = &level;
    LOAD_ChangeDirectory("room1");
}

static void enter(void)
{
    LoadLevels("room2", &gameTrackerX);
}

static int has_block(void)
{
    int i;

    for (i = 0; (i < loaded) && (order[i] != 0); i++)
    {
    }

    return i < loaded;
}

/* what waits comes in later, a step in each frame */
static void check_rest(int files)
{
    while (STREAM_PollLoadQueue() != 0)
    {
    }

    CHECK((loaded == files) && has_block());
}

int main(void)
{
    static Object object;
    ObjectTracker tracker = { .object = &object };
    int before;

    STREAM_InitLoader("", "");
    set("an empty queue");
    enter();
    CHECK(has_block() && (loaded == 1));
    check_rest(2);

    /* the file that the drive reads comes to its end, and the others wait */
    set("neighbours of the room before it are in the queue");
    LOAD_NonBlockingFileLoad("room3", NULL, NULL, NULL, NULL, 1);
    LOAD_NonBlockingBufferedLoad("object4", (void *)VRAM_TransferBufferToVram, buffers, &tracker);
    LOAD_NonBlockingFileLoad("room5", NULL, NULL, NULL, NULL, 1);
    STREAM_PollLoadQueue();
    STREAM_PollLoadQueue();
    STREAM_PollLoadQueue();
    STREAM_PollLoadQueue();
    CHECK(LOAD_IsFileLoading() && (loaded == 0));
    enter();
    CHECK((loaded == 2) && (order[0] == 3) && (order[1] == 0));
    check_rest(5);

    set("the drive reads a room that the new one does not need");
    LOAD_NonBlockingFileLoad("room3", finish_room, NULL, NULL, NULL, 1);
    STREAM_PollLoadQueue();
    STREAM_PollLoadQueue();
    STREAM_PollLoadQueue();
    CHECK(LOAD_IsFileLoading() && (loaded == 0));
    unneeded = 1;
    enter();
    CHECK((aborted == 1) && (came_in == 0) && has_block() && (loaded == 1));
    check_rest(2);

    /* the next loads go to the end of the queue again */
    set("two room changes");
    enter();
    enter();
    CHECK(loaded == 2);
    check_rest(4);

    set("a voice line plays from the disc");
    LOAD_PlayXA(1);
    while (!VOICEXA_IsPlaying())
    {
        STREAM_PollLoadQueue();
    }
    before = steps;
    enter();
    CHECK(steps - before <= 1);
    check_rest(2);

    set("loading is held");
    while (STREAM_PollLoadQueue() != 0)
    {
    }
    gameTrackerX.gameFlags = HOLD_LOADS;
    before = steps;
    enter();
    CHECK(steps - before <= 1);
    gameTrackerX.gameFlags = 0;
    check_rest(2);

    rooms_changed = 0;
    set("the disc's own rooms");
    LOAD_NonBlockingFileLoad("room3", NULL, NULL, NULL, NULL, 1);
    LOAD_NonBlockingFileLoad("room5", NULL, NULL, NULL, NULL, 1);
    before = steps;
    enter();
    CHECK((steps == before) && (loaded == 0));
    check_rest(4);
    CHECK((order[0] == 3) && (order[1] == 5) && (order[2] == 0) && (order[3] == 9));
    rooms_changed = 1;

    /* it stays in the queue, so this comes last */
    set("the disc lacks the block");
    no_block = 1;
    before = (int)clock_ms;
    enter();
    CHECK((loaded == 0) && ((int)clock_ms - before <= 1001));

    return 0;
}
