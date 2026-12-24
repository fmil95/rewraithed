/*
 * PC wrappers for functions in soul-re's LOAD3D.c
 * (renamed there to <name>_psx through port/overrides.txt), and the waits for
 * its queue (STRMLOAD.c).
 */
#include "common.h"
#include "Game/LOAD3D.h"
#include "Game/STREAM.h"
#include "Game/STRMLOAD.h"
#include "Game/VRAM.h"
#include "settings.h"

#include <SDL.h>

void LOAD_ProcessReadQueue_psx(void);

extern GameTracker gameTrackerX;
extern LoadQueueEntry *loadHead;       /* STRMLOAD.c */

/* The loader polls this while waiting for data; it is also where the
 * emulated CD drive gets to deliver its sectors. */
void LOAD_ProcessReadQueue(void)
{
    port_cd_pump();

    LOAD_ProcessReadQueue_psx();
}

/* The game loads the units next to the one Raziel enters in the
 * background, a few sectors per frame. With "Preload Chunks" they are all
 * loaded right away instead (at most 5 s), as at the start of a level. */
void port_preload_wait(void)
{
    Uint32 start;

    if (!port_settings.preloadChunks)
    {
        return;
    }

    start = SDL_GetTicks();

    while ((STREAM_PollLoadQueue() != 0) && ((SDL_GetTicks() - start) < 5000))
    {
    }
}

/* A room's texture block, and not that of an object, which has a tracker. Only
 * these reads have the status 5 or 6. An entry for another directory
 * (LOAD_ChangeDirectory) can still have the functions of the block before it. */
static int block_in_queue(void)
{
    const LoadQueueEntry *entry = loadHead;

    while ((entry != NULL) && (((entry->status != 5) && (entry->status != 6)) ||
           (entry->loadEntry.retFunc != (void *)VRAM_TransferBufferToVram) || (entry->loadEntry.retData2 != NULL)))
    {
        entry = entry->next;
    }

    return entry != NULL;
}

/* Raziel enters a room that is loaded already. The game draws it with the
 * block of the room before it until its own one is there. That takes 7 frames,
 * or more when other files wait. Nobody sees it on the disc, where each block
 * has all pictures of the next rooms. The blocks of -uncut, of the prototypes
 * and of the Lost Levels do not. With these (port_rooms_changed) the block comes
 * first, and the game waits for it. Without them, the disc's order stays. */
void port_block_first(void)
{
    if (port_rooms_changed())
    {
        STREAM_NextLoadFromHead();
    }
}

/* The wait for that block, about one frame.
 *
 * It does not wait when the queue stands still. Then a voice line plays from
 * the disc, or a script holds the loads. A file that the disc lacks stays in the
 * queue forever, so there is a limit of 1 s. */
void port_block_wait(void)
{
    Uint32 start = SDL_GetTicks();

    while (port_rooms_changed() && block_in_queue() && (loadHead->status != 8) && (loadHead->status != 9) &&
           !(gameTrackerX.gameFlags & 0x800) && ((SDL_GetTicks() - start) < 1000))
    {
        STREAM_PollLoadQueue();
    }
}
