/* What Triangle does with each thing in Raziel's hand (StateHandlerDecodeHold). The tables come from the original executables
 * of the release and of July 14, which agree. With -uncut the Reaver follows the April 14, 1999 prototype's, and Raziel never
 * asks for the execution. */
#include "../common/check.h"
#include "Game/CAMERA.h"
#include "Game/FX.h"
#include "Game/GAMELOOP.h"
#include "Game/INSTANCE.h"
#include "Game/PHYSICS.h"
#include "Game/PSX/MAIN.h"
#include "Game/RAZCNTRL.h"
#include "Game/REAVER.h"
#include "Game/SOUND.h"
#include "Game/STATE.h"
#include "Game/STREAM.h"
#include "Game/G2/ANMG2ILF.h"
#include "Game/RAZIEL/CONTROL.h"
#include "Game/RAZIEL/HEALTH.h"
#include "Game/RAZIEL/RAZIEL.h"
#include "Game/RAZIEL/RAZLIB.h"
#include "Game/RAZIEL/STEERING.h"
#include "Game/RAZIEL/SWIM.h"

#include <string.h>

/* RAZIEL.c includes ATTACK.c, which uses these of its names. */
static Player Raziel;
static RazielData *PlayerData;
static long *PadData;
static int PhysicsMode;
static GameTracker *gameTracker;
int ControlFlag;
#ifdef VERSION_RETAIL
#include "Game/RAZIEL/ATTACK.c"
#else
#include "Game/RAZIEL/ATTACK-JLY14.c"
#endif

GameTracker gameTrackerX;

enum { MATERIAL = 1, SPECTRAL = 2, FORCE = 0x4, WEAPON_REACH = 0x200, GRAB_REACH = 0x100 };

static Instance raziel, reaver, item, enemy;
static EngagedInstance engaged[15];
static int uncut;

static const struct
{
    const char *name;
    unsigned long class;
    Instance *held;
    int ability, mode;
} hand[] =
{
    { "nothing", 0, NULL, 0, 0 }, { "the Reaver", 0x1000, &reaver, 0, 0 }, { "a spear", 1, &item, 0, 0 },
    { "a torch that is out", 1, &item, 0x20, 0 }, { "a burning torch", 1, &item, 0x20, 0x10000 },
    { "an object of class 3", 3, &item, 0, 0 }, { "an object of class 8", 8, &item, 0, 0 }
}, *held = hand;

static const struct
{
    int what;
    unsigned long hit_state;
} enemies[] =
{
    { 8, 0 }, { 2, 0 }, { 2, 0xB0000000 }, { 2, 0x12000000 }        /* human, fresh, stunned, petrified */
}, *foe = enemies;

int port_has_flag(const char *name)
{
    return uncut && (strcmp(name, "-uncut") == 0);
}

Instance *razGetHeldWeapon(void)
{
    return held->held;
}

uintptr_t INSTANCE_Query(Instance *instance, int query)
{
    if (instance == &item)
    {
        CHECK((query == queryPhysicalAbility) || (query == queryPhysicalMode));

        return (query == queryPhysicalAbility) ? held->ability : held->mode;
    }

    CHECK((instance == &enemy) && ((query == queryWhatAmI) || (query == queryHitState)));

    return (query == queryWhatAmI) ? (unsigned long)foe->what : foe->hit_state;
}

/* a letter for each answer, a capital when its data is not 0 */
static char triangle(void)
{
    static const struct { unsigned long message; char letter; } answers[] =
    {
        { 0x80000000, 'a' }, { 0x1000023, 'x' }, { 0x100000A, 'i' }, { 0x1000018, 'b' }, { 0x1000002, 'g' }
    };
    int message = 0, data = 9, i;

    if (StateHandlerDecodeHold(&message, &data) == 0)
    {
        return '.';
    }

    if ((message == 0x800010) || (message == 0x80000))
    {
        return (message == 0x800010) ? 't' : 'f';
    }

    for (i = 0; (i < COUNT(answers)) && (answers[i].message != (unsigned long)message); i++)
    {
    }

    CHECK((i < COUNT(answers)) && ((data == 0) || (data == 1)));

    return answers[i].letter - ((data != 0) ? 'a' - 'A' : 0);
}

/* The answers of one row: nothing in reach, then human, fresh, stunned and petrified in weapon reach, in grab reach, and in both. */
static void check_row(int plane, int abilities, const char *expected)
{
    static const int reach[] = { WEAPON_REACH, GRAB_REACH, WEAPON_REACH | GRAB_REACH };
    char row[2 + 3 * COUNT(enemies)];
    int i, k, n = 0;

    Raziel.CurrentPlane = plane;
    Raziel.Abilities = abilities;
    Raziel.Senses.heldClass = held->class;
    Raziel.Senses.EngagedMask = 0;
    row[n++] = triangle();

    for (i = 0; i < COUNT(reach); i++)
    {
        for (k = 0; k < COUNT(enemies); k++)
        {
            Raziel.Senses.EngagedMask = reach[i];
            foe = &enemies[k];
            row[n++] = triangle();
        }
    }

    row[n] = 0;

    if (strcmp(row, expected) != 0)
    {
        fprintf(stderr, "%s, realm %d, abilities %x: %s, not %s\n", held->name, plane, abilities, row, expected);
    }

    CHECK(strcmp(row, expected) == 0);
}

static void check_hands(const char *reaver_only, const char *reaver_and_force)
{
    /* material without and with the force */
    const char *material[COUNT(hand)][2] =
    {
        { ".A...ggGgAgGg", "fAfffggGgAgGg" }, { reaver_only, reaver_and_force }, { "tAiI.ttttAiI.", "tAiI.ttttAiI." },
        { "tAbb.ttttAbb.", "tAbb.ttttAbb." }, { "tAbB.ttttAbB.", "tAbB.ttttAbB." }, { "t.AAAtttt.AAA", "t.AAAtttt.AAA" },
        { "tAtttttttAttt", "tAtttttttAttt" }
    };
    int i;

    for (i = 0; i < COUNT(hand); i++)
    {
        held = &hand[i];
        check_row(MATERIAL, 0, material[i][0]);
        check_row(MATERIAL, FORCE, material[i][1]);
        check_row(SPECTRAL, 0, ".AAAA....AAAA");
        check_row(SPECTRAL, FORCE, (held->held == &reaver) ? "tAAAAttttAAAA" : ".AAAA....AAAA");
    }
}

int main(void)
{
    gameTrackerX.playerInstance = &raziel;
    Raziel.soulReaver = &reaver;
    Raziel.Senses.EngagedList = engaged;
    engaged[8].instance = engaged[9].instance = &enemy;

    scenario = "Triangle";
    check_hands(".XxXX....XxXX", "tXxXXttttXxXX");
    uncut = 1;
    scenario = "Triangle with -uncut";
    check_hands(".....ggGgggGg", "tttttggGgggGg");

    puts("PASS reaver hold");

    return 0;
}
