/*
 * -uncut: day and night, as in the April 14, 1999 prototype. The release still
 * runs the clock, and one day is 144 minutes of play. Its units still hold the
 * light of dawn, day, dusk and night, but nothing applies it.
 *
 *  - Outdoors, and in rooms open to the sky, the terrain's colours and the
 *    background follow the clock (Level.TODLighting, Level.TODbackColor).
 *    Sunbeams (BSP tree flag 0x40) fade out for the night. Called from
 *    GAMELOOP_Process, STREAM_FinishLoad and the plane shift in STREAM.c
 *    (fixups), and from the vertex objects' routine in HASM_2.s
 *    (cmake/Hasm.cmake).
 *  - The sun burns vampires by day only. Called from MON_CheckTerrain (fixup).
 *  - The music has its night mix outdoors. Called from ProcessInteractiveMusic
 *    in RAZIEL.c (fixup).
 *  - A save keeps the time. Called from SAVEINFO.c (fixups).
 */
#include "common.h"
#include "Game/GAMELOOP.h"
#include "Game/HASM.h"
#include "Game/SAVEINFO.h"
#include "Game/SOUND.h"
#include "Game/STREAM.h"
#include "Game/PSX/AADLIB.h"
#include "uncut_daylight.h"

#include <string.h>

#define FULL            4096    /* full light, or a whole realm */

#define UNIT_OUTDOORS   0x2
#define UNIT_EXTRA      0x4000  /* the music's other piece, or its night mix */
#define UNIT_DAYLIGHT   0x8000  /* no unit on the disc has it. port_daylight_load sets it */

#define TREE_SUNBEAM    0x40
#define VMO_COLORS      0x4

#define DAY             700
#define NIGHT           1900
#define PHASE_DAY       2       /* GAMELOOP_GetTimeOfDayIdx: 0 night, 1 dawn, 3 dusk */

extern MusicLoadInfo musicInfo;     /* SOUND.c */
int port_has_flag(const char *name);  /* pc_main.c */
void GAMELOOP_CalcGameTime(void);
int EnterCriticalSection(void);
void ExitCriticalSection(void);

/* Rooms open to the sky that the release does not mark as outdoors. Without
 * the light they stay bright at night next to the dark units outside. */
static const char *const open_rooms[] =
{
    "aluka1", "aluka44", "cathy6", "city19", "cityout2", "clfpil1", "clfsubb1", "clfsubb2", "clfsubb3", "fill2",
    "filtuna1", "filtunb1", "gastuna1", "huba1", "huba2", "huba3", "huba19", "huba20", "hubb2", "nightb1",
    "nightb4", "nightb8", "out6", "out7", "stone8", "stone9", "suntnl1", "tompil2", "tompil4", "train6",
};

static int enabled(void)
{
    static int uncut = -1;

    if (uncut < 0)
    {
        uncut = port_has_flag("-uncut");
    }

    return uncut;
}

/* The two phases around the time, and how far it is between them. Dawn and
 * dusk reach their own light half-way, at 30 minutes. */
static int phases(int *from, int *to)
{
    int minute = gameTrackerX.timeOfDay % 100;

    *from = *to = GAMELOOP_GetTimeOfDayIdx(gameTrackerX.timeOfDay);

    if (*from == 0 || *from == PHASE_DAY)
    {
        return 0;
    }

    if (minute < 30)
    {
        *from -= 1;
    }
    else
    {
        *to = (*to + 1) & 3;
        minute -= 30;
    }

    return (minute * FULL) / 30;
}

static int between(int from, int to, int ratio)
{
    return from + (((to - from) * ratio) >> 12);
}

static void light(Level *level, int *rgb)
{
    int from, to, i;
    int ratio = phases(&from, &to);

    for (i = 0; i < 3; i++)
    {
        rgb[i] = (level->unitFlags & UNIT_DAYLIGHT) ? between(level->TODLighting[from][i], level->TODLighting[to][i], ratio) : FULL;
    }
}

/* How much of the Spectral realm shows, also half-way through a shift. */
static int spectral(int shifting)
{
    int fade = shifting ? (gameTrackerX.gameData.asmData.MorphTime * FULL) / 1000 : 0;

    return (gameTrackerX.gameData.asmData.MorphType != 0) ? (FULL - fade) : fade;
}

void port_daylight_tint(Level *level, long *r, long *g, long *b)
{
    int rgb[3];

    light(level, rgb);

    *r = (*r * rgb[0]) >> 12;
    *g = (*g * rgb[1]) >> 12;
    *b = (*b * rgb[2]) >> 12;
}

/* The game writes a vertex in full light first. This puts the light of the time
 * over it, as far as the Material realm shows. */
int port_daylight_vertex(Level *level, TVertex *v)
{
    int rgb[3];
    int fade = spectral(gameTrackerX.gameData.asmData.MorphTime != 1000);

    light(level, rgb);

    v->r0 = (v->r0 * between(rgb[0], FULL, fade)) >> 12;
    v->g0 = (v->g0 * between(rgb[1], FULL, fade)) >> 12;
    v->b0 = (v->b0 * between(rgb[2], FULL, fade)) >> 12;

    return 0;
}

/* The terrain's colours in the Material realm. */
static void daylight_terrain(Level *level)
{
    Terrain *terrain = level->terrain;
    TVertex *v;

    if (!(level->unitFlags & UNIT_DAYLIGHT))
    {
        return;
    }

    for (v = terrain->vertexList; v < &terrain->vertexList[terrain->numVertices]; v++)
    {
        v->r0 = (v->rgb15 & 0x1F) << 3;
        v->g0 = (v->rgb15 >> 2) & 0xF8;
        v->b0 = (v->rgb15 >> 7) & 0xF8;

        port_daylight_vertex(level, v);
    }
}

/* Sunbeams have their full colour by day and none at night. */
static void sunbeams(Level *level, int fade)
{
    static const int strength[4] = {0, FULL / 2, FULL, FULL / 2};
    Terrain *terrain = level->terrain;
    BSPTree *tree;
    BSPLeaf *leaf;
    int from, to, i, j;
    int ratio = phases(&from, &to);
    int sun = between(strength[from], strength[to], ratio);

    for (tree = terrain->BSPTreeArray; tree < &terrain->BSPTreeArray[terrain->numBSPTrees]; tree++)
    {
        if (!(tree->flags & TREE_SUNBEAM))
        {
            continue;
        }

        for (leaf = tree->startLeaves; leaf < tree->endLeaves; leaf++)
        {
            for (i = 0; i < leaf->numFaces; i++)
            {
                unsigned short corner[3] = {leaf->faceList[i].face.v0, leaf->faceList[i].face.v1, leaf->faceList[i].face.v2};

                for (j = 0; j < 3; j++)
                {
                    TVertex *v = &terrain->vertexList[corner[j]];
                    int material = v->rgb15;
                    int other = (terrain->MorphColorList != NULL) ? terrain->MorphColorList[corner[j]].morphColor15 : material;

                    v->r0 = (between((material & 0x1F) << 3, (other & 0x1F) << 3, fade) * sun) >> 12;
                    v->g0 = (between((material >> 2) & 0xF8, (other >> 2) & 0xF8, fade) * sun) >> 12;
                    v->b0 = (between((material >> 7) & 0xF8, (other >> 7) & 0xF8, fade) * sun) >> 12;
                }
            }
        }
    }
}

static void background(Level *level)
{
    int from, to;
    int ratio = phases(&from, &to);

    if (level->unitFlags & UNIT_DAYLIGHT)
    {
        level->backColorR = between(level->TODbackColor[from][0], level->TODbackColor[to][0], ratio);
        level->backColorG = between(level->TODbackColor[from][1], level->TODbackColor[to][1], ratio);
        level->backColorB = between(level->TODbackColor[from][2], level->TODbackColor[to][2], ratio);
    }
}

/* The game has just loaded the unit, in the full light of its realm. */
void port_daylight_load(StreamUnit *unit)
{
    Level *level = unit->level;
    int i;

    if (!enabled())
    {
        return;
    }

    if (level->unitFlags & UNIT_OUTDOORS)
    {
        level->unitFlags |= UNIT_DAYLIGHT;
    }

    for (i = 0; i < (int)(sizeof(open_rooms) / sizeof(open_rooms[0])); i++)
    {
        if (_stricmp(level->worldName, open_rooms[i]) == 0)
        {
            level->unitFlags |= UNIT_DAYLIGHT;
        }
    }

    /* By day the release shows the unit's own background. The table of cathy1
     * has another. */
    memcpy(level->TODbackColor[PHASE_DAY], &level->backColorR, sizeof(level->TODbackColor[PHASE_DAY]));

    background(level);
    unit->FogColor = *(long *)&level->backColorR;

    if (gameTrackerX.gameData.asmData.MorphType == 0)
    {
        daylight_terrain(level);
    }

    sunbeams(level, spectral(0));
}

/* Called each frame. The light of the loaded units changes with the clock. */
void port_daylight_update(void)
{
    static int last = -1;
    int i, j;

    /* The Spectral realm has its own light. The shift back restores the
     * Material realm's. */
    if (!enabled() || (gameTrackerX.timeOfDay == last) || (gameTrackerX.gameData.asmData.MorphType != 0) ||
        (gameTrackerX.gameData.asmData.MorphTime != 1000))
    {
        return;
    }

    last = gameTrackerX.timeOfDay;

    for (i = 0; i < 16; i++)
    {
        Level *level = StreamTracker.StreamList[i].level;

        if (StreamTracker.StreamList[i].used != 2)
        {
            continue;
        }

        background(level);
        daylight_terrain(level);
        sunbeams(level, 0);

        /* The terrain's colours replaced those of the vertex objects. A stopped
         * object has no next step to write them again. */
        for (j = 0; (level->unitFlags & UNIT_DAYLIGHT) && (j < level->numVMObjects); j++)
        {
            if (level->vmobjectList[j].flags & VMO_COLORS)
            {
                VM_ProcessVMObjectSetColor_S(level, &level->vmobjectList[j]);
            }
        }
    }
}

/* Called at each step of the plane shift, after the terrain's colours. */
void port_daylight_shift(Level *level)
{
    if (enabled() && (level->terrain->MorphDiffList != NULL))
    {
        sunbeams(level, spectral(1));
    }
}

int port_daylight_sun(void)
{
    return !enabled() || (GAMELOOP_GetTimeOfDay() == DAY);
}

/* Kain's music lost its night mix when the July prototype gave its variable
 * to another piece. In April's mix, one part of the first sequence replaces
 * another, and both are still on the disc. The music's own script opens the
 * day's part and closes the night's each time its mood changes. */
static int kainNight;

static void kain_music(int night)
{
    enum { DAY_PART = 1 << 13, NIGHT_PART = 1 << 7 };
    AadSequenceSlot *slot = aadMem->sequenceSlots[1];

    EnterCriticalSection();

    if (night && !(slot->channelMute & DAY_PART))
    {
        aadMuteChannels(slot, DAY_PART);
        aadUnMuteChannels(slot, NIGHT_PART);
        kainNight = 1;
    }
    else if (!night && kainNight && ((slot->channelMute & (DAY_PART | NIGHT_PART)) == DAY_PART))
    {
        aadUnMuteChannels(slot, DAY_PART);
        aadMuteChannels(slot, NIGHT_PART);
    }

    ExitCriticalSection();
}

/* The value of the music's extra variable (SOUND_MODIFIER_EXTRA_MUSIC). */
long port_daylight_music(Level *level)
{
    /* The music with a night mix there. "ml" and "uc" have none. */
    static const char mixes[][3] = {"al", "ct", "pl", "sk", "st", "uw", "wc"};
    const char *music = level->dynamicMusicName;
    int playing, kain, night, i;

    /* The old song plays until the new one loads. In Kain's, the variable
     * selects another piece. */
    playing = enabled() && (music != NULL) && (musicInfo.state == MUSIC_STATE_IDLE) &&
              (_strnicmp(music, musicInfo.currentMusicName, 2) == 0);
    kain = playing && (_strnicmp(music, "kn", 2) == 0);
    night = playing && (level->unitFlags & UNIT_OUTDOORS) && (GAMELOOP_GetTimeOfDay() == NIGHT);

    if (kain)
    {
        kain_music(night);
    }

    if (!kain || !night)
    {
        kainNight = 0;
    }

    for (i = 0; night && (i < (int)(sizeof(mixes) / sizeof(mixes[0]))); i++)
    {
        if (_strnicmp(music, mixes[i], 2) == 0)
        {
            return UNIT_EXTRA;
        }
    }

    return level->unitFlags & UNIT_EXTRA;
}

/* The save has no field for the time. The minute of the day goes in the bits
 * of its flags that the game does not use. It counts from noon, where the
 * clock starts. So a new game and a save without the time are at noon. */
#define SAVE_MINUTE_SHIFT   4
#define SAVE_FLAGS          0xF
#define MINUTE_MS           6000    /* 60000 / gameTrackerX.multGameTime */

void port_daylight_save(void)
{
    if (enabled())
    {
        unsigned long minute = (gameTrackerX.currentTimeOfDayTime / MINUTE_MS) % 1440;

        GlobalSave->flags = (short)((GlobalSave->flags & SAVE_FLAGS) | (minute << SAVE_MINUTE_SHIFT));
    }
}

void port_daylight_restore(void)
{
    if (enabled())
    {
        gameTrackerX.currentTimeOfDayTime = ((unsigned short)GlobalSave->flags >> SAVE_MINUTE_SHIFT) * MINUTE_MS;

        /* The first units load before the next frame. */
        GAMELOOP_CalcGameTime();
    }
}
