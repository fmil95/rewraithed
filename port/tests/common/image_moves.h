/* The pictures of a texture block: a colour of one, and the check of a table of
 * ImageMove. In no block is an image on a part of another one. Two images that
 * look the same can share a whole place. This does not compare the pictures:
 * they are on the player's discs. */
#ifndef REWRAITHED_TEST_IMAGE_MOVES_H
#define REWRAITHED_TEST_IMAGE_MOVES_H

#include "uncut_link.h"

#include <stdlib.h>
#include <string.h>

/* w x h texels at (x, y) of the block, with a colour table. The mode is 0 for 16
 * colours, 1 for 256, and 2 when the words are colours. The block of each room of
 * `from` must show them. */
typedef struct
{
    int x, y, w, h, mode, clutX, clutY, from;
} Picture;

/* a texture entry: half of an image */
static void put_picture(unsigned char *e, const Picture *p, int lines)
{
    int page = ((p->x + BLOCK_W) >> 6) | 0x40 | (p->mode << 7);
    int clut = (p->mode == 2) ? 0 : ((p->clutX + BLOCK_W) >> 4) | (p->clutY << 6);

    e[0] = (unsigned char)((p->x & 63) * (4 >> p->mode));
    e[4] = e[8] = (unsigned char)(e[0] + p->w - 1);
    e[1] = e[5] = (unsigned char)p->y;
    e[9] = (unsigned char)(p->y + lines - 1);
    e[2] = (unsigned char)clut;
    e[3] = (unsigned char)(clut >> 8);
    e[6] = (unsigned char)page;
    e[7] = (unsigned char)(page >> 8);
}

/* the colour that an entry shows at (u, v) of its image, with a room's block */
static int colour_at(const unsigned char *e, const unsigned short *block, int u, int v)
{
    int page = e[6] | (e[7] << 8), clut = e[2] | (e[3] << 8), mode = (page >> 7) & 3, per = 4 >> mode;
    int x = e[0] + u, word = block[(e[1] + v) * BLOCK_W + (page & 15) * 64 - BLOCK_W + x / per];

    if (mode == 2)
    {
        return word;
    }
    word = (word >> ((x % per) * (4 << mode))) & ((1 << (4 << mode)) - 1);
    return block[(clut >> 6) * BLOCK_W + (clut & 63) * 16 - BLOCK_W + word];
}

/* where a row of the two tables puts its image and its colours, in words */
typedef struct
{
    int x, y, w, h, clutX, clutY, colours;
} Place;

static Place place_of(const ImageMove *move, int moves, const SharedImage *image, int i)
{
    if (i >= moves)
    {
        image += i - moves;

        return (Place){ image->x, image->y, image->w, image->h, image->clutX, image->clutY, image->colours };
    }

    move += i;

    return (Place){ move->toX, move->toY, (move->w + 3) / 4, (move->lines != 0) ? move->lines : move->h, move->toClutX, move->toClutY, 16 };
}

/* The first row (`move`, then `image`) whose image is on a part of another one
 * in the block of room `r`, or -1. Images that do not move can have one colour
 * table together. */
static int first_clash(const ImageMove *move, int moves, const SharedImage *image, int images, int r)
{
    unsigned char *used = (unsigned char *)calloc(BLOCK_W, BLOCK_H);
    int i, k, clash = -1;

    for (i = 0; (i < moves + images) && (clash < 0); i++)
    {
        Place p = place_of(move, moves, image, i);
        int rooms = (i < moves) ? move[i].rooms : image[i - moves].rooms, twin = 0;

        for (k = 0; (k < i) && (i < moves); k++)
        {
            Place other = place_of(move, moves, image, k);

            twin |= (move[k].rooms & (1 << r)) && (memcmp(&p, &other, sizeof(p)) == 0);
        }

        for (k = 0; (rooms & (1 << r)) && !twin && (k < p.w * p.h + p.colours); k++)
        {
            int table = (k >= p.w * p.h), shared = table && (i >= moves);
            int x = table ? p.clutX + k - p.w * p.h : p.x + k % p.w, y = table ? p.clutY : p.y + k / p.w;

            if ((x < 0) || (x >= BLOCK_W) || (y < 0) || (y >= BLOCK_H) || (used[y * BLOCK_W + x] & (shared ? 1 : 3)))
            {
                clash = i;
                break;
            }

            used[y * BLOCK_W + x] |= shared ? 2 : 1;
        }
    }

    free(used);

    return clash;
}

#endif
