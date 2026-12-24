/*
 * -uncut: the Undercity in the Human Citadel again. The retail disc has a
 * later city9, whose trench leads to other rooms. This file puts the April
 * prototype's city9 in its place. It writes into copies of the rooms:
 *
 *  - Its cellar (city10) and cistern (city11) are on the disc, but no room
 *    leads there. The cellar's doorways are not in their places. They go back
 *    to where the two rooms beside it have them.
 *  - Its arch without a signal gets one. The Undercity's last room (undrct25)
 *    leads there. That room and the one before it (undrct24) give the camera
 *    back at the doorways where nothing else does.
 *  - Its two scenes have the numbers that the disc gives their voices and
 *    animations.
 *  - It also has the disc's enemies, villagers, soul and flags.
 *  - The rooms next to it get its textures, and it gets theirs (uncut_link.c).
 *  - The February prototype's pipe (city12 and city16) leads from the cistern
 *    to the Undercity's first room (undrct1). The later builds walled up its
 *    mouth there, so the wall is opened. The pipe has undrct1's stones, and
 *    its light goes from the cistern's to undrct1's. February's was dark iron.
 *    Its doorways set the camera as those of retail's flooded pipe (tower4) do.
 *  - The game draws only the rooms next to Raziel's, and a room only inside its
 *    doorway. So the pipe's two ends are also in the rooms that show them: the
 *    elbow in the cistern, and the stretch behind the mouth in undrct1. The
 *    doorway between the pipe and undrct1 is behind that mouth.
 *  - Raziel can leave undrct15 for undrct1, high over the water. That is the way
 *    down to undrct12 and its lever.
 *  - The Undercity's own rooms get their repairs in uncut_undercity_rooms.c.
 *
 * Called from uncut_routes.c.
 */
#include <stdlib.h>
#include <string.h>

#include "uncut_routes.h"
#include "uncut_script.h"

#define FIRST_ID        6540    /* UniqueIDs (lost_levels.c, NEW_UNIQUE_ID): 6540 to 6588 */
#define ARCH            23      /* undrct25's doorway 22 leads to it */
#define PIPE_DOORWAY    90      /* undrct1's, in the pipe. city16's doorway 2 leads to it */
#define PIPE_EVENT      90      /* no room has an event with this number */
#define L_FOG           0x44    /* Level.fogFar: far and near of the two realms and of the water */
#define L_OBJECTS       0x8C    /* Level.objectNameList */
#define L_HOLD_FOG      0xA4    /* Level.holdFogFar, and near */

/* --- the scenes --- */

/* April's numbers and the disc's */
typedef struct
{
    short april, disc;
} Number;

static const Number voices[] = { { 299, 381 }, { 321, 417 } };

/* The worshippers' (wrshp). April's 3 is a faster form of the disc's 17, in
 * which they stand. The scene's 4 and 7 are jumps in April's own list too. For
 * these they stand, or speak with the gesture that goes with 11. */
static const Number poses[] = { { 3, 17 }, { 4, 17 }, { 7, 13 }, { 11, 11 } };

static int renumber(short *w, const Number *number, int numbers)
{
    int i;

    for (i = 0; i < numbers; i++)
    {
        if (*w == number[i].april)
        {
            *w = number[i].disc;
            return 1;
        }
    }

    return 0;
}

/* A script with the disc's numbers: the voices that it plays, or -1. Raziel's
 * own animations go. Their host is not in April's room, and the game waits
 * for it forever (EVENT_DoAnimateAction). */
static int fit_script(Drm *d, long code)
{
    static const short voice[] = { GAME, ATTR(ATTR_VOICEPLAY), NUM(ANY) };
    static const short pose[] = { 1, ANY, ATTR(ATTR_ANIMATE), ATTR(ATTR_ANIMATION), NUM(ANY) };
    static const short raziel[] = { PLAYER, ATTR(ATTR_ANIMATE) };
    int n = 0, to = 0, played = 0, i, end, known = 1;
    short *w = script_words(d, code, &n);

    for (i = 0; known && (w != NULL) && (i < n); i = end)
    {
        end = statement_end(w, n, i);

        if (find_statement(w, end, i, raziel, COUNT(raziel)) == i)
        {
            continue;
        }

        if (find_statement(w, end, i, voice, COUNT(voice)) == i)
        {
            known = renumber(&w[i + COUNT(voice) - 1], voices, COUNT(voices));
            played++;
        }
        else if (find_statement(w, end, i, pose, COUNT(pose)) == i)
        {
            known = renumber(&w[i + COUNT(pose) - 1], poses, COUNT(poses));
        }

        for (; i < end; i++)
        {
            p16(d, ptr(d, code + 4) + 2 * to++, w[i]);
        }
    }

    if (w != NULL)
    {
        p16(d, code, to);
    }

    free(w);

    return known ? played : -1;
}

static int fit_scenes(Drm *d)
{
    static const int scenes[] = { -1, -2 };     /* the view of the city, and the worshippers */
    int i, k;

    for (i = 0; i < COUNT(scenes); i++)
    {
        long ev = find_event(d, scenes[i]);
        int played = 0;

        for (k = 0; (ev != 0) && (played >= 0) && (k < d->body[ev + 4]); k++)
        {
            int more = fit_script(d, ptr(d, ptr(d, ev + E_ACTIONS) + k * 4));

            played = (more < 0) ? -1 : played + more;
        }

        if (played != 1)
        {
            return 0;
        }
    }

    return 1;
}

/* --- the disc's objects --- */

/* An object of the disc's city9 that April's lacks. It keeps its UniqueID, so
 * nothing is there twice for a save. The two rooms are one building, so most of
 * them keep their places. `at` is a new place, or 0. The disc's EAGGOT and EAGGOTS
 * are left out: they are not in its object list, so the game never loads them. */
static const struct
{
    const char *name;
    short num, newNum;          /* April's room has a vlgra 2 */
    short at[3];
} citizens[] =
{
    { "sluagh", 1, 1 }, { "sluagh", 2, 2 }, { "sluagh", 3, 3 }, { "sluagh", 4, 4 }, { "vlgrc", 1, 1 }, { "vlgra", 2, 3 },
    { "soul", 0, 0, { -3339, -7910, -187 } },                               /* it was in the trench */
    { "flagcty", 1, 1 }, { "flagcty", 2, 2 }, { "flagcty", 3, 3 }, { "flagcty", 4, 4 }, { "flagcty", 5, 5 },
    { "banrcty", 1, 1 }, { "banrcty", 2, 2 }
};

#define FLAGS           3       /* the event that moves the flags, which is the disc's 2 */

static int add_citizens(Drm *d, Drm *disc)
{
    static const char *const names[] = { "banrcty", "flagcty", "sluagh", "vlgrc" };     /* the others are always loaded, or April's too */
    static const Part part[] =
    {
        { EVENT_ID_SIGNAL, NULL, -4, 0 }, { EVENT_ID_INSTANCE, "banrcty", 1, 1 }, { EVENT_ID_INSTANCE, "banrcty", 2, 2 },
        { EVENT_ID_INSTANCE, "flagcty", 1, 3 }, { EVENT_ID_INSTANCE, "flagcty", 2, 4 }, { EVENT_ID_INSTANCE, "flagcty", 3, 5 },
        { EVENT_ID_INSTANCE, "flagcty", 4, 6 }, { EVENT_ID_INSTANCE, "flagcty", 5, 7 }
    };
    long it = g32(d, T(d) + 0x08) * INTRO_SIZE, ev;
    int index[COUNT(part)], i;

    it += grow_intros(d, COUNT(citizens));

    for (i = 0; i < COUNT(citizens); i++, it += INTRO_SIZE)
    {
        if (!copy_object(d, it, disc, citizens[i].name, citizens[i].num, citizens[i].at))
        {
            return 0;
        }

        p32(d, it + 0x10, citizens[i].newNum);
    }

    for (i = 0; i < COUNT(names); i++)
    {
        add_object_name(d, names[i]);
    }

    ev = add_part_event(d, FLAGS, part, COUNT(part), index);

    return (ev != 0) && add_disc_scene(d, ev, disc, 2, 0, part, COUNT(part), index, NULL, 0) && !d->bad;
}

/* --- the camera --- */

/* undrct24 and undrct25 put the camera on a path of their own (event 1). The
 * Lost Levels take it off at the doorways of undrct15 and undrct16. The rooms
 * beside these two do not. The game crashes with a camera on the path of a room
 * that is gone. So the camera leaves it when Raziel leaves them. */
static const short release[] = { DO, CAMERA(ATTR_MODE), NUM(13), SET, DONE };

/* The pipe has the camera of retail's flooded pipe, with the values of tower2
 * and tower4 at its doorways. */
static const struct
{
    int room, doorway;          /* he leaves the room there */
    short smooth, mode;
} pipe_cameras[] =
{
    { CITY11, 2, 40, 12 }, { UNDRCT1, PIPE_DOORWAY, 40, 12 }, { CITY12, 1, 60, 13 }, { CITY16, 2, 60, 13 }
};

/* The event `ev` sets the camera when Raziel leaves the room by `doorway`: 1, or 0. */
static int set_camera(Drm *d, long ev, int doorway, const short *camera, int words)
{
    static const short left[] = { IF, OBJ(0), ATTR(ATTR_CROSSED), END, ENDIF };
    int signal;

    if ((ev == 0) || (signal_face(d, doorway) == 0))
    {
        return 0;
    }

    signal = event_object(d, ev, EVENT_ID_SIGNAL, doorway, g32(d, L_UNIT_ID), 0);
    add_action(d, ev, left, COUNT(left), camera, words, &signal);

    return !d->bad;
}

/* --- the wall in undrct1 --- */

#define WALL_X          10240
#define CORNERS         8       /* the triangles that close the arch's corners */

/* The later builds closed the pipe's mouth. The wall's faces have all their
 * corners in this box, from the lowest to the highest. */
static const short wall[2][3] = { { WALL_X - 40, 5740, -12447 }, { WALL_X, 8310, -11160 } };

/* y and z on the wall's plane: the edge of the wall over the mouth, then the
 * mouth's arch */
static const short arch[][2] =
{
    { 5747, -11168 }, { 6384, -11168 }, { 7024, -11178 }, { 7664, -11168 }, { 8304, -11168 },
    { 5750, -11807 }, { 5870, -11327 }, { 6402, -11291 }, { 7657, -11291 }, { 8189, -11327 }, { 8309, -11807 }
};

static const unsigned char corners[CORNERS][3] =
{
    { 5, 6, 0 }, { 6, 7, 0 }, { 7, 1, 0 }, { 7, 2, 1 }, { 8, 3, 2 }, { 8, 4, 3 }, { 8, 9, 4 }, { 9, 10, 4 }
};

static int in_box(Drm *d, long v, const short low[3], const short high[3])
{
    int k, in = 1;

    for (k = 0; k < 3; k++)
    {
        in = in && (g16(d, v + k * 2) >= low[k]) && (g16(d, v + k * 2) <= high[k]);
    }

    return in;
}

static long vertex_at(Drm *d, long v)
{
    return ptr(d, T(d) + T_VERTICES) + v * VERTEX_SIZE;
}

static int face_in_box(Drm *d, long face, const short low[3], const short high[3])
{
    int k, in = 1;

    for (k = 0; k < 3; k++)
    {
        in = in && in_box(d, vertex_at(d, g16(d, face + k * 2) & 0xFFFF), low, high);
    }

    return in;
}

/* the arch's vertices, each with the light of the wall's nearest one: the number of the first */
static long add_arch(Drm *d)
{
    long old = g32(d, T(d) + T_NUMVERTICES), first = old, morph, v;
    int i;

    grow_terrain(d, COUNT(arch), 0, 0);
    morph = ptr(d, T(d) + T_MORPHCOLOR);

    for (i = 0; i < COUNT(arch); i++)
    {
        long to = vertex_at(d, first + i), least = 0x7FFFFFFF;

        for (v = 0; (v < old) && !d->bad; v++)
        {
            long from = vertex_at(d, v), y = g16(d, from + 2) - arch[i][0], z = g16(d, from + 4) - arch[i][1];

            if (in_box(d, from, wall[0], wall[1]) && (y * y + z * z < least))
            {
                least = y * y + z * z;
                memcpy(d->body + to, d->body + from, VERTEX_SIZE);

                if (morph != 0)
                {
                    p16(d, morph + (first + i) * 2, g16(d, morph + v * 2));
                }
            }
        }

        p16(d, to + 2, arch[i][0]);
        p16(d, to + 4, arch[i][1]);
    }

    /* the wall bulges back from its edges, which would leave gaps beside the pipe */
    for (v = 0; (v < first + COUNT(arch)) && !d->bad; v++)
    {
        if (in_box(d, vertex_at(d, v), wall[0], wall[1]))
        {
            p16(d, vertex_at(d, v), WALL_X);
        }
    }

    return first;
}

/* The mouth is open again. A face of the wall becomes a triangle at the arch
 * that is in its leaf, or it leaves the leaf. Returns 1, or 0 for another wall. */
static int open_wall(Drm *d)
{
    long first = add_arch(d), trees = ptr(d, T(d) + T_TREES), leaf = ptr(d, trees + 4), end = ptr(d, trees + 8);
    long morph = ptr(d, T(d) + T_MORPHNORMALS), faces = ptr(d, T(d) + T_FACES);
    int placed[CORNERS] = { 0 }, made = 0, i, c, k;

    for (; (leaf < end) && !d->bad; leaf += LEAF_SIZE)
    {
        long list = ptr(d, leaf + 8);
        short low[3], high[3];

        for (k = 0; k < 3; k++)
        {
            low[k] = (short)g16(d, leaf + 0x10 + k * 2);
            high[k] = (short)g16(d, leaf + 0x16 + k * 2);
        }

        for (i = 0; (i < g16(d, leaf + 0xC)) && !d->bad; i++)
        {
            long face = list + i * FACE_SIZE, last = list + (g16(d, leaf + 0xC) - 1) * FACE_SIZE;

            if (last + FACE_SIZE > d->size)
            {
                return 0;
            }

            if (!face_in_box(d, face, wall[0], wall[1]))
            {
                continue;
            }

            for (c = 0; c < CORNERS; c++)
            {
                for (k = 0; !placed[c] && (k < 3) && in_box(d, vertex_at(d, first + corners[c][k]), low, high); k++)
                {
                }

                if (!placed[c] && (k == 3))
                {
                    break;
                }
            }

            if (c < CORNERS)
            {
                for (k = 0; k < 3; k++)
                {
                    p16(d, face + k * 2, (int)first + corners[c][k]);
                }

                placed[c] = 1;
                made++;
            }
            else
            {
                memcpy(d->body + face, d->body + last, FACE_SIZE);

                if (morph != 0)
                {
                    p16(d, morph + (face - faces) / FACE_SIZE * 2, g16(d, morph + (last - faces) / FACE_SIZE * 2));
                }

                p16(d, leaf + 0xC, g16(d, leaf + 0xC) - 1);
                i--;
            }
        }
    }

    return (made == CORNERS) && !d->bad;
}

/* --- the pipe's roof --- */

/* The pipe has a face for each of its two sides. This triangle of city16 has
 * only the outer one, which leaves a gap in the roof. It turns, with its
 * normals and its texture entry, which no other face has. 1, or 0 for another
 * roof. */
static int turn_roof(Drm *d)
{
    static const short corner[3][3] = { { 7943, 374, -12979 }, { 7895, -75, -12792 }, { 8432, -116, -12792 } };
    long i;
    int k, corners;

    for (i = 0; (i < g32(d, T(d) + T_NUMFACES)) && !d->bad; i++)
    {
        long face = ptr(d, T(d) + T_FACES) + i * FACE_SIZE, entry;

        for (k = 0; (k < 3) && in_box(d, vertex_at(d, g16(d, face + k * 2) & 0xFFFF), corner[k], corner[k]); k++)
        {
        }

        if (k == 3)
        {
            entry = ptr(d, T(d) + T_TEXSTART) + (g16(d, face + 10) & 0xFFFF);
            turn_face(d, face);
            corners = g16(d, entry + 4);
            p16(d, entry + 4, g16(d, entry + 8));
            p16(d, entry + 8, corners);

            return !d->bad;
        }
    }

    return 0;
}

/* --- the pipe's light --- */

#define PIPE_LOW        (-660)      /* the x of its two ends */
#define PIPE_HIGH       10880
#define SPOT_LOW        7000        /* February's roof has a bright spot between them */
#define SPOT_HIGH       8700

/* The mean light of the pipe, and that of the cistern and of undrct1 where they
 * meet it. The material realm comes first, then the spectral one. */
static const struct
{
    int pipe, cistern[3], undrct1[3];
} lights[2] =
{
    { 36, { 145, 158, 163 }, { 88, 88, 87 } },
    { 16, { 0, 163, 178 }, { 1, 91, 97 } }
};

static int limit(int value, int low, int high)
{
    return (value < low) ? low : (value > high) ? high : value;
}

/* a colour (0: red) at `x`, which keeps its difference from the pipe's mean. The
 * bright spot goes. */
static int lift(int realm, int colour, int x, int light)
{
    int along = limit(x, PIPE_LOW, PIPE_HIGH) - PIPE_LOW, from = lights[realm].cistern[colour];

    if ((x > SPOT_LOW) && (x < SPOT_HIGH))
    {
        light = limit(light, 0, lights[realm].pipe);
    }

    light += from + (lights[realm].undrct1[colour] - from) * along / (PIPE_HIGH - PIPE_LOW) - lights[realm].pipe;

    return limit(light, 0, 255);
}

/* February's pipe is far darker than the later rooms at its ends. Its light
 * goes from the cistern's to undrct1's: this port's choice. */
static void light_pipe(Drm *d)
{
    long morph = ptr(d, T(d) + T_MORPHCOLOR), v;
    int k;

    for (v = 0; (v < g32(d, T(d) + T_NUMVERTICES)) && !d->bad; v++)
    {
        long vertex = vertex_at(d, v);
        int x = g16(d, vertex), old = (morph != 0) ? g16(d, morph + v * 2) : 0, spectral = 0;

        d->bad |= (vertex + VERTEX_SIZE > d->size);

        for (k = 0; (k < 3) && !d->bad; k++)
        {
            d->body[vertex + 8 + k] = (unsigned char)lift(0, k, x, d->body[vertex + 8 + k]);
            spectral |= (lift(1, k, x, ((old >> (k * 5)) & 31) * 8) >> 3) << (k * 5);
        }

        if (morph != 0)
        {
            p16(d, morph + v * 2, spectral);
        }
    }
}

/* NULL, or what is not as expected */
static const char *change_rooms(Drm *level, LinkRoom *room, Bank *sounds)
{
    static const short arch_corner[3] = { 7694, -2561, 629 }, pipe_corner[3] = { -660, 2342, -5786 }, here[3] = { 0, 0, 0 };
    /* The doorway between the pipe and undrct1, in undrct1. It is a ring of the pipe
     * behind the mouth. At the mouth, the game would still count Raziel in the pipe
     * when he sees undrct2, and not draw that room. This is the last ring that is
     * wholly under undrct1's low water. */
    static const short ring[4][3] = { { 7190, 6434, -11167 }, { 7190, 6434, -12447 }, { 7320, 7708, -12447 }, { 7320, 7708, -11167 } };
    static const short to_pipe[3] = { 640, -7146, -1625 };
    /* The pipe's elbow stands in the cistern, in front of city12's doorway. The
     * stretch is as much of the pipe as undrct2 sees through undrct1. */
    static const short to_cistern[3] = { -1, 0, 0 };
    static const short stretch[3] = { 5485, 1284, -12407 }, to_undercity[3] = { 850, -526, 0 };
    long names;
    int i;

    (void)sounds;

    if (!undercity_textures(level, room))
    {
        return "the textures are not as expected";
    }

    if (!undercity_scripts(level))
    {
        return "the switches or the water's events are not as expected";
    }

    if (!fit_doorway(&level[CITY10], 1, 1, &level[CITY9], 2, here) || !fit_doorway(&level[CITY10], 2, 2, &level[CITY9], 3, here) ||
        !fit_doorway(&level[CITY10], 3, 3, &level[CITY11], 1, here))
    {
        return "the cellar's doorways are not as expected";
    }

    if ((signal_face(&level[UNDRCT25], 22) == 0) || !number_trigger(&level[CITY9], arch_corner, ARCH) ||
        !link_doorway(&level[CITY9], ARCH, "undrct25", 22))
    {
        return "the doorways are not as expected";
    }

    if (!open_wall(&level[UNDRCT1]) || !add_trigger(&level[UNDRCT1], ring, PIPE_DOORWAY) || !number_trigger(&level[CITY11], pipe_corner, 2) ||
        !fit_doorway(&level[CITY16], 2, 2, &level[UNDRCT1], PIPE_DOORWAY, to_pipe))
    {
        return "the pipe's mouths are not as expected";
    }

    if (!turn_roof(&level[CITY16]))
    {
        return "the pipe's roof is not as expected";
    }

    /* February's triggers with two sides have portals that face away */
    if (!turn_portal(&level[CITY12], 1) || !turn_portal(&level[CITY12], 98) || !turn_portal(&level[CITY16], 97))
    {
        return "the pipe's portals are not as expected";
    }

    /* The two halves of this doorway let him pass only into undrct15. Out of it, the
     * game had him still there: it did not load the rooms below, or draw him. */
    if (!turn_doorway(&level[UNDRCT15], 3) || !turn_doorway(&level[UNDRCT15], 4))
    {
        return "undrct15's doorway to undrct1 is not as expected";
    }

    /* February's rooms have other unit IDs */
    if (!link_doorway(&level[CITY11], 2, "city12", 1) || !link_doorway(&level[CITY12], 1, "city11", 2) ||
        !link_doorway(&level[CITY12], 98, "city16", 97) || !link_doorway(&level[CITY16], 97, "city12", 98) ||
        !link_doorway(&level[CITY16], 2, "undrct1", PIPE_DOORWAY) || !link_doorway(&level[UNDRCT1], PIPE_DOORWAY, "city16", 2))
    {
        return "the pipe's doorways are not as expected";
    }

    for (i = CITY12; i <= CITY16; i++)
    {
        p32(&level[i], L_UNIT_ID, hash_unit(undercity_route.file[i].name));
        names = ptr(&level[i], L_OBJECTS);

        if ((names <= 0) || (names >= level[i].size))
        {
            return "a room of the pipe has no list of objects";
        }

        level[i].body[names] = 255;     /* the list names objects that the disc lacks, and no intro needs one */
        light_pipe(&level[i]);
    }

    /* The stretch behind the mouth is in undrct1. With another fog in city16, a
     * line shows where the stretch ends. city12 has the cistern's fog already. */
    memcpy(level[CITY16].body + L_FOG, level[UNDRCT1].body + L_FOG, 12);
    memcpy(level[CITY16].body + L_HOLD_FOG, level[UNDRCT1].body + L_HOLD_FOG, 4);

    /* after the pipe's light, which the copies take over */
    if (!copy_part(&level[CITY11], 2, &level[CITY12], 1, pipe_corner, to_cistern) ||
        !copy_part(&level[UNDRCT1], PIPE_DOORWAY, &level[CITY16], 2, stretch, to_undercity))
    {
        return "the pipe's ends are not as expected";
    }

    if (!set_camera(&level[UNDRCT24], find_event(&level[UNDRCT24], 1), 10, release, COUNT(release)) ||
        !set_camera(&level[UNDRCT25], find_event(&level[UNDRCT25], 1), 22, release, COUNT(release)))
    {
        return "the camera's rooms are not as expected";
    }

    for (i = 0; i < COUNT(pipe_cameras); i++)
    {
        const short camera[] =
        {
            DO, CAMERA(ATTR_SMOOTH), NUM(pipe_cameras[i].smooth), SET, CAMERA(ATTR_MODE), NUM(pipe_cameras[i].mode), SET, DONE
        };
        Drm *d = &level[pipe_cameras[i].room];

        if (!set_camera(d, add_event(d, PIPE_EVENT), pipe_cameras[i].doorway, camera, COUNT(camera)))
        {
            return "the camera's rooms are not as expected";
        }
    }

    if (!fit_scenes(&level[CITY9]))
    {
        return "the scenes of April's city9 are not as expected";
    }

    /* other rooms on the disc have April's UniqueIDs */
    if (!renumber_intros(&level[CITY9], FIRST_ID) || !renumber_intros(&level[CITY12], FIRST_ID + 47) ||
        !renumber_intros(&level[CITY16], FIRST_ID + 48))
    {
        return "a prototype's room has no objects";
    }

    if (!add_citizens(&level[CITY9], &level[DISC_CITY9]))
    {
        return "the disc's city9 is not as expected";
    }

    /* A save has the groups of terrain by their places in the list
     * (SAVE_UpdateLevelWithSave). The disc's city9 has two between April's first
     * one and its last. */
    add_empty_groups(&level[CITY9], 0, 2);

    return NULL;
}

const Route undercity_route =
{
    {
        { "city8", NULL, NULL, READ_LEVEL | NEW_BLOCK },
        { "city9", NULL, APRIL, NEW_LEVEL | NEW_BLOCK, "ct" },      /* the music of the disc's */
        { "city10", NULL, NULL, NEW_LEVEL | NEW_BLOCK },
        { "city11", NULL, NULL, NEW_LEVEL | NEW_BLOCK },
        { "city12", NULL, FEBRUARY, NEW_LEVEL | NEW_BLOCK, "ct" },
        { "city16", NULL, FEBRUARY, NEW_LEVEL | NEW_BLOCK, "ct" },
        { "undrct1", NULL, NULL, NEW_LEVEL | NEW_BLOCK },
        { "undrct2", NULL, NULL, NEW_LEVEL | NEW_BLOCK },
        { "undrct3", NULL, NULL, NEW_LEVEL | NEW_BLOCK },
        { "undrct4", NULL, NULL, NEW_LEVEL | NEW_BLOCK },
        { "undrct5", NULL, NULL, NEW_LEVEL | NEW_BLOCK },
        { "undrct8", NULL, NULL, NEW_LEVEL | NEW_BLOCK },
        { "undrct9", NULL, NULL, NEW_LEVEL | NEW_BLOCK },
        { "undrct10", NULL, NULL, NEW_LEVEL | NEW_BLOCK },
        { "undrct11", NULL, NULL, NEW_LEVEL | NEW_BLOCK },
        { "undrct12", NULL, NULL, NEW_LEVEL | NEW_BLOCK },
        { "undrct15", NULL, NULL, NEW_LEVEL | NEW_BLOCK },
        { "undrct16", NULL, NULL, NEW_BLOCK },
        { "undrct17", NULL, NULL, NEW_LEVEL | READ_BLOCK },
        { "undrct20", NULL, NULL, NEW_LEVEL | NEW_BLOCK },
        { "undrct21", NULL, NULL, NEW_LEVEL | NEW_BLOCK },
        { "undrct22", NULL, NULL, NEW_LEVEL | NEW_BLOCK },
        { "undrct23", NULL, NULL, READ_LEVEL | READ_BLOCK },
        { "undrct24", NULL, NULL, NEW_LEVEL },
        { "undrct25", NULL, NULL, NEW_LEVEL | NEW_BLOCK },
        { "undrct26", NULL, NULL, NEW_BLOCK },
        { "city9", NULL, NULL, READ_LEVEL }
    },
    UNDERCITY_FILES, change_rooms
};
