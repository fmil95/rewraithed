/* Raziel's health while he is out of his body (uncut_possession_bolt.c), with
 * the game's HEALTH.c, which RAZIEL.c includes in the same way. */
#include "common.h"
#include "Game/CAMERA.h"
#include "Game/FX.h"
#include "Game/GAMELOOP.h"
#include "Game/GAMEPAD.h"
#include "Game/INSTANCE.h"
#include "Game/RAZIEL/RAZIEL.h"
#include "Game/RAZIEL/RAZLIB.h"
#include "Game/STATE.h"
#include "uncut_possession.h"
#include "../common/check.h"

#include <string.h>

GameTracker gameTrackerX;
GameTracker *gameTracker = &gameTrackerX;
Camera theCamera;
static int ControlFlag;
static ThrowItem force;
static ThrowItem *throws[6] = { [4] = &force };
static RazielData tune = { .throwList = throws, .healthMaterialRate = -30, .healthSpectralRate = 60, .healthInvinciblePostHit = 2 };
static RazielData *PlayerData = &tune;
static Player Raziel;

#include "Game/RAZIEL/HEALTH.c"

enum { MATERIAL = 1, SPECTRAL = 2, FULL = 200000, LOW = 60000 };

static Instance body;
static int away;
static int uncut = 1;

/* a second, with a blow in the middle of it */
static int second(int plane, int rate)
{
    int i;

    Raziel.CurrentPlane = plane;
    Raziel.HitPoints = (plane == MATERIAL) ? FULL - 20000 : LOW;
    gameTrackerX.timeMult = rate;

    for (i = 0; i < 30 * 4096; i += rate)
    {
        ProcessHealth(&body);

        if (i == 16 * 4096)
        {
            LoseHealth(4096);
            DrainHealth(40960);     /* as a monster's embrace, or a script */
        }
    }

    return Raziel.HitPoints - ((plane == MATERIAL) ? FULL - 20000 : LOW);
}

int main(void)
{
    static const int rates[] = { 2048, 4096, 8192 };     /* GameTracker.timeMult, up to the longest frame */
    int i, k, own;

    Raziel.HealthScale = 1;
    Raziel.playerEventHistory = 0x1000;
    Raziel.State.SectionList[0].Process = StateHandlerIdle;

    for (i = 0; i < COUNT(rates); i++)
    {
        away = 0;
        Raziel.invincibleTimer = 0;
        scenario = "in his body a blow and the realm take health";
        CHECK(second(MATERIAL, rates[i]) < -20000);

        away = 1;
        scenario = "out of it nothing does";
        CHECK(second(MATERIAL, rates[i]) == 0);
        scenario = "the realm changes meanwhile, which has another health";
        CHECK(second(SPECTRAL, rates[i]) == 0);

        away = 0;
        scenario = "a wound between two possessions stays";
        Raziel.HitPoints = 40000;
        ProcessHealth(&body);
        away = 1;
        ProcessHealth(&body);
        CHECK(Raziel.HitPoints < 42000);

        away = 0;
        scenario = "back in his body he is hurt again";
        gameTrackerX.timeMult = rates[i];

        for (k = 0; k < 6; k++)
        {
            ProcessHealth(&body);
        }

        CHECK(Raziel.invincibleTimer == 0);
        CHECK(second(MATERIAL, rates[i]) < -20000);

        scenario = "without -uncut the game's own numbers";
        Raziel.invincibleTimer = 0;
        own = second(MATERIAL, rates[i]);
        uncut = 0;
        away = 1;
        Raziel.invincibleTimer = 0;
        CHECK((own < -20000) && (second(MATERIAL, rates[i]) == own));
        uncut = 1;
    }

    puts("PASS possession health");

    return 0;
}

/* --- the rest of the game --- */

int port_uncut_raziel_away(void) { return away; }
int port_has_flag(const char *name) { return uncut && (strcmp(name, "-uncut") == 0); }
Instance *port_uncut_living_monster(long id) { (void)id; return NULL; }
void port_uncut_possess(Instance *monster) { (void)monster; CHECK(!"called"); }
Instance *port_uncut_aimed_monster(void) { return NULL; }
void StateHandlerIdle(CharacterState *In, int CurrentSection, intptr_t Data) { (void)In; (void)CurrentSection; (void)Data; CHECK(!"called"); }
void StateHandlerLookAround(CharacterState *In, int CurrentSection, intptr_t Data) { (void)In; (void)CurrentSection; (void)Data; CHECK(!"called"); }
void StateInitIdle(CharacterState *In, int CurrentSection, intptr_t Ptr) { (void)In; (void)CurrentSection; (void)Ptr; }
void StateHandlerThrow2(CharacterState *In, int CurrentSection, intptr_t Data) { (void)In; (void)CurrentSection; (void)Data; CHECK(!"called"); }
int G2EmulationQueryAnimation(CharacterState *In, int CurrentSection) { (void)In; (void)CurrentSection; return 0; }
void G2EmulationSwitchAnimationCharacter(CharacterState *In, int NewAnim, int NewFrame, int Frames, int Mode) { (void)In; (void)NewAnim; (void)NewFrame; (void)Frames; (void)Mode; }
int razReaverOn(void) { return 0; }
int razReaverOff(void) { return 0; }
void GAMEPAD_Shock0(int motor0_speed, int motor0_time) { (void)motor0_speed; (void)motor0_time; }
void FX_Health_Spiral(int number, int current_health, int max_health) { (void)number; (void)current_health; (void)max_health; }
