/*
 * The discs that -uncut requires (port/shared/proto_disc.c), found among small
 * disc images with invented files. Each has only what tells its build: the
 * table format, the path hashes and the sizes. And the maps that the launcher takes
 * from each disc (port/shared/proto_areas.c), whatever its folder is called.
 */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "proto_areas.h"
#include "proto_disc.h"

#define SECTOR      2048
#define BIG_LBA     18
#define IMAGE_SIZE  (96 * SECTOR)

/* the early builds' hashes of \kain2\area\city\bin\city12.drm and city16.drm,
 * and of mrlock\bin\mrlock7.drm and mrlock8.drm */
#define HASH_CITY12 0xDA952D30u
#define HASH_CITY16 0xDA972D30u
#define HASH_MRLOCK7 0xF2E705D8u
#define HASH_MRLOCK8 0xF2E785D8u

static unsigned char image[IMAGE_SIZE];
static unsigned char *const big = image + BIG_LBA * SECTOR;
static char root[64];

static void put(unsigned char *p, unsigned v)
{
    p[0] = v;
    p[1] = v >> 8;
    p[2] = v >> 16;
    p[3] = v >> 24;
}

/* the volume and its root directory, with BIGFILE.DAT alone */
static void new_image(void)
{
    unsigned char *volume = image + 16 * SECTOR;
    unsigned char *dir = image + 17 * SECTOR;

    memset(image, 0, sizeof(image));
    memcpy(volume + 1, "CD001", 5);
    put(volume + 156 + 2, 17);
    put(volume + 156 + 10, SECTOR);
    dir[0] = 46;
    put(dir + 2, BIG_LBA);
    put(dir + 10, IMAGE_SIZE - BIG_LBA * SECTOR);
    dir[32] = 11;
    memcpy(dir + 33, "BIGFILE.DAT", 11);
}

static void save(const char *folder)
{
    char path[128];
    FILE *f;

    snprintf(path, sizeof(path), "%s/proto/%s", root, folder);
    mkdir(path, 0700);
    strcat(path, "/KAIN2.img");
    f = fopen(path, "wb");
    assert((f != NULL) && (fwrite(image, sizeof(image), 1, f) == 1));
    fclose(f);
}

static void drop(const char *folder)
{
    char path[128];

    snprintf(path, sizeof(path), "%s/proto/%s/KAIN2.img", root, folder);
    unlink(path);
    *strrchr(path, '/') = '\0';
    rmdir(path);
}

/* an early build: one flat table of 24-byte entries, here of two rooms */
static void save_two(const char *folder, unsigned hash, unsigned size, unsigned otherHash, unsigned otherSize)
{
    new_image();
    put(big, 2);
    put(big + 4, hash);
    put(big + 8, size);
    put(big + 16, SECTOR);
    put(big + 28, otherHash);
    put(big + 32, otherSize);
    put(big + 40, 16 * SECTOR);
    save(folder);
}

static void save_early(const char *folder, unsigned city12, unsigned city16)
{
    save_two(folder, HASH_CITY12, city12, HASH_CITY16, city16);
}

static void save_caves(const char *folder, unsigned mrlock7, unsigned mrlock8)
{
    save_two(folder, HASH_MRLOCK7, mrlock7, HASH_MRLOCK8, mrlock8);
}

/* a later build: one directory. The glyphs' costs are at 4 in the tune data. */
static void save_later(const char *folder, int cost)
{
    unsigned char *drm = big + 8 * SECTOR;

    new_image();
    put(big, 1);
    put(big + 8, SECTOR);
    put(big + SECTOR, 2);
    put(big + SECTOR + 4, proto_hash_name("\\kain2\\object\\glphicon\\glphicon.crm"));
    put(big + SECTOR + 8, 8228);
    put(big + SECTOR + 12, 2 * SECTOR);
    put(big + SECTOR + 20, proto_hash_name("\\kain2\\object\\glphicon\\glphicon.drm"));
    put(big + SECTOR + 24, 2 * SECTOR);
    put(big + SECTOR + 28, 8 * SECTOR);
    put(drm, 1);
    put(drm + SECTOR + 0x1C, 0x40);
    drm[SECTOR + 0x40 + 5] = cost;
    save(folder);
}

static int is_in(ProtoDisc disc, const char *folder)
{
    char found[256] = "";

    return proto_disc_locate(disc, found, sizeof(found), NULL, 0) && (strstr(found, folder) != NULL);
}

/* the day that the image has for its BIGFILE.DAT */
static void set_date(int year, int month, int day)
{
    unsigned char *record = image + 17 * SECTOR;

    record[18] = year - 1900;
    record[19] = month;
    record[20] = day;
}

static int has_index(const char *date)
{
    char path[128];
    struct stat st;

    snprintf(path, sizeof(path), "%s/proto/%s/areas/index.txt", root, date);

    return stat(path, &st) == 0;
}

/* how many prototypes have their maps after a "Load Earlier Areas" */
static int extract(void)
{
    char report[2000];

    return proto_areas_extract(NULL, NULL, report, sizeof(report));
}

static void maps_of_each_disc(void)
{
    char dates[8][PROTO_DATE_SIZE];
    char found[256];
    char path[160];
    struct stat before, after;
    FILE *f;

    save_early("winter", 24332, 25224);     /* a disc without a date, in a folder that has none */
    assert(extract() == 0);
    set_date(1905, 3, 4);                   /* no date of a game */
    save("winter");
    assert(extract() == 0);
    drop("winter");

    save_early("april", 24332, 25224);
    set_date(1999, 4, 14);
    save("april");
    set_date(1999, 7, 14);
    save("1999-06-18");                     /* the name of the folder comes first */
    set_date(1999, 7, 14);
    save("july");
    set_date(1999, 5, 12);
    snprintf(path, sizeof(path), "%s/proto/may.img", root);
    f = fopen(path, "wb");                  /* in no folder of its own */
    assert((f != NULL) && (fwrite(image, sizeof(image), 1, f) == 1));
    fclose(f);

    assert(extract() == 4);
    assert(has_index("1999-04-14") && has_index("1999-06-18") && has_index("1999-07-14") && has_index("1999-05-12"));
    assert(proto_areas_dates(dates, 8) == 4);
    assert((strcmp(dates[0], "1999-04-14") == 0) && (strcmp(dates[3], "1999-07-14") == 0));

    /* what is there is not made again */
    snprintf(path, sizeof(path), "%s/proto/1999-04-14/areas/index.txt", root);
    assert(chmod(path, 0400) == 0 && stat(path, &before) == 0);
    assert(extract() == 4);
    assert((stat(path, &after) == 0) && (before.st_ino == after.st_ino));

    /* but an index without its last line is */
    assert(chmod(path, 0600) == 0 && truncate(path, before.st_size - 1 - (long)strlen("format 1")) == 0);
    assert(extract() == 4);
    assert((stat(path, &after) == 0) && (before.st_size == after.st_size));

    /* where the July game finds its disc */
    assert(proto_disc_dated("1999-05-12", found, sizeof(found)) && (strstr(found, "may.img") != NULL));
    assert(!proto_disc_dated("1999-02-04", found, sizeof(found)));
    /* its folder is named by that day, the disc has another one */
    assert(proto_disc_dated("1999-06-18", found, sizeof(found)) && (strstr(found, "1999-06-18") != NULL));
}

static void missing(ProtoDisc disc, const char *why)
{
    char problem[300] = "";

    assert(!proto_disc_locate(disc, NULL, 0, problem, sizeof(problem)));
    assert(strstr(problem, why) != NULL);
}

int main(void)
{
    char exe[256];
    char path[128];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);

    /* the proto folder is the one next to the AppImage */
    assert(n > 0);
    exe[n] = '\0';
    *strrchr(exe, '/') = '\0';
    strcpy(root, "/tmp/proto_disc.XXXXXX");
    assert(mkdtemp(root) != NULL);
    snprintf(path, sizeof(path), "%s/Rewraithed", root);
    setenv("APPDIR", exe, 1);
    setenv("APPIMAGE", path, 1);
    snprintf(path, sizeof(path), "%s/proto", root);
    mkdir(path, 0700);

    missing(PROTO_DISC_FEBRUARY, "No disc image");
    missing(PROTO_DISC_APRIL, "No disc image");

    /* July has April's files with other costs, January has rooms of other sizes */
    save_later("july", 1);
    save_early("january", 24332, 25220);
    missing(PROTO_DISC_FEBRUARY, "February 4, 1999");
    missing(PROTO_DISC_APRIL, "April 14, 1999");
    save_early("january", 24328, 25224);
    missing(PROTO_DISC_FEBRUARY, "February 4, 1999");

    /* one disc does not stand in for the other */
    save_later("spring", 0);
    assert(is_in(PROTO_DISC_APRIL, "spring"));
    missing(PROTO_DISC_FEBRUARY, "February 4, 1999");
    drop("spring");
    save_early("winter", 24332, 25224);
    assert(is_in(PROTO_DISC_FEBRUARY, "winter"));
    missing(PROTO_DISC_APRIL, "April 14, 1999");
    save_later("spring", 0);
    assert(is_in(PROTO_DISC_FEBRUARY, "winter") && is_in(PROTO_DISC_APRIL, "spring"));
    missing(PROTO_DISC_FEBRUARY_16, "February 16, 1999");

    /* the two of February differ in the caves, which are smaller in the first */
    save_caves("caves", 71310, 80562);
    missing(PROTO_DISC_FEBRUARY_16, "February 16, 1999");
    save_caves("caves", 77382, 78130);
    missing(PROTO_DISC_FEBRUARY_16, "February 16, 1999");
    save_caves("caves", 77382, 80562);
    assert(is_in(PROTO_DISC_FEBRUARY_16, "caves") && is_in(PROTO_DISC_FEBRUARY, "winter"));

    drop("january");
    drop("july");
    drop("spring");
    drop("winter");
    drop("caves");

    maps_of_each_disc();
    snprintf(path, sizeof(path), "rm -rf %s", root);
    assert(system(path) == 0);
    puts("proto_disc: ok");

    return 0;
}
