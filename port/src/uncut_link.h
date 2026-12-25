/*
 * -uncut: a way between two rooms that their data no longer has (uncut_link.c).
 */
#ifndef REWRAITHED_UNCUT_LINK_H
#define REWRAITHED_UNCUT_LINK_H

#include "uncut_image.h"

/* The first face of the trigger with signal number `num`, or 0. Its second
 * face is the next one. */
long signal_face(Drm *d, int num);

/* A new MultiSignal at the end of the unit's signals, for scripts alone or
 * with an empty stream signal. Returns its offset, which the faces name. */
int add_signal(Drm *d, int num, int stream);

/* The doorway with trigger `num` leads to doorway `there` of the unit
 * `target`: 1, or 0 for no such trigger. A missing portal gets the shape of
 * the trigger's faces. Each side needs its own call. */
int link_doorway(Drm *d, int num, const char *target, int there);

/* Doorway `num` leads nowhere any more: it loses its portal, and its trigger
 * loses its signal. The hole in the wall stays. 1, or 0 for no such doorway. */
int close_doorway(Drm *d, int num);

/* A trigger without a signal gets a stream signal with the number `num`. Its
 * first face has the corner `corner`. 1, or 0 for no such trigger. */
int number_trigger(Drm *d, const short corner[3], int num);

/* A new trigger with a stream signal: `corner` goes round its rectangle, and
 * its front is where that is clockwise. 1, or 0. The faces of the unit's
 * signals must be the last ones. */
int add_trigger(Drm *d, const short corner[4][3], int num);

/* The portal of doorway `num` faces the other way: 1, or 0 for no such portal.
 * The game draws the next room only through a portal that faces the camera
 * (STREAM_GetClipRect). */
int turn_portal(Drm *d, int num);

/* Raziel passes doorway `num` the other way: its trigger's faces turn, and its
 * portal. 1, or 0 for no such doorway. */
int turn_doorway(Drm *d, int num);

/* The face at `face` is seen from its other side. Its texture entry stays. */
void turn_face(Drm *d, long face);

/* Doorway `num` becomes doorway `to`, with the shape of the other side. That is
 * doorway `there` of the room `from`, which is at `shift` from it. 1, or 0. */
int fit_doorway(Drm *d, int num, int to, Drm *from, int there, const short shift[3]);

/* The corners of the walls around doorway `num` go to the nearest ones of the
 * room `from`, at most `reach` away. That room is at `shift` from this one. Call
 * it before fit_doorway. A second call after it moves the corners that only the new
 * shape has. 1, or 0 for no such corner. */
int fit_rim(Drm *d, int num, Drm *from, const short shift[3], int reach);

/* The corners up to `reach` from doorway `num` do not move in the spectral realm, as at
 * each doorway of the disc (RIM_SLACK). The next room's do not move with them. */
#define RIM_SLACK       2       /* a corner on the edge of a doorway is this near to its box */
void hold_rim(Drm *d, int num, int reach);

/* --- terrain --- */

/* room for this many more at the ends of the terrain's lists */
void grow_terrain(Drm *d, int vertices, int faces, int trees);

/* the place of corner `k` of the face at `face` */
void face_corner(Drm *d, long face, int k, int at[3]);

/* 1 if all corners of the face are in the box */
int face_in_box(Drm *d, long face, const short low[3], const short high[3]);

/* the terrain group `id`, or 0 */
long find_tree(Drm *d, int id);

/* Face `i` leaves its leaf: it is not drawn, and nobody meets it. The leaf's last
 * face takes its place. */
void drop_face(Drm *d, long leaf, int i);

/* The faces of the first terrain group that are in the box leave it: how many */
int drop_faces(Drm *d, const short low[3], const short high[3]);

/* The corners of the drawn faces that are in the box, each one time: from the lowest
 * row up, and a row by y. How many, or 0 for more than `most`. */
int list_corners(Drm *d, const short low[3], const short high[3], short (*corner)[3], int most);

/* An earlier build of the room, `from`, gives its walls in the box: there the faces
 * of the first terrain group are those of `from`. `shift` is from its place to this
 * one. `from` is changed. What both have stays as it is. The new faces have the light of
 * the nearest old corners, and their pictures are at their places in the block of `d`.
 * 1, or 0 for a box with nothing new. */
int take_faces(Drm *d, Drm *from, const short low[3], const short high[3], const int shift[3]);

/* The room turns by a quarter about its origin, (x, y) to (-y, x). Its objects, their
 * paths, its light and its sounds turn too. NULL, or what it has that cannot turn. */
const char *turn_room(Drm *d);

/* the leaf of the unit's signals, or 0 for a unit that has more than one */
long signal_leaf(Drm *d);

/* the leaf's box (low x, y, z, high x, y, z) and its sphere, in both realms */
void put_bounds(Drm *d, long leaf, const int box[6]);

/* Doorway `num` shows a part of the room `from` that is seen from this room or
 * from the rooms beside it. The part is what is in front of the plane at `at`
 * that looks to `look`, both in `from`. Its faces also go into this room, with
 * their light. The game puts both rooms' faces at the same place, so nobody sees
 * that there are two. `there` is the doorway on the other side. 1, or 0 for no
 * such part. The images must be in the blocks, as move_images does it. Corners that
 * move in the spectral realm (MorphDiffList) would not move here.
 *
 * They join the room's first terrain group. A save has a record of fixed size
 * for the others (SAVE_UpdateLevelWithSave), so a room must not get a new one. */
int copy_part(Drm *d, int num, Drm *from, int there, const short at[3], const short look[3]);

/* The terrain group `id` of the room `from` also goes into the group of `d` with
 * that number, which is empty or has another part of it. It has its light and its
 * flags. `shift` is from its old place to the new one. Only the faces in front of
 * the plane come along, as in copy_part, or all for a `look` of 0. 1, or 0 for no
 * such part. */
int take_group(Drm *d, Drm *from, int id, const short at[3], const short look[3], const int shift[3]);

/* `n` groups with no faces, after the one at place `after` of the list */
void add_empty_groups(Drm *d, int after, int n);

/* tree `index` of the list gets one leaf with the faces from `face` on */
void put_tree(Drm *d, long index, long face, int faces, const int box[6], int flags, int id);

/* A new wall that is seen from +y, of whole tiles. It can have an opening in the
 * middle, from its lower edge up. */
typedef struct
{
    short at[3];                /* the corner with the lowest x and z */
    short columns, rows;
    short openColumns, openRows;
} Wall;

#define TILE            640

/* A new face with four corners, or with three when the last two are the same. They are
 * numbers of a list, anticlockwise as seen. The first two are the lower edge of the
 * picture, which is at (x, y) of the block. The room has it already. */
typedef struct
{
    unsigned char at[4];
    short x, y;
} Quad;

/* The quads join the first terrain group. A corner of the list that the room has already
 * is the same corner, so it also moves with it in the spectral realm. A new one gets the
 * light of the corner before it in the list. 1, or 0 for a picture that the room lacks. */
#define QUAD_CORNERS    40
int add_quads(Drm *d, const short (*corner)[3], int corners, const Quad *quad, int quads);

/* The wall is a new terrain group `id`. The texture is that of the wall with a
 * corner at `like`, and the light is that of the nearest corners. 1, or 0. */
int add_wall(Drm *d, const Wall *wall, const short like[3], int id);

/* the room loads these objects and no others */
void name_objects(Drm *d, const char *const *object, int objects);

/* The room plays this music. uncut_lost_music.c gives it to an area. But the game
 * serves the first file added, so a room that a builder adds does not get it there. */
void name_music(Drm *d, const char *music);

/* --- a prototype's room in the place of the disc's --- */

/* An object of the disc's room that comes along. x and y are its place here,
 * or 0 for its old place. The floor there is `up` higher than the disc's. */
typedef struct
{
    const char *name;
    short num;
    short x, y;
    short up;
} Content;

typedef struct
{
    const Content *content;
    int contents;
    const char *const *object;  /* the object list */
    int objects;
    int shift[3];               /* from the disc's room to this one */
    long firstId;               /* new UniqueIDs: for the room's own objects, then for the markers */
    int ids;                    /* how many the room needs */
} Contents;

/* The prototype's room `d` takes the place of the disc's room `name`. It gets
 * that room's unit number, daylight and objects. The object list has `more`
 * empty places at its end for the caller. Returns the first of them, or 0 for a
 * room that is not as expected.
 *
 * A save has a room's objects and terrain groups by their places in its lists
 * (INSTANCE_IntroduceSavedInstanceWithIntro, SAVE_UpdateLevelWithSave). So
 * both lists keep the disc's order and length. A marker, which nothing shows,
 * is in the place of an object that does not come along. It has a UniqueID of
 * its own, so the game gives it no saved object (fixups.cmake). Empty groups
 * come after the group at place `after`. */
long take_place(Drm *d, Drm *disc, const char *name, const Contents *c, int after, int more);

/* The same for a room that keeps its own objects and scripts. The objects get the
 * UniqueIDs from `firstId` on, so a save gives them nothing of the disc's. But a
 * save has terrain groups by their places and event variables by the event's
 * number, so those can be the disc's. The room loads the `objects` names of the
 * list `object`. 1, or 0. */
int keep_place(Drm *d, Drm *disc, const char *name, long firstId, const char *const *object, int objects, int after);

/* The room `d` gets the light of the room `like` in the spectral realm, and with
 * `material` in both. That room is a later one of the same shape, at `shift` from
 * this one. A corner that only `d` has changes as the nearest one of the others does.
 * 1, or 0 for a room of another shape. */
int take_light(Drm *d, Drm *like, const int shift[3], int material);

/* The light of corner `v`: 0 to 2 are the material realm's, of 255, 3 to 5 the spectral
 * one's, of 31. The room has both. */
void get_light(Drm *d, long v, int light[6]);
void put_light(Drm *d, long v, const int light[6]);

/* The corners round doorway `num` get the light of the room `from`, so no line
 * shows where the two rooms meet. `there` is the doorway on the other side. Each
 * corner takes the light of the nearest one there, at most `reach` away. 1, or 0
 * for no such corner. */
int join_light(Drm *d, int num, Drm *from, int there, int reach);

/* The room has the fog of the room `from`. Two rooms that show the same faces
 * need the same one, or a line shows where the copy ends. */
void take_fog(Drm *d, Drm *from);

/* The room is under water like the room `from`: its unit flags, its fog, and the
 * colour behind it, also for the times of day */
void take_water(Drm *d, Drm *from);

/* The words of action 0 of the event `number` are those of the disc's room. The
 * script has no objects. 1, or 0. */
int take_script(Drm *d, Drm *disc, int number);

/* --- textures ---
 *
 * A room's block needs all images of the rooms beside it, also those that no
 * doorway shows. The game cannot always wait for the block of the room that
 * Raziel enters (port_block_wait). Then it draws that room with the old one. */

/* An image of the texture block that moves, as 16 colours, to a place that is
 * free in each room that shows it */
typedef struct
{
    short x, y;                 /* in words and lines of the block */
    short w, h;                 /* in texels */
    short mode;                 /* 0: 16 colours, 1: 256, 2: the words are colours */
    short clutX, clutY;
    short toX, toY;
    short toClutX, toClutY;
    int rooms;                  /* bit k: room k. 0: the place has a picture that looks the same */
    int of;                     /* bit k: room k's entries move. 0: those of each room */
    short lines;                /* the height at the new place, one less than `h`: a line in the middle goes. 0: `h` */
} ImageMove;

typedef struct
{
    Drm *level;                 /* NULL: its texture entries stay */
    unsigned char *image;       /* the .crm */
    short object;               /* 1: `level` is an object's .drm */
    short some;                 /* 1: an image that `move` does not have stays */
    const unsigned char *base;  /* the .crm of the room whose block this one starts as, or NULL. Then `move` has each image */
} LinkRoom;

/* Moves the images of the rooms with a level: 1, or 0 for one that `move`
 * does not have. With `some`, 0 for a move that has no image. */
int move_images(const LinkRoom *room, int rooms, const ImageMove *move, int moves);

/* The faces of `d` in the box get the pictures that an earlier build of the room,
 * `from`, has on the same corners: how many faces. `picture` has the pictures,
 * which are at their new places in the block of `d`. */
int take_pictures(Drm *d, Drm *from, const ImageMove *picture, int pictures, const short low[3], const short high[3]);

/* An image that stays at its place, which is free in the blocks of more rooms */
typedef struct
{
    short from;                 /* the room that has it */
    int rooms;                  /* bit k: room k */
    short x, y, w, h;           /* in words and lines of the block */
    short clutX, clutY, colours;
} SharedImage;

/* Call it after move_images. A copy can go over an image that still has to move,
 * and a block with a `base` starts again. */
void share_images(const LinkRoom *room, const SharedImage *image, int images);

/* A picture of the texture block that moves over itself, as the disc's
 * waterfalls do (PIPE3D_AnimateTerrainTextures). It is 64 texels wide, has 16
 * colours, and repeats after PICTURE_LINES lines. */
typedef struct
{
    short x, y;                 /* in words and lines of the block */
    short clutX, clutY;
    short toX, toY;             /* the copy's place */
    short part;                 /* the height of the parts in which it moves */
    short step;                 /* the lines that it moves each time */
    short time;                 /* frames (of 30) between two moves */
} MovingPicture;

#define PICTURE_LINES   63

/* The pictures of `d` move. The game moves them also while the block of a
 * neighbour is loaded. So the copies go into the block of each room that shows
 * `d`. 1, or 0 for a place that is not blank in one of the blocks. */
int move_pictures(Drm *d, unsigned char *const *image, int images, const MovingPicture *picture, int pictures);

/* `d`'s images join the .crm `to` at their places: 1, or 0 for an image that
 * is not in the block */
int copy_images(Drm *d, const unsigned char *from, unsigned char *to);

#endif
