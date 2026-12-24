/* The altar's gift: the pickup that teaches the Spirit Glyph (UpdateEngagementList
 * in SENSES.c), and Raziel's saved abilities (RAZIEL.c). */
#include "uncut_spirit.h"
#include "../common/check.h"
#include "Game/DEBUG.h"
#include "Game/GAMELOOP.h"
#include "Game/INSTANCE.h"
#include "Game/PHYSOBS.h"
#include "Game/RAZIEL/RAZIEL.h"
#include "Game/SAVEINFO.h"
#include "Game/STATE.h"

#include <string.h>

enum { SPIRIT_BIT = 1 << 25, OTHER_GLYPHS = 0x1FC0000, FIRST_GLYPH = 1 << 18 };

GameTracker gameTrackerX;
unsigned long debugRazielFlags1, debugRazielFlags2, debugRazielFlags3;

void UpdateEngagementList(evCollideInstanceStatsData *Ptr, Player *player);

static int uncut;
static Object raziel_object = { .numAnims = 231 };
static MATRIX pose[19];
static Instance raziel = { .object = &raziel_object, .matrix = pose };
static PhysObCollectibleProperties thing;
static Object thing_object;
static Instance thing_instance = { .object = &thing_object };
static int taken;

int port_has_flag(const char *name)
{
    return uncut && (strcmp(name, "-uncut") == 0);
}

uintptr_t INSTANCE_Query(Instance *instance, int query)
{
    if (instance == &raziel)
    {
        return RazielQuery(instance, query);
    }

    return (query == queryWhatAmI) ? 0x20 : (query == queryPhysicalCollectibleData) ? (uintptr_t)&thing : (query == queryIDMatrix) ? (uintptr_t)&pose[0] : 0;
}

void INSTANCE_Post(Instance *instance, int message, intptr_t data)
{
    CHECK((instance == &thing_instance) && (message == 0x800026) && (data == 0));
    taken++;
}

void HUD_Setup_Chit_Count(int chits)
{
    (void)chits;
}

long MATH3D_DistanceBetweenPositions(Position *a, Position *b)
{
    (void)a;
    (void)b;

    return 0;
}

static void take(const char *name, int value)
{
    evCollideInstanceStatsData near = { .instance = &thing_instance };
    Player player = { 0 };

    thing_object.name = (char *)name;
    thing = (PhysObCollectibleProperties){ .collectClass = 3, .collectValue = value, .distance = 100 };
    taken = 0;
    UpdateEngagementList(&near, &player);
    CHECK(taken == 1);
}

static unsigned long knows(void)
{
    return RazielQuery(&raziel, queryRazielAbilities);
}

int main(void)
{
    /* The pickup of February has the number of the first glyph. */
    scenario = "without -uncut a pickup gives what its number says";
    gameTrackerX.playerInstance = &raziel;
    take("ispirit_", 2);
    CHECK(knows() == FIRST_GLYPH);

    scenario = "the altar's pickup gives the Spirit Glyph alone";
    RazielPost(&raziel, 0x100007, SetControlSaveDataData(sizeof(PlayerSaveData), &(PlayerSaveData){ 0 }));
    uncut = 1;
    take("ispirit_", 2);
    CHECK(knows() == SPIRIT_BIT);
    CHECK(debugRazielFlags1 == SPIRIT_BIT);     /* the game copies it to the abilities in each frame */

    scenario = "the other glyphs' pickups keep their own";
    take("iforce__", 2);
    CHECK(knows() == (SPIRIT_BIT | FIRST_GLYPH));

    scenario = "a save keeps it";
    {
        evControlSaveDataData *saved = (evControlSaveDataData *)RazielQuery(&raziel, querySaveData);

        RazielPost(&raziel, 0x100007, SetControlSaveDataData(sizeof(PlayerSaveData), &(PlayerSaveData){ .abilities = OTHER_GLYPHS }));
        CHECK(port_uncut_spirit_ability() == 0);        /* a save with the seven glyphs, from before the altar */
        RazielPost(&raziel, 0x100007, (uintptr_t)saved);
        CHECK((knows() == (SPIRIT_BIT | FIRST_GLYPH)) && (port_uncut_spirit_ability() == SPIRIT_BIT));
    }

    puts("PASS spirit pickup");

    return 0;
}
