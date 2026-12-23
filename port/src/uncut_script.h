/*
 * -uncut: the script, intro, path and sound helpers of the level builders
 * that run at start-up (uncut_script.c).
 */
#ifndef REWRAITHED_UNCUT_SCRIPT_H
#define REWRAITHED_UNCUT_SCRIPT_H

#include "Game/EXTRA.h"      /* ATTR_*, EVENT_ID_* */

#include "uncut_forges.h"   /* Drm */

/* Level and Event fields */
#define L_SOUNDS        0xE8    /* the count of SFXMkr, then the list */
#define L_UNIT_ID       0xF8
#define E_OBJECTS       0x10
#define E_CONDITIONS    0x14
#define E_ACTIONS       0x18

/* --- script words (EVENT_ParseOpcode) --- */

#define OBJ(o)          1, (o)
#define ATTR(a)         2, (a)
#define END             5
#define SET             3, END
#define AND             4, END
#define IF              6, END
#define ENDIF           7
#define DO              8, END
#define DONE            9
#define NUM(n)          12, (n)
#define PLUS            13
#define GAME            28
#define PLAYER          29
#define ANY             -1      /* in a pattern: one word of any value */

#define TIMER(n)            GAME, ATTR(ATTR_TIMER), (n), END
#define CAMERA(a)           GAME, ATTR(ATTR_CAMERA), ATTR(a)
#define CAMERA_PATH(o)      CAMERA(ATTR_SMOOTH), NUM(0), SET, CAMERA(ATTR_SPLINE0), OBJ(o), SET
#define CAMERA_TARGET(o)    CAMERA(ATTR_SPLINE1), OBJ(o), SET
#define CAMERA_START        CAMERA(ATTR_MODE), NUM(5), SET
#define CAMERA_ON_RAZIEL(o) CAMERA_PATH(o), CAMERA(ATTR_SETFOCUS), PLAYER, SET, CAMERA_START
#define SOUND(o, n, a)      OBJ(o), ATTR(ATTR_SOUND), (n), ATTR(a)
#define RAZIEL(a)           PLAYER, ATTR(ATTR_ANIMATE), ATTR(a)
#define EFFECT(o, n)        OBJ(o), ATTR(ATTR_STARTEFFECT), NUM(n), SET
#define VARIABLE(o, v)      OBJ(o), ATTR(ATTR_VARIABLE), (v)
#define VOICE(n)            GAME, ATTR(ATTR_VOICEPLAY), NUM(n), SET
#define CALL(o)             OBJ(o), ATTR(ATTR_CALL), END
#define COUNT(w)            ((int)(sizeof(w) / sizeof((w)[0])))

/* a point of a path: the frames to the next point, and the place from the path's base */
typedef struct
{
    short frames;
    short at[3];
} PathKey;

#define STILL(x, y, z)  { { 1, { x, y, z } }, { 0, { x, y, z } } }

/* a unit's sounds: the .snf (the sfx IDs) and the .smf (their waves) */
typedef struct
{
    unsigned char *snf, *smf;
    long snfSize, smfSize;
} Bank;

/* the word after the statement at `i`, or -1 for no statement */
int statement_end(const short *w, int n, int i);

/* the first statement at or after `from` that starts with `pattern`, or -1 */
int find_statement(const short *w, int n, int from, const short *pattern, int length);

/* the words of a ScriptPCode: malloc'd, or NULL */
short *script_words(Drm *d, long code, int *n);

/* the event `number`, or 0 */
long find_event(Drm *d, int number);

/* a new event with no objects and no actions */
long add_event(Drm *d, int number);

/* The index of an object in the event's list. A missing object joins the
 * list. An instance is known by its UniqueID, the others by their number. */
int event_object(Drm *d, long ev, int type, int number, long unit, long id);

/* One more action for the event, with its condition (NULL for none).
 * `index` is as in copy_words. */
void add_action(Drm *d, long ev, const short *condition, int conditionWords, const short *action,
                int actionWords, const int *index);

/* `n` words of `w` to `out`, where object `k` becomes object `index[k]`
 * (NULL: each object keeps its number) */
void copy_words(short *out, const short *w, int n, const int *index);

/* the intro with the UniqueID `id`, or 0 */
long intro_of(Drm *d, long id);

/* the intro `name` with number `num`, or 0 */
long find_intro(Drm *d, const char *name, int num);

/* a new intro of `name` at `at` */
void put_intro(Drm *d, long it, const char *name, int num, long id, const short at[3]);

/* A new intro of `name` with a path of `count` keys from `base`: a
 * MultiSpline with a positional Spline of SplineKeys. A key's tangents are
 * those of a Catmull-Rom curve, each for one segment (_SplineS2Pos). */
void put_path(Drm *d, long it, const char *name, int num, long id, const short base[3], const PathKey *key, int count);

/* 1 if the bank has sfx `id` */
int bank_has(const Bank *bank, int id);

/* An empty bank for add_sounds: the two headers of `from`, with no sfx. 1, or 0. */
int bank_seed(Bank *to, const Bank *from);

/* the UniqueID of the sound marker of nighta4's reward scene, or 0 */
long reward_marker(Drm *dumah);

/* The sound marker `marker` of the unit `donor` joins `d` at `at` with the
 * UniqueID `id`, and its sfx join `bank`: 1, or 0. */
int add_sounds(Drm *d, long id, const short at[3], Drm *donor, long marker, Bank *bank, const Bank *donorBank);

#endif
