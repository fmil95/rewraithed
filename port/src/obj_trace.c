/*
 * Debug: -objtrace (on the command line or in the launcher's Parameters) or
 * REWRAITHED_OBJTRACE=1 logs the physical objects (blocks and the
 * like) near Raziel to rewraithed.log, one line each time one changes:
 * position, flags, the matrix it is drawn with (a null matrix, or its
 * translation moving more than 64 units), its model, fade, its link to a
 * parent, its physics mode, its push path and the animation it plays
 * (which of its object's animations, keys, and the root motion so far). A line also says when one leaves the
 * instance list. -objtrace <distance> or REWRAITHED_OBJTRACE=<distance> sets
 * how near (default 2000).
 *
 * During a shift to the spectral realm it also logs each push block's ground
 * test (port_obj_trace_shift).
 *
 * Called once a frame from port_DrawOTag (gpu_hooks.c).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common.h"
#include "Game/GAMELOOP.h"
#include "Game/PHYSOBS.h"

#define MAX_TRACED 32

typedef struct
{
    Instance *instance;
    long uniqueID;
    char name[17];
    Position position;
    long flags;
    long flags2;
    MATRIX *matrix;
    long tx, ty, tz;
    short currentModel;
    short fadeValue;
    Instance *linkParent;
    long attachedID;
    long mode;
    short path;
    short numAnims;
    G2AnimKeylist *keylist;
    int keylistIndex;           /* which of object->animList, -1: none of them */
    int keyCount;
    int timePerKey;
    G2SVector3 rootTrans;
    int seen;
} TracedObject;

static TracedObject traced[MAX_TRACED];
static int frame;

int port_has_flag(const char *name);
const char *port_arg(const char *name);   /* port/src/pc_main.c */

/* on with REWRAITHED_OBJTRACE or -objtrace (which the launcher's
 * Parameters can pass) */
int port_obj_trace_on(void)
{
    static int on = -1;

    if (on < 0)
    {
        on = (getenv("REWRAITHED_OBJTRACE") != NULL) || port_has_flag("-objtrace");
    }

    return on;
}

/* REWRAITHED_OBJTRACE=<distance> or -objtrace <distance>; else 2000 */
static long near_distance(void)
{
    const char *value = getenv("REWRAITHED_OBJTRACE");
    long d;

    if (value == NULL)
    {
        value = port_arg("-objtrace");
    }

    d = (value != NULL) ? atol(value) : 0;

    return (d > 1) ? d : 2000;
}

static int is_near(Instance *a, Instance *b, long d)
{
    long dx = (long)a->position.x - b->position.x;
    long dy = (long)a->position.y - b->position.y;
    long dz = (long)a->position.z - b->position.z;

    return (labs(dx) < d) && (labs(dy) < d) && (labs(dz) < d);
}

static void snapshot(TracedObject *t, Instance *instance)
{
    size_t n = sizeof(instance->introName);

    t->instance = instance;
    t->uniqueID = instance->introUniqueID;
    memcpy(t->name, instance->introName, (n < 16) ? n : 16);
    t->name[(n < 16) ? n : 16] = '\0';
    t->position = instance->position;
    t->flags = instance->flags;
    t->flags2 = instance->flags2;
    t->matrix = instance->matrix;
    t->tx = (instance->matrix != NULL) ? instance->matrix[0].t[0] : 0;
    t->ty = (instance->matrix != NULL) ? instance->matrix[0].t[1] : 0;
    t->tz = (instance->matrix != NULL) ? instance->matrix[0].t[2] : 0;
    t->currentModel = instance->currentModel;
    t->fadeValue = instance->fadeValue;
    t->linkParent = instance->LinkParent;
    t->attachedID = instance->attachedID;
    t->mode = (instance->extraData != NULL) ? ((PhysObData *)instance->extraData)->Mode : -1;
    t->path = (instance->extraData != NULL) ? ((PhysObData *)instance->extraData)->PathNumber : -1;
    t->numAnims = (instance->object != NULL) ? instance->object->numAnims : -1;
    t->keylist = (instance->anim.sectionCount > 0) ? instance->anim.section[0].keylist : NULL;
    t->keylistIndex = -1;

    if ((instance->object != NULL) && (instance->object->animList != NULL) && (t->keylist != NULL))
    {
        int i;

        for (i = 0; i < instance->object->numAnims; i++)
        {
            if (instance->object->animList[i] == t->keylist)
            {
                t->keylistIndex = i;
                break;
            }
        }
    }

    t->keyCount = (t->keylist != NULL) ? t->keylist->keyCount : -1;
    t->timePerKey = (t->keylist != NULL) ? t->keylist->timePerKey : -1;
    t->rootTrans = instance->anim.rootTrans;
}

static int changed(const TracedObject *a, const TracedObject *b)
{
    return (a->position.x != b->position.x) || (a->position.y != b->position.y) || (a->position.z != b->position.z) ||
        (a->flags != b->flags) || (a->flags2 != b->flags2) || ((a->matrix == NULL) != (b->matrix == NULL)) ||
        (labs(a->tx - b->tx) > 64) || (labs(a->ty - b->ty) > 64) || (labs(a->tz - b->tz) > 64) ||
        (a->currentModel != b->currentModel) || (a->fadeValue != b->fadeValue) ||
        (a->linkParent != b->linkParent) || (a->attachedID != b->attachedID) || (a->mode != b->mode) ||
        (a->path != b->path) || (a->keylist != b->keylist);
}

static void print(const char *what, const TracedObject *t, Instance *player)
{
    printf("[obj] frame %d %s %s id %ld pos %d,%d,%d flags %08lx flags2 %08lx matrix %p t %ld,%ld,%ld model %d fade %d "
        "parent %p attached %ld mode %08lx path %d anim %d of %d (keylist %p, %d keys x %d) root %d,%d,%d "
        "| raziel %d,%d,%d state %ld\n",
        frame, what, t->name, t->uniqueID, t->position.x, t->position.y, t->position.z,
        (unsigned long)t->flags, (unsigned long)t->flags2, (void *)t->matrix, t->tx, t->ty, t->tz,
        t->currentModel, t->fadeValue, (void *)t->linkParent, t->attachedID, (unsigned long)t->mode,
        t->path, t->keylistIndex, t->numAnims, (void *)t->keylist, t->keyCount, t->timePerKey,
        t->rootTrans.x, t->rootTrans.y, t->rootTrans.z,
        player ? player->position.x : 0, player ? player->position.y : 0, player ? player->position.z : 0,
        player ? (long)player->currentMainState : -1);
}

void port_obj_trace(void)
{
    Instance *player = gameTrackerX.playerInstance;
    Instance *instance;
    long d = near_distance();
    int i;

    frame++;

    if ((player == NULL) || (gameTrackerX.instanceList == NULL))
    {
        return;
    }

    for (i = 0; i < MAX_TRACED; i++)
    {
        traced[i].seen = 0;
    }

    for (instance = gameTrackerX.instanceList->first; instance != NULL; instance = instance->next)
    {
        TracedObject now;
        int slot = -1;
        int free_slot = -1;

        if ((instance == player) || !CheckPhysOb(instance))
        {
            continue;
        }

        for (i = 0; i < MAX_TRACED; i++)
        {
            if ((traced[i].instance == instance) && (traced[i].uniqueID == instance->introUniqueID))
            {
                slot = i;
                break;
            }

            if ((free_slot < 0) && (traced[i].instance == NULL))
            {
                free_slot = i;
            }
        }

        /* objects already traced stay traced, however far they go */
        if ((slot < 0) && !is_near(instance, player, d))
        {
            continue;
        }

        snapshot(&now, instance);

        if (slot < 0)
        {
            if (free_slot < 0)
            {
                continue;
            }

            slot = free_slot;
            traced[slot] = now;
            print("near", &now, player);
        }
        else if (changed(&traced[slot], &now))
        {
            traced[slot] = now;
            print("change", &now, player);
        }

        traced[slot].seen = 1;
    }

    for (i = 0; i < MAX_TRACED; i++)
    {
        if ((traced[i].instance != NULL) && !traced[i].seen)
        {
            print("gone", &traced[i], player);
            traced[i].instance = NULL;
        }
    }

    fflush(stdout);
}

/* A push block during a shift to the spectral realm (PHYSOBS.c moves it to the
 * ground that its line test finds): once per frame, with what is under it.
 * `reach`: how far down the ground is, 1280 if there is none. */
void port_obj_trace_shift(Instance *block, PCollideInfo *ground, int reach)
{
    Instance *player = gameTrackerX.playerInstance;
    Instance *under = ((ground->type == 2) || (ground->type == 5)) ? ground->inst : NULL;

    if (!port_obj_trace_on() || (player == NULL) || !is_near(block, player, near_distance()))
    {
        return;
    }

    printf("[shift] frame %d morph %d timeMult %ld block %ld z %d rest %d mode %lx attached %ld | ground type %d "
        "id %ld reach %d speed %ld | Raziel z %d attached %ld\n", frame, (int)gameTrackerX.gameData.asmData.MorphTime,
        (long)gameTrackerX.timeMult, (long)block->introUniqueID, block->position.z,
        ((PhysObData *)block->extraData)->pz, (long)((PhysObData *)block->extraData)->Mode, (long)block->attachedID,
        ground->type, (under != NULL) ? (long)under->introUniqueID : 0, reach, (long)block->zVel, player->position.z,
        (long)player->attachedID);
}
