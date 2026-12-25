/*
 * What the drawing of characters, of models that a plane cuts and of the terrain
 * have in common. The corners of a polygon are the screen positions in the GTE.
 */
#ifndef REWRAITHED_HASM_POLYGON_H
#define REWRAITHED_HASM_POLYGON_H

#define COLOR_BLENDED       0x02000000  /* bit of a polygon's code: semi-transparent */
#define TPAGE_ADD           0x20    /* the blending of a texture page: background + polygon */
#define TPAGE_BLENDING      0x60
#define RGB                 0x00FFFFFF
#define MAX_DEPTH           0x3000  /* of the ordering table, in bytes */

typedef struct
{
    unsigned long **ot;
    unsigned int *prim;     /* the next polygon */
} Polygons;

/* Puts the next polygon in front of what the ordering table has at `depth`. `size`
 * is in words, without the link. */
static inline void hasm_add_polygon(Polygons *out, int depth, int size)
{
    unsigned int *entry = (unsigned int *)((char *)out->ot + depth);

    out->prim[0] = *entry | (size << 24);
    *entry = (unsigned int)out->prim & RGB;
    out->prim += size + 1;
}

/* Are all corners past the same edge of the screen? */
int hasm_off_screen(void);

/*
 * A model that fades: the polygon adds its colour to the background, which it first
 * darkens as much with this. It draws the picture on the screen over itself, less
 * its part of the fade (in the GTE).
 */
void hasm_draw_background(Polygons *out, int depth);

/* A polygon of one colour: the fog's part of the colour, over a texture. */
void hasm_draw_fog(Polygons *out, int depth);

/* The GTE blends towards black, or with this towards the fog's colour. */
void hasm_begin_fog_color(unsigned int saved[3]);
void hasm_end_fog_color(const unsigned int saved[3]);

#endif
