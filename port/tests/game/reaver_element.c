/* How Raziel wins and loses the element of his Reaver. The page "Cut Content", a source in a room and a forge give it. A wound,
 * the spectral realm and water take it. His code is the game's (RAZIEL.c with SENSES.c, HEALTH.c and RAZLIB.c), the page is
 * uncut_content.c. */
#include "../common/check.h"
#include "uncut_reaver.h"
#ifdef VERSION_RETAIL
#include "Game/RAZIEL/RAZIEL.c"
#else
#include "Game/RAZIEL/RAZIEL-JLY14.c"
#endif

enum { SPECTRAL_BLADE = 1, MATERIAL_BLADE = 2, SUNLIGHT = 3, WATER = 4, STONE = 5, FIRE = 6, SPIRIT = 7, SOUND_ELEMENT = 8 };

GameTracker gameTrackerX;
STracker StreamTracker;
DebugMenuLine standardMenu[] = { { DEBUG_LINE_TYPE_ENDLIST }, { DEBUG_LINE_TYPE_ENDLIST } };
unsigned long debugRazielFlags1, debugRazielFlags2, debugRazielFlags3;

void port_cut_content_frame(void);
extern DebugMenuLine port_cutContentMenu[];

static Object source_object;
static Instance raziel, reaver, source = { .object = &source_object };
static RazielData tune = { .healthInvinciblePostHit = 1 };
static PhysObInteractProperties interact;
static Level level;
static MATRIX pose[42];
static int uncut, shown;                /* the Reaver's own number (REAVER.c) */

int port_has_flag(const char *name)
{
    return uncut && (strcmp(name, "-uncut") == 0);
}

uintptr_t INSTANCE_Query(Instance *instance, int query)
{
    if (instance == &source)
    {
        return (query == queryPhysicalInteractProperties) ? (uintptr_t)&interact : (query == queryWhatAmI) ? 0x20 :
            (query == queryPhysicalAbility) ? 0x80 : 0;
    }

    return ((instance == &raziel) && (query == queryRazielAbilities)) ? (uintptr_t)Raziel.Abilities :
        ((instance == &reaver) && (query == queryReaverStatus)) ? 1 : 0;
}

void INSTANCE_Post(Instance *instance, int message, intptr_t data)
{
    if ((instance == &reaver) && (message == 0x800103))
    {
        shown = data;
    }
}

Level *STREAM_GetLevelWithID(long id)
{
    (void)id;

    return &level;
}

void GAMEPAD_Shock0(int speed, int time)
{
    (void)speed;
    (void)time;
}

void ENMYPLAN_InitEnemyPlanPool(void *pool)
{
    (void)pool;
}

/* The page and Raziel's code, as in a frame of play */
static void frames(int n)
{
    while (n-- > 0)
    {
        if (uncut)
        {
            port_cut_content_frame();
        }

        ProcessSpecialAbilities(&raziel);
    }
}

static long *page(void)
{
    int i;

    for (i = 0; strcmp(port_cutContentMenu[i].text, "Sunlight Reaver") != 0; i++)
    {
    }

    return port_cutContentMenu[i].var_address;
}

static int holds(int number)
{
    return ((int)Raziel.currentSoulReaver == number) && (shown == number) && (debugRazielFlags2 == 1UL << (number + 9));
}

/* The mark on the page: the element that he holds. It has no line for Fire. */
static int marked(int number)
{
    return (*page() & ~(1 << FIRE)) == ((number == 0) ? 0 : 1 << number);
}

static void enter_realm(int plane)
{
    Raziel.CurrentPlane = plane;
    gameTrackerX.gameData.asmData.MorphType = plane - 1;
    Raziel.HitPoints = GetMaxHealth();
    CHECK(razReaverOn() == 1);                          /* ProcessHealth, at full health */
}

static void start(const char *name, int number)
{
    scenario = name;
    *page() = 0;
    gameTrackerX = (GameTracker){ .playerInstance = &raziel, .timeMult = 4096 };
    raziel = (Instance){ .matrix = pose, .LinkChild = &reaver };
    level = (Level){ .waterZLevel = -32767 };
    memset(&Raziel, 0, sizeof(Raziel));
    Raziel.State.CharacterInstance = &raziel;
    PlayerData = &tune;
    gameTracker = &gameTrackerX;
    ControlFlag = 0;
    Raziel.soulReaver = &reaver;
    Raziel.Abilities = 0xC09;
    Raziel.HealthScale = 1;
    Raziel.Senses.heldClass = 0x1000;
    Raziel.currentSoulReaver = shown = MATERIAL_BLADE;
    debugRazielFlags1 = Raziel.Abilities;
    debugRazielFlags2 = 0x800;
    enter_realm(1);
    frames(10);
    CHECK(holds(MATERIAL_BLADE));

    if (number == FIRE)
    {
        razReaverImbue(FIRE);
    }
    else if (number != MATERIAL_BLADE)
    {
        *page() |= 1 << number;
    }

    frames(10);
    CHECK(holds(number));
    CHECK(!uncut || marked((number >= SUNLIGHT) ? number : 0) || (number == FIRE));
}

static void check_wound(int number)
{
    start("a wound brings the Material blade", number);
    LoseHealth(4096);
    frames(10);
    CHECK(holds(MATERIAL_BLADE) && marked(0));
    enter_realm(1);
    frames(10);
    CHECK(holds(MATERIAL_BLADE));

    if (number != FIRE)
    {
        *page() |= 1 << number;                         /* the page gives it again */
        frames(10);
        CHECK(holds(number) && marked(number));
    }
}

static void check_realm(int number)
{
    start("the way back from the spectral realm brings the Material blade", number);
    enter_realm(2);
    frames(10);
    CHECK(holds(SPECTRAL_BLADE) && marked(0));

    if (uncut)
    {
        *page() |= 1 << STONE;                          /* no element there */
        frames(10);
        CHECK(holds(SPECTRAL_BLADE) && marked(0));
    }

    enter_realm(1);
    frames(10);
    CHECK(holds(MATERIAL_BLADE) && marked(0));
}

static void check_water(int number)
{
    start("only Fire goes out in water", number);
    level.waterZLevel = 100;
    frames(10);
    CHECK(holds((number == FIRE) ? MATERIAL_BLADE : number));
}

/* Raziel holds the Reaver to a source: the alarm of his clip */
static void check_source(int number, int expected)
{
    start("a source", MATERIAL_BLADE);
    interact = (PhysObInteractProperties){ .conditions = 1 << number, .action = number };
    Raziel.Senses.EngagedMask = 0x10;
    Raziel.State.SectionList[0].Data2 = (intptr_t)&source;
    EnMessageQueueData(&Raziel.State.SectionList[0].Event, 0x8000004, 0);
    StateHandlerBreakOff(&Raziel.State, 0, 0);
    frames(10);
    CHECK(holds(expected));
    CHECK(!uncut || marked((expected >= SUNLIGHT) ? expected : 0) || (expected == FIRE));
}

/* The place of a source from Raziel, in front of him with y below 0 (UpdateEngagementList) */
static int in_reach(int x, int y, int z)
{
    evCollideInstanceStatsData stats = { .instance = &source, .xyDistance = MATH3D_LengthXY(x, y), .zDelta = z, .relativePosition = { x, y, z } };

    Raziel.Senses.EngagedList = EngagedList;
    Raziel.Senses.EngagedMask = 0;
    UpdateEngagementList(&stats, &Raziel);

    return Raziel.Senses.EngagedMask == 0x10;
}

/* The disc's two sources are 159 (tower1) and 609 (skinnr1) above the floor. Their numbers are small, and Fire's are larger. */
static void check_reach(int number, int wider)
{
    PhysObInteractProperties before;

    start("the reach of a source", MATERIAL_BLADE);
    Raziel.Abilities |= 1 << (number + 9);
    interact = (PhysObInteractProperties){ .conditions = 1 << number, .action = number, .engageXYDistance = 320, .engageZMinDelta = -128,
        .engageZMaxDelta = 128, .engageYCone = 60, .engageZCone = 60 };
    before = interact;
    CHECK(in_reach(0, -300, 100));
    CHECK((in_reach(0, -300, 159) == wider) && (in_reach(0, -300, 609) == wider) && (in_reach(0, -300, -609) == wider));
    CHECK((in_reach(0, -480, 100) == wider) && (in_reach(300, 0, 100) == wider));       /* farther, and at his side */
    CHECK(!in_reach(0, -300, 700) && !in_reach(0, -300, -700) && !in_reach(0, -560, 100) && !in_reach(40, 300, 100));
    Raziel.Abilities &= ~(1 << (number + 9));
    CHECK(!in_reach(0, -300, 100));                     /* without the ability */

    /* what a monster in the zone reads (MONSENSE_SenseInstance) */
    CHECK(memcmp(&interact, &before, sizeof(before)) == 0);
}

static void check_lifts(void)
{
    start("another pick, and none", SUNLIGHT);
    *page() |= 1 << SPIRIT;
    frames(10);
    CHECK(holds(SPIRIT) && marked(SPIRIT));
    *page() = 0;
    frames(10);
    CHECK(holds(MATERIAL_BLADE) && marked(0));
}

static void check_forge(void)
{
    start("a forge's gift is lost as the others", MATERIAL_BLADE);
    Raziel.Abilities |= 1 << (WATER + 9);
    frames(10);
    CHECK(holds(WATER) && marked(WATER));
    LoseHealth(4096);
    frames(10);
    CHECK(holds(MATERIAL_BLADE) && marked(0));

    /* a loaded game that has it, in the spectral realm */
    start("a loaded game", MATERIAL_BLADE);
    enter_realm(2);
    Raziel.Abilities |= 1 << (WATER + 9);
    frames(10);
    CHECK(holds(SPECTRAL_BLADE));
    enter_realm(1);
    frames(10);
    CHECK(holds(WATER) && marked(WATER));
}

static void *next_state;

void __wrap_StateSwitchStateData(CharacterState *state, int section, void (*process)(), intptr_t data)
{
    CHECK((state == &Raziel.State) && (section == 1) && (data == 0));
    next_state = process;
}

/* Triangle while he looks around, with an enemy in reach of a grab: a bolt, but only with the force */
static void check_aim(int ability, int throws)
{
    CharacterState *state = &Raziel.State;
    static long pad[8];

    start("Triangle while he aims", MATERIAL_BLADE);
    PadData = pad;
    Raziel.Abilities |= ability;
    Raziel.Senses.EngagedMask = 0x100;
    Raziel.Senses.EngagedList = EngagedList;
    EngagedList[8].instance = &source;
    next_state = NULL;
    EnMessageQueueData(&state->SectionList[1].Event, 0x80000020, 0);
    StateHandlerLookAround(state, 1, 0);
    CHECK(next_state == (throws ? StateHandlerThrow2 : NULL));
}

int main(void)
{
    static const int elements[] = { SUNLIGHT, WATER, STONE, SPIRIT, SOUND_ELEMENT, FIRE };
    int i;

    for (i = 0; i < COUNT(elements); i++)
    {
        check_source(elements[i], (elements[i] == FIRE) ? FIRE : MATERIAL_BLADE);
        check_reach(elements[i], 0);
    }

    check_wound(FIRE);
    check_realm(FIRE);
    check_water(FIRE);
    uncut = 1;

    for (i = 0; i < COUNT(elements); i++)
    {
        check_wound(elements[i]);
        check_realm(elements[i]);
        check_water(elements[i]);
        check_source(elements[i], elements[i]);
        check_reach(elements[i], elements[i] != FIRE);
    }

    check_aim(0, 0);
    check_aim(0x4, 1);
    check_lifts();
    check_forge();

    puts("PASS reaver element");

    return 0;
}
