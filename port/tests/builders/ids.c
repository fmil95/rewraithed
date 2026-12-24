/* The new UniqueIDs of the uncut rooms' objects (uncut_ids.c), on a small undrct5
 * with every object that its table names. */
#include "uncut_ids.h"
#include "../common/level_image.h"

enum { GATE = 799, LEVER = 800, BLOCK = 801, BUBBLES = 803, START = 804, LAMP = 7000, GROUPS = 3, OBJECTS = 5, ALL = 63 };

static const char path[] = "\\kain2\\area\\undrct\\bin\\undrct5.drm";

/* a gate that moves terrain group 2, and a script that names the lever, the lamp and the lever's number as an event */
static unsigned char *room(int objects, long *size)
{
    static const char *const name[] = { "spldum", "lngswch", "pshblk", "dumbub", "raziel", "lantrn" };
    static const long id[] = { GATE, LEVER, BLOCK, BUBBLES, START, LAMP };
    static const short words[] = { DO, OBJ(0), ATTR(ATTR_CALL), END, OBJ(1), ATTR(ATTR_CALL), END, DONE };
    static Image im;
    long object_list[3], trees;
    int i;

    level(&im, "undrct5", GROUPS);

    for (i = 0; i < COUNT(id); i++)
    {
        if (objects & (1 << i))
        {
            intro(&im, name[i], i, id[i], i, 0, 0);
        }
    }

    object_list[0] = object(&im, EVENT_ID_INSTANCE, 0, im.unit, LEVER);
    object_list[1] = object(&im, EVENT_ID_INSTANCE, 0, im.unit, LAMP);
    object_list[2] = object(&im, EVENT_ID_EVENT, 1, im.unit, LEVER);
    scene(&im, 1, object_list, COUNT(object_list), words, COUNT(words));
    finish(&im);
    trees = (long)get32(im.body + get32(im.body) + offsetof(Terrain, BSPTreeArray));
    put32(im.body + trees + 2 * sizeof(BSPTree) + offsetof(BSPTree, splineID), GATE);
    put32(im.body + trees + sizeof(BSPTree) + offsetof(BSPTree, splineID), LAMP);

    return file_of(&im, size);
}

static const unsigned char *body_of(const unsigned char *file)
{
    return file + ((get32(file) + 512) / 512) * 512 * 4;
}

static long intro_id(const unsigned char *body, int i)
{
    return (long)get32(body + get32(body + offsetof(Level, introList)) + i * sizeof(Intro) + offsetof(Intro, UniqueID));
}

/* the ID that object `i` of the room's script has */
static long script_id(const unsigned char *body, int i)
{
    const unsigned char *event = body + get32(body + get32(body + offsetof(Level, PuzzleInstances)) + 4);

    return (long)get32(body + get32(body + get32(event + offsetof(Event, instanceList)) + i * 4) + offsetof(EventInstanceObject, introUniqueID));
}

static long mover(const unsigned char *body, int group)
{
    const unsigned char *terrain = body + get32(body);

    return (long)get32(body + get32(terrain + offsetof(Terrain, BSPTreeArray)) + group * sizeof(BSPTree) + offsetof(BSPTree, splineID));
}

static void test_new_ids(void)
{
    long size;
    unsigned char *file = room(ALL, &size);
    const unsigned char *body = body_of(file);
    int i, k;

    scenario = "a room with the table's objects";
    CHECK(uncut_new_ids(path, file, size) == OBJECTS);

    for (i = 0; i < OBJECTS; i++)
    {
        CHECK((intro_id(body, i) > 0) && ((intro_id(body, i) < GATE) || (intro_id(body, i) > START)) && (intro_id(body, i) < 6446));

        for (k = 0; k < i; k++)
        {
            CHECK(intro_id(body, i) != intro_id(body, k));
        }
    }

    CHECK(intro_id(body, OBJECTS) == LAMP);
    CHECK((script_id(body, 0) == intro_id(body, 1)) && (script_id(body, 1) == LAMP) && (script_id(body, 2) == LEVER));
    CHECK((mover(body, 0) == 0) && (mover(body, 1) == LAMP) && (mover(body, 2) == intro_id(body, 0)));

    scenario = "the same file again";
    CHECK(uncut_new_ids(path, file, size) == 0);
    free(file);

    scenario = "a mod's room without its block";
    file = room(ALL & ~4, &size);
    CHECK(uncut_new_ids(path, file, size) == OBJECTS - 1);
    free(file);
}

/* the file stays as it is, byte for byte */
static void test_same_file(void)
{
    static const struct
    {
        const char *name, *path;
        int objects, damaged, result;
    } row[] =
    {
        { "another room", "\\kain2\\area\\undrct\\bin\\undrct6.drm", ALL, 0, 0 },
        { "the room's textures", "\\kain2\\area\\undrct\\bin\\undrct5.crm", ALL, 0, 0 },
        { "a mod's room with none of them", path, ALL & 32, 0, 0 },
        { "a damaged file", path, ALL, 1, -1 }
    };
    int i;

    for (i = 0; i < COUNT(row); i++)
    {
        long size;
        unsigned char *file = room(row[i].objects, &size), *before = malloc((size_t)size);

        scenario = row[i].name;
        put32(file, row[i].damaged ? 0x7FFFFFFF : get32(file));
        memcpy(before, file, (size_t)size);
        CHECK(uncut_new_ids(row[i].path, file, size) == row[i].result);
        CHECK(memcmp(before, file, (size_t)size) == 0);
        free(before);
        free(file);
    }
}

int main(void)
{
    test_new_ids();
    test_same_file();

    return 0;
}
