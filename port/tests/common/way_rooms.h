/* The rooms of a way between areas, for the test of its builder. Include it after
 * the builder's file (its FILES and `moves`), small_room.h and image_moves.h. The
 * test gives the rooms in `plan`. */
#ifndef REWRAITHED_TEST_WAY_ROOMS_H
#define REWRAITHED_TEST_WAY_ROOMS_H

/* flat pieces of a room (Piece4) */
#define QUAD(ax, ay, az, bx, by, bz, cx, cy, cz, dx, dy, dz)  { { { ax, ay, az }, { bx, by, bz }, { cx, cy, cz }, { dx, dy, dz } }, 0, NULL }
#define UPRIGHT(x0, y0, x1, y1, z0, z1)     { { x0, y0, z0 }, { x1, y1, z0 }, { x1, y1, z1 }, { x0, y0, z1 } }
#define FLOOR(x, y, z)  QUAD(x, y, z, (x) + 100, y, z, (x) + 100, (y) + 100, z, x, (y) + 100, z)

static const SmallRoom plan[FILES];     /* a file without a name has only a block */

static Drm level[FILES];
static LinkRoom room[FILES];

static unsigned char *entry_at(Drm *d, long piece)
{
    return d->body + ptr(d, T(d) + T_TEXSTART) + piece * ENTRY_SIZE;
}

/* The triggers, which are the last pieces, have a group of their own, as in the game */
static void part_triggers(int r)
{
    static const int box[6] = { 0 };
    Drm *d = &level[r];
    long tree = ptr(d, T(d) + T_TREES);
    int drawn = plan[r].pieces;

    while (plan[r].piece[drawn - 1].num != 0)
    {
        drawn--;
    }

    p16(d, ptr(d, tree) + 0xC, drawn * 2);

    if (drawn < plan[r].pieces)
    {
        put_tree(d, g32(d, T(d) + T_NUMTREES) - 1, drawn * 2, (plan[r].pieces - drawn) * 2, box, 0, -1);
    }
}

/* The one colour of the picture that row `i` moves. Some rows have a colour table
 * together: the first of them numbers the table, and the row the place in it. */
static int colour_of(int i)
{
    int table = 0;

    while ((moves[table].of != moves[i].of) || (moves[table].clutX != moves[i].clutX) || (moves[table].clutY != moves[i].clutY))
    {
        table++;
    }

    return 1 + table * 16 + (i & 15);
}

/* The room's pieces get the pictures of its rows, one after the other. The first
 * piece gets row `first` of them. */
static void paint(int r, int first)
{
    int pieces = plan[r].pieces, row[COUNT(moves)], rows = 0, i;
    unsigned short *block = (unsigned short *)(room[r].image + CRM_HEADER);

    for (i = 0; i < COUNT(moves); i++)
    {
        if (moves[i].of & (1 << r))
        {
            row[rows++] = i;
        }
    }

    for (i = 0; (i < pieces) && (rows > 0); i++)
    {
        int number = row[(first + i) % rows], k;
        Picture p = { moves[number].x, moves[number].y, moves[number].w, moves[number].h, 0, moves[number].clutX, moves[number].clutY, 0 };

        put_picture(entry_at(&level[r], i), &p, p.h);

        for (k = 0; k < 16 * p.h; k++)
        {
            block[(p.y + k / 16) * BLOCK_W + p.x + k % 16] = (unsigned short)((number & 15) * 0x1111);
        }

        block[p.clutY * BLOCK_W + p.clutX + (number & 15)] = (unsigned short)colour_of(number);
    }
}

/* each corner's light is its number, in both realms. Green is another part of it. */
static void light(int r)
{
    Drm *d = &level[r];
    long v, count = g32(d, T(d) + T_NUMVERTICES);

    point_at(d, T(d) + T_MORPHCOLOR, append(d, count * 2));

    for (v = 0; v < count; v++)
    {
        d->body[ptr(d, T(d) + T_VERTICES) + v * VERTEX_SIZE + 8] = (unsigned char)(r * 10 + v);
        d->body[ptr(d, T(d) + T_VERTICES) + v * VERTEX_SIZE + 9] = (unsigned char)(200 - v);
        p16(d, ptr(d, T(d) + T_MORPHCOLOR) + v * 2, (int)(v & 31));
    }
}

static void free_rooms(void)
{
    int i;

    for (i = 0; i < FILES; i++)
    {
        drm_free(&level[i]);
        free(room[i].image);
    }

    memset(level, 0, sizeof(level));
    memset(room, 0, sizeof(room));
}

/* the rooms of the plan, as uncut_routes.c gives them to the builder */
static void empty_rooms(const Route *route)
{
    int i;

    free_rooms();

    for (i = 0; i < FILES; i++)
    {
        room[i].image = (unsigned char *)calloc(CRM_SIZE, 1);

        if (plan[i].name != NULL)
        {
            small_room(&level[i], &plan[i]);
            light(i);
            part_triggers(i);
        }

        if (route->file[i].parts & NEW_LEVEL)      /* as uncut_routes.c does it */
        {
            room[i].level = &level[i];
            room[i].some = 1;
        }
    }
}

/* the first corner of a piece goes to another x */
static void move_corner(int file, int piece, int to)
{
    Drm *d = &level[file];

    p16(d, ptr(d, T(d) + T_VERTICES) + piece * 4 * VERTEX_SIZE, to);
}

/* the scripts and the builders do not find the object any more */
static void rename_object(int file, const char *name, int num)
{
    p32(&level[file], find_intro(&level[file], name, num) + 0x10, 9);
}

/* the doorway's trigger has another number */
static void other_number(int file, int num)
{
    Drm *d = &level[file];

    p16(d, ptr(d, T(d) + T_SIGNALS) + g16(d, signal_face(d, num) + 10) + 4, 99);
}

/* the faces of the first group that are in the box */
static int faces_in(Drm *d, const short low[3], const short high[3])
{
    long tree = ptr(d, T(d) + T_TREES), leaf;
    int found = 0, i;

    for (leaf = ptr(d, tree + 4); leaf < ptr(d, tree + 8); leaf += LEAF_SIZE)
    {
        for (i = 0; i < g16(d, leaf + 0xC); i++)
        {
            int at[3], in = !(g16(d, ptr(d, leaf + 8) + i * FACE_SIZE + 6) & 0xC0), c, k;

            for (c = 0; c < 3; c++)
            {
                corner(d, ptr(d, leaf + 8) + i * FACE_SIZE, c, at);

                for (k = 0; k < 3; k++)
                {
                    in = in && (at[k] >= low[k]) && (at[k] <= high[k]);
                }
            }

            found += in;
        }
    }

    return found;
}

/* The drawn face that shows half `half` of a piece: a face that leaves its leaf changes the order. */
static long face_of(Drm *d, const Piece4 *piece, int half)
{
    long face, end = ptr(d, T(d) + T_FACES) + g32(d, T(d) + T_NUMFACES) * FACE_SIZE;

    for (face = ptr(d, T(d) + T_FACES); face < end; face += FACE_SIZE)
    {
        int at[3], same = !(g16(d, face + 6) & 0xC0) && (g16(d, face + 10) != -1), c, k;

        for (c = 0; (c < 3) && same; c++)
        {
            corner(d, face, c, at);

            for (k = 0; k < 3; k++)
            {
                same = same && (at[k] == piece->at[(c == 0) ? 0 : c + half][k]);
            }
        }

        if (same)
        {
            return face;
        }
    }

    CHECK(!"the piece is not in the room");

    return 0;
}

static unsigned char *entry_of_face(Drm *d, long face)
{
    return d->body + ptr(d, T(d) + T_TEXSTART) + (g16(d, face + 10) & 0xFFFF);
}

/* the doorway's trigger and portal name the other side */
static int leads(Drm *d, int num, const char *to)
{
    long units = ptr(d, T(d) + T_PORTALS), portal = units + 4;
    int i, found = 0;

    for (i = 0; i < g32(d, units); i++, portal += PORTAL_SIZE)
    {
        found += (g32(d, portal + 0x10) == num) && (strcmp((const char *)d->body + portal, to) == 0);
    }

    return (found == 1) && (signal_face(d, num) != 0) &&
        (strcmp((const char *)d->body + ptr(d, T(d) + T_SIGNALS) + g16(d, signal_face(d, num) + 10) + 20, to) == 0);
}

static void test_blocks(void)
{
    int i, r;

    scenario = "each picture is in the block of each room that shows it";

    for (i = 0; i < COUNT(moves); i++)
    {
        for (r = 0; r < FILES; r++)
        {
            const unsigned short *block = (const unsigned short *)(room[r].image + CRM_HEADER);
            Picture p = { moves[i].toX, moves[i].toY, 64, 63, 0, moves[i].toClutX, moves[i].toClutY, 0 };
            unsigned char entry[ENTRY_SIZE] = { 0 };

            put_picture(entry, &p, 63);
            CHECK(!(moves[i].rooms & (1 << r)) || (colour_at(entry, block, 63, 62) == colour_of(i)));
        }
    }

    scenario = "no two pictures are at one place";

    for (r = 0; r < FILES; r++)
    {
        CHECK(first_clash(moves, COUNT(moves), NULL, 0, r) == -1);
    }
}

#endif
