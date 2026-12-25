/* A forge's scene in a prototype's room, and what must be true of it after
 * fit_forge_scene. For the tests of the builders. Include it after small_room.h. */
#ifndef REWRAITHED_TEST_FORGE_SCENE_H
#define REWRAITHED_TEST_FORGE_SCENE_H

/* the UniqueIDs of the scene's objects */
typedef struct { long marker, camera, target, host; } ForgeIds;

/* event 1 gives the reaver and calls the scene, which is event -1 */
static void add_forge(Drm *d, const ForgeIds *id, int ability)
{
    static const short here[] = { IF, VARIABLE(1, 0), NUM(0), AND, GAME, ATTR(ATTR_KEYPAD), NUM(32), AND, PLAYER, ATTR(ATTR_POSITION), OBJ(0), ATTR(ATTR_POSITION), AND, ENDIF };
    const short begin[] = { DO, PLAYER, ATTR(ATTR_ENABLEABILITY), NUM((short)ability), SET, CALL(2), VARIABLE(1, 0), NUM(1), SET, DONE };
    /* the statements that the builders look for, in their order, with waits of the test's own between them */
    static const short scene[] =
    {
        DO, TIMER(3), CAMERA_TARGET(2), TIMER(4), CAMERA_PATH(1), TIMER(5), PLAYER, ATTR(ATTR_SETPOSITION), OBJ(0), ATTR(ATTR_POSITION), SET, TIMER(6), GAME, ATTR(ATTR_SCREENWIPE), 11, -1, END,
        TIMER(7), TIMER(50), TIMER(8), PLAYER, ATTR(ATTR_ANIMATE), ATTR(ATTR_HOSTINSTANCE), OBJ(3), SET, TIMER(9), PLAYER, ATTR(ATTR_ANIMATE), ATTR(ATTR_START), END, TIMER(10), TIMER(150), DONE
    };
    const long object[] = { id->marker, id->camera, id->target, id->host };
    long unit = g32(d, L_UNIT_ID), ev = add_event(d, -1);
    int i;

    for (i = 0; i < COUNT(object); i++)
    {
        event_object(d, ev, EVENT_ID_INSTANCE, 0, unit, object[i]);
    }

    add_action(d, ev, NULL, 0, scene, COUNT(scene), NULL);
    ev = add_event(d, 1);
    event_object(d, ev, EVENT_ID_INSTANCE, 0, unit, id->marker);
    event_object(d, ev, EVENT_ID_EVENT, 1, unit, 0);
    event_object(d, ev, EVENT_ID_EVENT, -1, unit, 0);
    add_action(d, ev, here, COUNT(here), begin, COUNT(begin), NULL);
}

/* what object `index` of the event names in its own room: an instance's UniqueID, or an event's number */
static long named(Drm *d, int event, int index)
{
    long ob = ptr(d, ptr(d, find_event(d, event) + E_OBJECTS) + index * 4);

    CHECK(g32(d, ob + O_UNIT) == g32(d, L_UNIT_ID));

    return (g16(d, ob) == EVENT_ID_INSTANCE) ? g32(d, ob + O_ID) : g16(d, ob + O_NUMBER);
}

static int after(const short *w, int n, const short *pattern, int length)
{
    int i = find_statement(w, n, 0, pattern, length);

    CHECK(i >= 0);

    return i;
}

#define AFTER(...)      after(w, n, (const short[]){ __VA_ARGS__ }, COUNT(((const short[]){ __VA_ARGS__ })))

static void check_forge(Drm *d, const ForgeIds *id, int ability)
{
    short w[128];
    int n, voice, gift;

    scenario = "the scene uses the room's objects";
    n = words_of(d, -1, E_ACTIONS, 0, w, COUNT(w));
    CHECK(named(d, -1, w[AFTER(PLAYER, ATTR(ATTR_SETPOSITION)) + 4]) == id->marker);
    CHECK(named(d, -1, w[AFTER(CAMERA(ATTR_SPLINE0)) + 6]) == id->camera);
    CHECK(named(d, -1, w[AFTER(CAMERA(ATTR_SPLINE1)) + 6]) == id->target);
    CHECK(named(d, -1, w[AFTER(PLAYER, ATTR(ATTR_ANIMATE), ATTR(ATTR_HOSTINSTANCE)) + 6]) == id->host);
    CHECK(ptr(d, ptr(d, find_event(d, -1) + E_CONDITIONS)) == 0);       /* event 1 has asked for all */

    scenario = "it speaks, and gives the reaver";
    voice = AFTER(VOICE(395));
    gift = AFTER(PLAYER, ATTR(ATTR_ENABLEABILITY), NUM((short)ability), SET);
    CHECK((gift > voice) && (g16(d, find_event(d, -1) + 4) == 1));

    scenario = "he presses the button on the altar, with the Soul Reaver, in the material realm, one time";
    n = words_of(d, 1, E_CONDITIONS, 0, w, COUNT(w));
    CHECK(named(d, 1, w[AFTER(PLAYER, ATTR(ATTR_POSITION)) + 4]) == id->marker);
    AFTER(GAME, ATTR(ATTR_KEYPAD), NUM(32), AND);
    AFTER(PLAYER, ATTR(ATTR_ABILITY), NUM(3), AND);
    AFTER(PLAYER, ATTR(ATTR_MATERIAL), NUM(1), AND);
    CHECK(named(d, 1, w[AFTER(VARIABLE(ANY, 0), NUM(0), AND) + 1]) == 1);

    scenario = "that starts the scene, and gives nothing by itself";
    n = words_of(d, 1, E_ACTIONS, 0, w, COUNT(w));
    CHECK((named(d, 1, w[AFTER(CALL(ANY)) + 1]) == -1) && (named(d, 1, w[AFTER(VARIABLE(ANY, 0), NUM(1), SET) + 1]) == 1));
    CHECK((n == 17) && (g16(d, find_event(d, 1) + 4) == 1));      /* the two, and one action */
}

#endif
