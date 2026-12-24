/*
 * -uncut: the rooms of the Undercity (undrct1 to undrct26) after the
 * conversion of the Lost Levels, in copies (uncut_undercity.c):
 *
 *  - Video memory holds the textures of the room that Raziel is in. In some
 *    rooms, another neighbour's images are at the places that the next room
 *    needs. These images move to places that are free in all of these rooms.
 *  - The scripts of undrct17's upper doors name switches that the room does
 *    not have. They get those that stand beside the doors.
 *  - Three gates fill the main chamber. The water must fall again when undrct5's
 *    gate shuts, but the script asks a unit that does not exist.
 *
 * Called from uncut_undercity.c.
 */
#include "uncut_routes.h"

/* the rooms whose block gets an image */
#define U1              (1 << UNDRCT1)
#define U2              (1 << UNDRCT2)
#define U3              (1 << UNDRCT3)
#define U4              (1 << UNDRCT4)
#define U5              (1 << UNDRCT5)
#define U8              (1 << UNDRCT8)
#define U9              (1 << UNDRCT9)
#define U10             (1 << UNDRCT10)
#define U11             (1 << UNDRCT11)
#define U12             (1 << UNDRCT12)
#define U15             (1 << UNDRCT15)
#define U16             (1 << UNDRCT16)
#define U20             (1 << UNDRCT20)
#define U21             (1 << UNDRCT21)
#define U22             (1 << UNDRCT22)
#define U26             (1 << UNDRCT26)
#define U_CITY9         (1 << CITY9)
#define U_CITY12        (1 << CITY12)
#define U_CITY16        (1 << CITY16)
#define PIPE            (U_CITY12 | U_CITY16)
#define CITADEL         ((1 << CITY8) | (1 << CITY9) | (1 << CITY10) | (1 << UNDRCT25))

/* Each image that moves goes from its place in the file to its last one. The
 * blocks do not have room for all images. Two of undrct12 with more than 256
 * colours are not in undrct11's. A few small ones are not in undrct16's and
 * undrct26's.
 *
 * The bricks and the floor of February's pipe are the same pictures as those of
 * undrct1. That room has nothing like the iron plates (the first six), so they
 * become three of its stones. That look is this port's choice, not the
 * prototype's. The pipe starts with undrct1's block, so none of its images is
 * written. The stones' places are also free in the blocks of the cistern and of
 * the cellar, which shows the pipe's elbow.
 *
 * undrct15's image at (128, 0) gets another colour table only. undrct1 and
 * undrct16 have the same image with the old table. Both are right, because the
 * conversion puts the colours in the same order as move_images. */
static const ImageMove moves[] =
{
    /* April's city9 */
    { 0, 64, 64, 64, 0, 384, 228, 0, 0, 448, 255, CITADEL, U_CITY9 },
    { 0, 192, 64, 64, 0, 384, 141, 0, 64, 432, 255, CITADEL, U_CITY9 },
    { 16, 0, 64, 64, 0, 384, 140, 0, 128, 416, 255, CITADEL, U_CITY9 },
    { 16, 128, 64, 64, 0, 384, 138, 0, 192, 368, 255, CITADEL, U_CITY9 },
    { 16, 192, 64, 64, 0, 384, 132, 16, 128, 320, 255, CITADEL, U_CITY9 },
    { 32, 64, 64, 64, 0, 384, 130, 16, 192, 304, 255, CITADEL, U_CITY9 },
    { 80, 64, 64, 64, 0, 384, 137, 32, 64, 288, 255, CITADEL, U_CITY9 },
    { 96, 0, 64, 64, 0, 384, 131, 32, 128, 272, 255, CITADEL, U_CITY9 },
    { 96, 64, 64, 64, 0, 384, 129, 32, 192, 256, 255, CITADEL, U_CITY9 },
    { 96, 128, 64, 64, 0, 384, 128, 48, 0, 240, 255, CITADEL, U_CITY9 },
    { 112, 128, 64, 64, 0, 384, 135, 48, 64, 224, 255, CITADEL, U_CITY9 },
    { 112, 192, 64, 64, 0, 384, 167, 48, 128, 208, 255, CITADEL, U_CITY9 },
    { 128, 64, 64, 64, 0, 384, 172, 48, 192, 176, 255, CITADEL, U_CITY9 },
    { 128, 128, 64, 64, 0, 384, 178, 64, 64, 160, 255, CITADEL, U_CITY9 },
    { 128, 192, 64, 64, 0, 384, 169, 64, 128, 448, 254, CITADEL, U_CITY9 },
    { 176, 0, 64, 64, 0, 384, 133, 64, 192, 432, 254, CITADEL, U_CITY9 },
    { 176, 64, 64, 64, 0, 384, 236, 160, 64, 368, 254, CITADEL, U_CITY9 },
    { 208, 192, 64, 64, 0, 384, 170, 160, 128, 320, 254, CITADEL, U_CITY9 },
    { 224, 0, 64, 64, 0, 384, 139, 112, 191, 304, 254, CITADEL, U_CITY9 },
    { 224, 64, 64, 64, 0, 384, 145, 128, 0, 288, 254, CITADEL, U_CITY9 },
    { 256, 0, 64, 64, 0, 384, 165, 128, 64, 272, 254, CITADEL, U_CITY9 },
    { 384, 0, 64, 64, 0, 384, 174, 128, 128, 256, 254, CITADEL, U_CITY9 },
    { 384, 64, 64, 64, 0, 384, 173, 256, 128, 160, 253, CITADEL, U_CITY9 },
    { 416, 224, 32, 32, 0, 384, 150, 160, 0, 448, 253, CITADEL, U_CITY9 },
    { 432, 0, 64, 64, 0, 384, 136, 144, 0, 224, 254, CITADEL, U_CITY9 },
    { 432, 64, 64, 64, 0, 384, 143, 144, 64, 208, 254, CITADEL, U_CITY9 },
    { 432, 192, 64, 64, 0, 384, 166, 144, 128, 176, 254, CITADEL, U_CITY9 },
    { 448, 192, 64, 64, 0, 384, 134, 144, 192, 160, 254, CITADEL, U_CITY9 },

    /* February's pipe */
    { 32, 0, 64, 63, 0, 0, 252, 176, 126, 192, 254, 0, PIPE },
    { 336, 0, 64, 63, 0, 0, 233, 224, 126, 240, 254, 0, PIPE },
    { 336, 64, 64, 63, 0, 192, 237, 112, 126, 128, 254, 0, PIPE },
    { 368, 0, 64, 63, 0, 0, 251, 224, 126, 240, 254, 0, PIPE },
    { 368, 64, 64, 63, 0, 0, 234, 176, 126, 192, 254, 0, PIPE },
    { 496, 0, 64, 63, 0, 0, 253, 112, 126, 128, 254, 0, PIPE },
    { 48, 64, 64, 63, 0, 0, 245, 64, 0, 64, 255, 0, U_CITY16 },
    { 48, 128, 64, 63, 0, 0, 244, 208, 0, 208, 255, 0, U_CITY16 },
    { 48, 192, 64, 63, 0, 0, 243, 96, 63, 32, 255, 0, U_CITY16 },
    { 336, 128, 64, 63, 0, 0, 246, 384, 190, 368, 252, 0, U_CITY16 },
    { 400, 0, 64, 63, 0, 0, 241, 288, 189, 320, 253, 0, U_CITY16 },
    { 480, 32, 64, 63, 0, 0, 242, 96, 0, 192, 255, 0, U_CITY16 },
    { 480, 96, 64, 63, 0, 0, 254, 128, 63, 272, 252, 0, U_CITY16 },
    { 480, 160, 64, 63, 0, 192, 236, 144, 63, 256, 252, 0, U_CITY16 },

    /* the Undercity's rooms */
    { 0, 0, 64, 63, 0, 0, 255, 96, 63, 32, 255, U_CITY12 | U_CITY16 | U1 | U2 | U3 | U4 | U5 | U8 | U10 | U11 | U12 | U15 | U20 | U21 | U22,
      U1 | U2 | U4 | U5 | U10 | U11 | U20 | U21 },
    { 16, 0, 64, 63, 0, 16, 255, 128, 63, 272, 252, U_CITY12 | U_CITY16 | U1 | U2 | U3 | U4 | U5 | U8 | U10 | U11 | U12 | U15 | U20 | U21 |
      U22 | U26, U1 | U2 | U3 | U4 | U5 | U10 | U11 | U20 | U21 },
    { 32, 0, 64, 63, 0, 32, 255, 384, 190, 368, 252, U_CITY12 | U_CITY16 | U1 | U2 | U3 | U4 | U5 | U8 | U10 | U11 | U12 | U15 | U20 | U21 |
      U22, U1 | U2 | U4 | U5 | U10 | U11 | U20 | U21 },
    { 48, 0, 64, 63, 0, 48, 255, 144, 63, 256, 252, U_CITY12 | U_CITY16 | U1 | U2 | U3 | U4 | U5 | U10 | U11 | U12 | U15 | U20 | U21 | U22 |
      U26, U1 | U2 | U3 | U4 | U10 | U11 | U20 | U21 },
    { 64, 63, 64, 63, 0, 336, 255, 16, 0, 336, 255, U_CITY16 | U1 | U2 | U4 | U15 | U22, U1 },
    { 256, 189, 64, 63, 0, 288, 253, 48, 0, 304, 252, U_CITY16 | U1 | U2 | U4 | U15 | U22, U1 },
    { 80, 0, 64, 63, 0, 80, 255, 64, 63, 16, 255, U1 | U2 | U3 | U4 | U5 | U10 | U11 | U12 | U20 | U21 | U22 | U26, U2 | U3 | U4 | U10 | U11
      | U20 | U21 },
    { 0, 0, 64, 63, 0, 0, 255, 464, 189, 112, 69, U3 | U20 | U26, U3 },
    { 0, 126, 64, 63, 0, 112, 254, 176, 63, 0, 255, U3 | U5 | U8 | U9 | U20 | U21 | U26, U3 | U5 | U8 },
    { 32, 0, 64, 63, 0, 32, 255, 480, 189, 112, 68, U3 | U20 | U26, U3 },
    { 32, 189, 64, 31, 1, 256, 252, 64, 189, 464, 254, U3 | U20 | U26, U3 },
    { 64, 63, 64, 63, 1, 0, 252, 224, 126, 304, 255, U3 | U20 | U26, U3 },
    { 64, 189, 64, 31, 1, 256, 252, 464, 126, 368, 255, U3 | U20 | U26, U3 },
    { 80, 126, 64, 63, 0, 80, 254, 480, 63, 480, 252, U3 | U5 | U8 | U9 | U20 | U21 | U26, U3 | U5 | U8 },
    { 96, 63, 64, 63, 1, 256, 252, 160, 63, 112, 67, U3 | U20 | U26, U3 },
    { 96, 126, 64, 63, 0, 144, 254, 192, 126, 448, 253, U3 | U5 | U8 | U9 | U20 | U21 | U26, U3 | U5 | U8 },
    { 96, 189, 64, 31, 1, 160, 250, 208, 189, 288, 253, U3 | U20 | U26, U3 },
    { 112, 126, 64, 63, 0, 96, 254, 192, 63, 352, 252, U3 | U5 | U8 | U9 | U20 | U21 | U26, U3 | U5 | U8 },
    { 128, 63, 64, 63, 1, 256, 252, 256, 189, 464, 253, U1 | U3 | U4 | U5 | U8 | U20 | U21 | U26, U3 | U4 | U5 | U21 },
    { 128, 189, 64, 31, 1, 160, 250, 80, 189, 272, 253, U3 | U20 | U26, U3 },
    { 136, 126, 64, 63, 1, 0, 252, 160, 189, 480, 253, U3 | U5 | U8 | U20 | U21 | U26, U3 | U5 },
    { 160, 189, 64, 31, 1, 160, 250, 480, 126, 480, 254, U3 | U20 | U26, U3 },
    { 168, 126, 64, 63, 1, 160, 250, 208, 126, 144, 254, U3 | U5 | U8 | U20 | U21 | U26, U3 | U5 },
    { 176, 63, 64, 63, 0, 336, 255, 288, 189, 256, 255, U3 | U5 | U8 | U10 | U11 | U12 | U20 | U21 | U22 | U26, U3 | U5 | U10 | U11 },
    { 192, 63, 64, 63, 0, 368, 255, 336, 189, 464, 252, U3 | U5 | U8 | U10 | U11 | U12 | U20 | U21 | U22 | U26, U3 | U5 | U10 | U11 },
    { 200, 126, 64, 63, 1, 160, 250, 80, 126, 112, 254, U3 | U5 | U8 | U20 | U21 | U26, U3 | U5 },
    { 232, 126, 64, 63, 1, 256, 252, 48, 189, 416, 254, U3 | U20 | U26, U3 },
    { 264, 126, 64, 63, 1, 160, 250, 224, 189, 48, 255, U3 | U20 | U26, U3 },
    { 304, 0, 64, 63, 0, 256, 255, 80, 0, 416, 252, U1 | U3 | U4 | U5 | U10 | U11 | U12 | U20 | U21 | U22 | U26, U3 | U4 | U10 | U11 | U21 },
    { 328, 126, 64, 63, 1, 160, 250, 144, 189, 256, 253, U3 | U20 | U26, U3 },
    { 352, 63, 64, 63, 0, 432, 255, 192, 189, 448, 252, U3 | U5 | U8 | U9 | U20 | U21 | U26, U3 | U5 | U8 },
    { 368, 63, 64, 63, 0, 0, 254, 160, 126, 0, 254, U3 | U5 | U8 | U9 | U20 | U21 | U26, U3 | U5 | U8 },
    { 400, 63, 64, 63, 1, 0, 252, 352, 189, 288, 252, U3 | U5 | U8 | U11 | U12 | U20 | U21 | U26, U3 | U5 | U12 },
    { 400, 126, 64, 63, 1, 160, 250, 400, 63, 352, 253, U3 | U20 | U26, U3 },
    { 432, 63, 64, 63, 0, 400, 255, 144, 126, 416, 253, U3 | U20 | U26, U3 },
    { 432, 126, 64, 31, 1, 160, 250, 128, 189, 464, 255, U3 | U20 | U26, U3 },
    { 464, 126, 64, 63, 1, 160, 250, 112, 126, 336, 253, U3 | U20 | U26, U3 },
    { 480, 63, 64, 63, 0, 416, 255, 272, 189, 336, 252, U3 | U5 | U8 | U11 | U12 | U20 | U21 | U26, U3 | U5 | U12 },
    { 96, 63, 64, 63, 1, 256, 252, 112, 63, 80, 252, U1 | U4 | U5 | U8 | U21, U4 | U5 | U21 },
    { 64, 63, 64, 63, 1, 0, 252, 400, 189, 400, 252, U4 | U5 | U8 | U10 | U11 | U12 | U21 | U22, U5 | U10 | U11 | U21 },
    { 80, 0, 64, 63, 0, 80, 255, 464, 189, 96, 254, U5 | U8 | U21, U5 },
    { 144, 0, 64, 63, 0, 144, 255, 416, 189, 144, 252, U5 | U8 | U9 | U21, U5 | U8 },
    { 208, 0, 64, 63, 0, 208, 255, 208, 0, 400, 255, U5 | U8 | U21, U5 },
    { 432, 63, 64, 63, 0, 400, 255, 224, 189, 416, 253, U5 | U8 | U21, U5 },
    { 432, 126, 64, 31, 1, 160, 250, 480, 189, 304, 252, U5 | U8 | U21, U5 },
    { 464, 126, 64, 63, 1, 256, 252, 0, 126, 384, 253, U5 | U8 | U21, U5 },
    { 64, 0, 64, 63, 0, 64, 255, 112, 126, 432, 253, U5 | U8 | U9, U8 | U9 },
    { 320, 0, 64, 63, 0, 192, 255, 368, 63, 48, 252, U5 | U8 | U9, U8 | U9 },
    { 0, 0, 64, 63, 0, 0, 255, 80, 0, 496, 253, U8 | U9, U9 },
    { 32, 0, 20, 63, 1, 160, 250, 248, 128, 368, 253, U8 | U9, U9 },
    { 64, 63, 64, 15, 1, 160, 251, 480, 126, 224, 252, U8 | U9, U9 },
    { 64, 78, 64, 15, 1, 160, 251, 496, 189, 416, 252, U8 | U9, U9 },
    { 80, 0, 64, 63, 1, 160, 249, 96, 126, 32, 252, U8 | U9, U9 },
    { 96, 63, 64, 63, 1, 160, 249, 208, 189, 256, 252, U8 | U9, U9 },
    { 128, 0, 64, 63, 0, 32, 255, 176, 189, 0, 252, U8 | U9, U9 },
    { 128, 63, 64, 63, 1, 160, 249, 176, 126, 320, 252, U8 | U9, U9 },
    { 136, 126, 64, 63, 1, 160, 249, 320, 0, 192, 252, U8 | U9, U9 },
    { 160, 0, 64, 63, 0, 128, 255, 320, 189, 208, 252, U8 | U9, U9 },
    { 168, 126, 64, 63, 1, 160, 251, 0, 0, 160, 252, U8 | U9, U9 },
    { 176, 63, 64, 63, 1, 160, 251, 144, 0, 432, 252, U8 | U9, U9 },
    { 200, 126, 64, 63, 1, 160, 251, 432, 189, 64, 252, U8 | U9, U9 },
    { 208, 0, 64, 63, 1, 160, 251, 144, 63, 464, 128, U8 | U9, U9 },
    { 336, 0, 64, 63, 0, 160, 255, 80, 63, 464, 127, U8 | U9, U9 },
    { 368, 0, 64, 63, 0, 208, 255, 352, 63, 112, 252, U8 | U9, U9 },
    { 384, 63, 64, 63, 0, 400, 255, 448, 189, 144, 255, U8 | U9, U9 },
    { 384, 126, 64, 63, 0, 256, 255, 144, 126, 176, 252, U8 | U9, U9 },
    { 464, 126, 64, 63, 0, 288, 255, 32, 0, 464, 126, U8 | U9, U9 },
    { 480, 63, 64, 63, 0, 224, 255, 304, 189, 400, 253, U8 | U9, U9 },
    { 480, 126, 64, 63, 0, 352, 255, 368, 189, 128, 252, U8 | U9, U9 },
    { 96, 63, 64, 63, 1, 160, 251, 432, 189, 48, 255, U10 | U11 | U12 | U22, U10 | U11 },
    { 432, 63, 64, 63, 0, 400, 255, 496, 189, 352, 255, U10 | U11 | U12, U11 },
    { 0, 63, 96, 95, 1, 160, 251, 0, 126, 368, 255, U11 | U12, U12 },
    { 0, 158, 64, 63, 1, 160, 249, 416, 63, 464, 255, U11 | U12, U12 },
    { 128, 63, 64, 63, 1, 256, 254, 448, 189, 304, 252, U11 | U12, U12 },
    { 352, 0, 64, 63, 1, 160, 249, 16, 0, 480, 252, U11 | U12, U12 },
    { 464, 126, 64, 63, 1, 256, 252, 32, 0, 0, 255, U11 | U12, U12 },
    { 80, 0, 64, 63, 0, 256, 255, 448, 189, 432, 250, U1 | U15 | U16, U15 },
    { 128, 0, 64, 63, 0, 80, 255, 128, 0, 432, 251, U1 | U15 | U16, U15 },
    { 160, 0, 64, 63, 0, 128, 255, 480, 189, 240, 252, U1 | U15 | U16, U15 },
    { 224, 0, 64, 63, 0, 160, 255, 496, 189, 496, 253, U1 | U15 | U16, U15 },
    { 240, 0, 64, 63, 0, 224, 255, 464, 189, 416, 250, U1 | U15 | U16, U15 }
};

/* Images that stay at their places, which are free in the blocks of more rooms */
static const SharedImage copies[] =
{
    { UNDRCT1, U8, 96, 0, 16, 63, 192, 255, 16 },
    { UNDRCT1, U4 | U22, 80, 63, 16, 63, 368, 255, 16 },
    { UNDRCT1, U22, 176, 63, 16, 63, 336, 253, 16 },
    { UNDRCT1, U22, 192, 63, 16, 63, 32, 253, 16 },
    { UNDRCT2, U8, 224, 0, 16, 63, 224, 255, 16 },
    { UNDRCT3, U8, 128, 0, 16, 63, 128, 255, 16 },
    { UNDRCT3, U8, 160, 0, 16, 63, 160, 255, 16 },
    { UNDRCT3, U8, 368, 0, 16, 63, 352, 255, 16 },
    { UNDRCT3, U8, 384, 63, 16, 127, 96, 255, 16 },
    { UNDRCT8, U5, 48, 0, 16, 63, 48, 255, 16 },
    { UNDRCT8, U5, 304, 0, 16, 63, 80, 255, 16 },
    { UNDRCT9, U8, 16, 0, 16, 63, 16, 255, 16 },
    { UNDRCT9, U8, 400, 63, 16, 63, 416, 255, 16 },
    { UNDRCT9, U8, 416, 63, 16, 63, 448, 255, 16 },
    { UNDRCT9, U8, 144, 189, 16, 63, 336, 253, 16 },
    { UNDRCT10, U11, 0, 63, 63, 63, 0, 0, 0 },
    { UNDRCT16, U15, 0, 0, 16, 63, 0, 255, 16 },
    { UNDRCT17, U16, 280, 0, 16, 63, 96, 255, 16 }
};

/* The pipe's pictures have 64 lines, from a multiple of 32 on. undrct1's are
 * without the last one. */
static void drop_last_line(Drm *d)
{
    long o = ptr(d, T(d) + T_TEXSTART), end = ptr(d, T(d) + T_TEXEND);
    int k;

    for (; (o + ENTRY_SIZE <= end) && (end <= d->size); o += ENTRY_SIZE)
    {
        for (k = 1; k < ENTRY_SIZE; k += 4)
        {
            d->body[o + k] = (unsigned char)(d->body[o + k] - (d->body[o + k] % 32 == 31));
        }
    }
}

int undercity_textures(Drm *level, LinkRoom *room)
{
    drop_last_line(&level[CITY12]);
    drop_last_line(&level[CITY16]);
    room[CITY12].base = room[CITY16].base = room[UNDRCT1].image;

    if (!move_images(room, UNDERCITY_FILES, moves, COUNT(moves)))
    {
        return 0;
    }

    share_images(room, copies, COUNT(copies));

    /* April's city9 gets the images of the rooms beside it. The cistern and the
     * pipe get each other's. The cellar shows the cistern with the pipe's elbow. The
     * warp gate's room keeps its files, so its places are free in the room beside it. */
    return copy_images(&level[CITY11], room[CITY11].image, room[CITY12].image) &&
        copy_images(&level[CITY12], room[CITY12].image, room[CITY11].image) &&
        copy_images(&level[CITY12], room[CITY12].image, room[CITY10].image) &&
        copy_images(&level[CITY8], room[CITY8].image, room[CITY9].image) &&
        copy_images(&level[CITY10], room[CITY10].image, room[CITY9].image) &&
        copy_images(&level[UNDRCT25], room[UNDRCT25].image, room[CITY9].image) &&
        copy_images(&level[UNDRCT23], room[UNDRCT23].image, room[UNDRCT26].image);
}

/* --- the scripts --- */

/* The two upper doors of undrct17 open with the switches beside them. Their
 * scripts name switches that the room does not have. */
static int fit_switches(Drm *d)
{
    /* the event, the UniqueID that it names, and the switch beside its door */
    static const struct { int event, gone, num; } doors[] = { { 6, 751, 1 }, { 7, 750, 2 } };
    int i;

    for (i = 0; i < COUNT(doors); i++)
    {
        long ob = find_object(d, find_event(d, doors[i].event), EVENT_ID_INSTANCE, O_ID, doors[i].gone);
        long intro = find_intro(d, "plswtch", doors[i].num);

        if ((ob == 0) || (intro == 0))
        {
            return 0;
        }

        p32(d, ob + O_ID, g32(d, intro + 0x14));
    }

    return 1;
}

/* The water of undrct1 or undrct22 falls again when undrct5's gate shuts. The
 * script asks a unit that no build has. The room's own event 1 has the height
 * of the water, as for the other two gates. */
static int fit_water(Drm *d)
{
    long ob = find_object(d, find_event(d, 7), EVENT_ID_AREA, O_UNIT, -28809);

    if (ob == 0)
    {
        return 0;
    }

    p16(d, ob, EVENT_ID_EVENT);
    p16(d, ob + O_NUMBER, 1);
    p32(d, ob + O_UNIT, g32(d, L_UNIT_ID));

    return 1;
}

int undercity_scripts(Drm *level)
{
    return fit_switches(&level[UNDRCT17]) && fit_water(&level[UNDRCT1]) && fit_water(&level[UNDRCT22]);
}
