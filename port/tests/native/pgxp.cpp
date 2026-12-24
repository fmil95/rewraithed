/*
 * PGXP from the GTE to the shader. The test runs the game's own terrain and model
 * renderers (HASM_1.s, DRAW.c) and PsyCross's polygon parser. Functions that write
 * down the OpenGL calls replace the driver. corner() does the shader's arithmetic.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <map>
#include <string>
#include <vector>

#include "psx/types.h"
#include "psx/libgte.h"
#include "psx/libgpu.h"
#include "psx/inline_c.h"
#include "port/gte_compat.h"
#include "port/memory_map.h"
#include "port/pgxp.h"

#include "PsyX/common/glad.h"
#include "PsyX/PsyX_globals.h"
#include "PsyX/PsyX_render.h"

#define CHECK(expr) do { \
    if (!(expr)) { \
        fprintf(stderr, "%s (%d): %s\n", testName, __LINE__, #expr); \
        exit(1); \
    } \
} while (0)

#define NEAR(a, b, by) (fabs((double)(a) - (double)(b)) < (by))

typedef unsigned char byte;

extern "C" {
extern DISPENV activeDispEnv;
extern DRAWENV activeDrawEnv;
void ClearSplits();
void DrawAllSplits();
void ParsePrimitivesLinkedList(u_long *p, int singlePrimitive);

int DRAW_AnimatedModel_S(void *model, void *poolVertex, void *primPool, void *ot, void *vertexColor);
int test_near_clip(SVECTOR *v, void *prim, void *ot);     /* pgxp_clip.c */
extern char *_scratchData;
int DRAW_DisplayPolytopeList_S(void *polytopeList, void *terrain, void *camera, void *primPool, void *ot, void *globalOffset);

/* the game's data that the assembly reads */
int depthQFogFar = 0x7000;
int depthQFogStart, depthQBlendStart, depthQBackColor, depthQPTable, modelFadeValue, SpecialFogClut;
int gameTrackerX[4096], gNormalList[512];
int port_qol_projectile_terrain_light(int, int, int) { return 0; }
int port_feedback_allowed(void) { return 0; }
}

int GR_InitialisePSX();
extern GrVertex g_vertexBuffer[];
extern int g_vertexIndex;

static const char *testName;

/* --- the OpenGL calls ------------------------------------------------------ */

struct Slot
{
    bool on;
    int size, stride;
    GLenum type;
    size_t offset;
    GLuint buffer;
};

struct Draw
{
    int first, count;
    GLenum mode;
    std::vector<byte> vertices, exact;      /* the buffers of slots a_position and a_zw */
    Slot position, zw;
};

static std::map<GLuint, std::map<std::string, GLuint> > boundNames;
static std::map<GLuint, std::vector<byte> > buffers;
static std::map<GLuint, std::map<GLuint, Slot> > arrays;
static std::vector<Draw> draws;
static std::vector<std::string> shaders;
static GLuint nextId = 1, arrayBuffer, vertexArray;
static GLenum polygonMode = GL_FILL;
static int zwCalls;

static int nothing() { return 0; }
static GLuint newId() { return nextId++; }
static GLuint newShader(GLenum) { return nextId++; }
static void newIds(GLsizei n, GLuint *ids) { while (n--) *ids++ = nextId++; }
static const GLubyte *getString(GLenum) { return (const GLubyte *)"3.1"; }
static const GLubyte *getStringi(GLenum, GLuint) { return (const GLubyte *)""; }
static void isTrue(GLuint, GLenum, GLint *v) { *v = GL_TRUE; }
static void log0(GLuint, GLsizei, GLsizei *, GLchar *s) { *s = 0; }
static void bindName(GLuint p, GLuint slot, const GLchar *name) { boundNames[p][name] = slot; }
static void bindArray(GLuint a) { vertexArray = a; }
static void setMode(GLenum, GLenum mode) { polygonMode = mode; }
static void enable(GLuint s) { arrays[vertexArray][s].on = true; zwCalls += (s == a_zw); }
static void disable(GLuint s) { arrays[vertexArray][s].on = false; zwCalls += (s == a_zw); }

static void getInteger(GLenum name, GLint *v)
{
    *v = (name == GL_ARRAY_BUFFER_BINDING) ? arrayBuffer : (name == GL_NUM_EXTENSIONS);
}

static void bindBuffer(GLenum target, GLuint b)
{
    if (target == GL_ARRAY_BUFFER)
    {
        arrayBuffer = b;
    }
}

static void bufferData(GLenum target, GLsizeiptr size, const void *data, GLenum)
{
    if (target == GL_ARRAY_BUFFER)
    {
        buffers[arrayBuffer].assign(size, 0xCD);
        if (data) memcpy(buffers[arrayBuffer].data(), data, size);
    }
}

static void bufferSubData(GLenum target, GLintptr at, GLsizeiptr size, const void *data)
{
    if (target == GL_ARRAY_BUFFER)
    {
        memcpy(buffers[arrayBuffer].data() + at, data, size);
    }
}

static void pointer(GLuint s, GLint size, GLenum type, GLboolean, GLsizei stride, const void *offset)
{
    Slot to = {arrays[vertexArray][s].on, size, stride, type, (size_t)offset, arrayBuffer};

    arrays[vertexArray][s] = to;
    zwCalls += (s == a_zw);
}

static void source(GLuint, GLsizei n, const GLchar *const *text, const GLint *)
{
    std::string all;

    while (n--) all += *text++;
    shaders.push_back(all);
}

static void drawArrays(GLenum, GLint first, GLsizei count)
{
    std::map<GLuint, Slot> &a = arrays[vertexArray];
    Draw d = {first, count, polygonMode, buffers[a[a_position].buffer], buffers[a[a_zw].buffer], a[a_position], a[a_zw]};

    draws.push_back(d);
}

static void *loader(const char *name)
{
    static const struct { const char *name; void *function; } recorded[] = {
        {"glGetString", (void *)getString}, {"glGetStringi", (void *)getStringi}, {"glGetIntegerv", (void *)getInteger},
        {"glCreateProgram", (void *)newId}, {"glCreateShader", (void *)newShader}, {"glShaderSource", (void *)source},
        {"glGetShaderiv", (void *)isTrue}, {"glGetProgramiv", (void *)isTrue}, {"glGetShaderInfoLog", (void *)log0},
        {"glGetProgramInfoLog", (void *)log0}, {"glBindAttribLocation", (void *)bindName}, {"glGenBuffers", (void *)newIds},
        {"glGenVertexArrays", (void *)newIds}, {"glGenTextures", (void *)newIds}, {"glGenFramebuffers", (void *)newIds},
        {"glBindBuffer", (void *)bindBuffer}, {"glBufferData", (void *)bufferData}, {"glBufferSubData", (void *)bufferSubData},
        {"glBindVertexArray", (void *)bindArray}, {"glEnableVertexAttribArray", (void *)enable},
        {"glDisableVertexAttribArray", (void *)disable}, {"glVertexAttribPointer", (void *)pointer},
        {"glDrawArrays", (void *)drawArrays}, {"glPolygonMode", (void *)setMode},
    };

    for (size_t i = 0; i < sizeof(recorded) / sizeof(recorded[0]); i++)
    {
        if (strcmp(recorded[i].name, name) == 0) return recorded[i].function;
    }

    return (void *)nothing;
}

/* --- the scene -------------------------------------------------------------- */

/* the parts of the PSX RAM view that the game would use */
#define RAM(offset) ((u_int *)(PORT_PSX_RAM + (offset)))
#define PRIMS RAM(0x10000)
#define POOL  RAM(0x20000)
#define OT    RAM(0x30000)

struct Corner
{
    double x, y, z;     /* PSX pixels, and the depth */
    bool exact;
};

/* One vertex as the shader places it: a_zw when its z is above 0, else the whole
 * pixels. A slot that is off reads (0, 0, 0, 1). */
static Corner corner(const Draw &d, int i)
{
    const byte *v = &d.vertices[d.position.offset + (d.first + i) * d.position.stride];
    Corner c = {(double)((const short *)v)[0], (double)((const short *)v)[1], 1.0, false};

    if (d.zw.on)
    {
        CHECK((d.zw.size == 3) && (d.zw.type == GL_FLOAT));
        CHECK(d.zw.offset + (d.first + i + 1) * d.zw.stride <= d.exact.size());
        const float *f = (const float *)&d.exact[d.zw.offset + (d.first + i) * d.zw.stride];

        if (f[2] > 0.0f)
        {
            c.x = f[0] / f[2];
            c.y = f[1] / f[2];
            c.z = f[2];
            c.exact = true;
        }
    }

    return c;
}

/* The camera at the origin, no rotation. Depth: 400 + 0.9 * vz */
static void camera(void)
{
    CTC2(4096, 0);
    CTC2(0, 1);
    CTC2(4096, 2);
    CTC2(0, 3);
    CTC2(3686, 4);
    CTC2(0, 5);
    CTC2(0, 6);
    CTC2(400, 7);
    CTC2(256 << 16, 24);
    CTC2(120 << 16, 25);
    CTC2(320, 26);
}

static double depth(const SVECTOR &v) { return 400.0 + v.vz * 3686.0 / 4096.0; }

/* the GTE's own limits: the depth is half of H (320) or more, x and y have 11 bits */
static double limit(double at) { return fmin(fmax(at, -1024.0), 1023.0); }

static Corner exact(double vx, double vy, double z)
{
    z = fmax(z, 160.0);
    Corner c = {limit(256.0 + 320.0 * vx / z), limit(120.0 + 320.0 * vy / z), z, true};

    return c;
}

static bool matches(const Corner &c, const Corner &at)
{
    return c.exact && NEAR(c.x, at.x, 0.01) && NEAR(c.y, at.y, 0.01) && NEAR(c.z / at.z, 1.0, 0.0001);
}

static bool matches(const Corner &c, const SVECTOR &v)
{
    return matches(c, exact(v.vx, v.vy, depth(v)));
}

static void project(const SVECTOR *v)
{
    gte_ldv3(&v[0], &v[1], &v[2]);
    gte_rtpt();
}

static POLY_F3 *triangle(int at, const SVECTOR *v)
{
    POLY_F3 *p = (POLY_F3 *)(PRIMS + at * 16);

    project(v);
    gte_stsxy3(&p->x0, &p->x1, &p->x2);
    p->code = 0x20;

    return p;
}

static void add(void *prim)
{
    ParsePrimitivesLinkedList((u_long *)prim, 1);
}

/* the last draw fills the polygons. The edges come before it */
static const Draw &draw(void)
{
    draws.clear();
    DrawAllSplits();
    CHECK(!draws.empty());
    CHECK(draws.back().mode == GL_FILL);

    return draws.back();
}

static const SVECTOR far1[3] = {{-301, -73, 1, 0}, {-119, 131, 412, 0}, {277, -91, 703, 0}};

/* --- tests ------------------------------------------------------------------ */

/* each input that a shader declares has the slot that the vertex buffer feeds */
static void test_slots(void)
{
    static const struct { const char *name; GLuint slot; } all[] = {
        {"a_position", a_position}, {"a_zw", a_zw}, {"a_texcoord", a_texcoord}, {"a_color", a_color}, {"a_extra", a_extra},
    };

    CHECK(!boundNames.empty());

    for (std::map<GLuint, std::map<std::string, GLuint> >::iterator p = boundNames.begin(); p != boundNames.end(); ++p)
    {
        for (size_t i = 0; i < sizeof(all) / sizeof(all[0]); i++)
        {
            CHECK(p->second.count(all[i].name) == 1);
            CHECK(p->second[all[i].name] == all[i].slot);
        }
    }
}

static size_t shaders_with(const char *text)
{
    size_t found = 0;

    for (size_t i = 0; i < shaders.size(); i++)
    {
        found += (shaders[i].find(text) != std::string::npos);
    }

    return found;
}

/* without an exact position, a corner is where the game put it */
static void test_rounded(void)
{
    CHECK(shaders_with(" : vec4(a_position.xy, 0.0, 1.0));") > 0);
}

/* perspective must not touch the texture page */
static void test_page(void)
{
    CHECK(shaders_with("flat varying vec4 v_page_clut;") == shaders.size());
}

static void test_exact(void)
{
    add(triangle(0, far1));
    const Draw &d = draw();

    CHECK(d.count == 3);
    for (int i = 0; i < 3; i++) CHECK(matches(corner(d, i), far1[i]));
}

/* at the GTE's limits: nearer than it can divide, and far off screen */
static void test_limits(void)
{
    static const SVECTOR v[3] = {{-90, -40, -333, 0}, {230, 20, -249, 0}, {900, 90, -240, 0}};

    add(triangle(0, v));
    const Draw &d = draw();

    for (int i = 0; i < 3; i++) CHECK(matches(corner(d, i), v[i]));
}

/* two vertices on one pixel, one behind the other: each polygon has its own */
static void test_shared_pixel(void)
{
    SVECTOR near1[3], behind[3];

    memcpy(near1, far1, sizeof(near1));
    memcpy(behind, far1, sizeof(behind));
    near1[0].vx = 100, near1[0].vy = 40, near1[0].vz = 0;
    behind[0].vx = 201, behind[0].vy = 81, behind[0].vz = 445;

    POLY_F3 *a = triangle(0, near1), *b = triangle(1, behind);

    CHECK(*(int *)&a->x0 == *(int *)&b->x0);
    add(a);
    add(b);
    const Draw &d = draw();

    CHECK(matches(corner(d, 0), near1[0]));
    CHECK(matches(corner(d, 3), behind[0]));
}

/* The pause menu draws the last polygons again and projects nothing. These frames
 * have more corners in all than an index can count. */
static void test_paused(void)
{
    POLY_F3 *p = triangle(0, far1);

    for (int i = 0; i < 10; i++)
    {
        for (int k = 0; k < 2500; k++) add(p);
        const Draw &d = draw();

        CHECK(matches(corner(d, 0), far1[0]) && matches(corner(d, 7499), far1[2]));
    }
}

/* the game writes a new position over a tracked one */
static void test_stale(void)
{
    POLY_F3 *p = triangle(0, far1);

    p->x1 = 300;
    p->y1 = 17;
    add(p);
    const Draw &d = draw();

    for (int i = 0; i < 3; i++) CHECK(!corner(d, i).exact);
    CHECK((corner(d, 1).x == 300) && (corner(d, 1).y == 17));
}

/* one corner without an exact position: the triangle keeps its whole pixels */
static void test_half(void)
{
    POLY_F3 *p = triangle(0, far1), *copy = (POLY_F3 *)(PRIMS + 16);

    memcpy(copy, p, sizeof(*p));
    project(far1);
    gte_stsxy01(&copy->x0, &copy->x1);
    add(copy);
    const Draw &d = draw();

    for (int i = 0; i < 3; i++) CHECK(!corner(d, i).exact);
}

static void test_quad(void)
{
    static const SVECTOR v[4] = {{-200, -100, 50, 0}, {200, -100, 450, 0}, {-200, 100, 50, 0}, {200, 100, 450, 0}};
    POLY_F4 *p = (POLY_F4 *)PRIMS;
    int used[4] = {0};

    project(v);
    gte_stsxy3(&p->x0, &p->x1, &p->x2);
    gte_ldv0(&v[3]);
    gte_rtps();
    gte_stsxy(&p->x3);
    p->code = 0x28;
    add(p);
    const Draw &d = draw();

    CHECK(d.count == 6);

    for (int i = 0; i < 6; i++)
    {
        int k = 0;

        while ((k < 4) && !matches(corner(d, i), v[k])) k++;
        CHECK(k < 4);
        used[k]++;
    }

    CHECK((used[0] == 1) && (used[1] == 2) && (used[2] == 2) && (used[3] == 1));
}

/* a floor polygon that is too far to split, with the fog before and behind it */
static void test_terrain(void)
{
    struct { short x, y, z, pad; u_int color; } vertex[3];
    struct { u_short v0, v1, v2; byte attr, sort; short pad, texture; } face = {0, 1, 2, 0, 0, 0, 0};
    u_int texture[3] = {0, 0, 0}, leaf[4] = {0, 0, (u_int)&face, 1 | (2 << 16)}, list[2] = {1, (u_int)leaf};
    u_int terrain[16] = {0}, view[32] = {0}, offset[2] = {0};
    SVECTOR v[3];

    memcpy(v, far1, sizeof(v));

    for (int i = 0; i < 3; i++)
    {
        v[i].vz += 700;
        vertex[i].x = v[i].vx, vertex[i].y = v[i].vy, vertex[i].z = v[i].vz, vertex[i].color = 0x34808080;
    }

    terrain[0x1C / 4] = (u_int)vertex;
    terrain[0x34 / 4] = (u_int)texture;
    u_int matrix[8] = {4096, 0, 4096, 0, 3686, 0, 0, 400};
    view[0x60 / 4] = (u_int)matrix;

    for (int fog = 0; fog < 2; fog++)
    {
        u_int pool[3] = {0, (u_int)PRIMS, (u_int)PRIMS + 0x8000};

        memset(PRIMS, 0, 64);
        depthQFogStart = fog ? 0 : 0x7000;
        camera();
        CHECK(DRAW_DisplayPolytopeList_S(list, terrain, view, pool, OT, offset) != (int)PRIMS);
        add(PRIMS);
        const Draw &d = draw();

        CHECK(d.count == 3);
        for (int i = 0; i < 3; i++) CHECK(matches(corner(d, i), v[i]));
    }
}

/* a face of a model gets its corners from the vertex pool */
static void test_model(void)
{
    struct { u_short v0, v1, v2; byte same, flags; u_int color; } face = {0, 1, 2, 0, 0, 0x20808080};
    static const SVECTOR other[3] = {{1, 2, 3, 0}, {40, 50, 60, 0}, {-70, 80, 90, 0}};
    u_int model[8] = {0};

    model[0x10 / 4] = 1;
    model[0x14 / 4] = (u_int)&face;

    /* a small model has its pool on the scratchpad (PIPE3D_InstanceTransformAndDraw) */
    for (int small = 0; small < 2; small++)
    {
        u_int *vertex = small ? (u_int *)(PORT_PSX_SCRATCHPAD + 0x80) : POOL;
        u_int pool[3] = {0, (u_int)PRIMS, (u_int)PRIMS + 0x8000};

        project(far1);
        gte_stsxy3(&vertex[0], &vertex[2], &vertex[4]);
        gte_stsz3(&vertex[1], &vertex[3], &vertex[5]);
        /* the GTE goes on to other vertices */
        project(other);
        CHECK(DRAW_AnimatedModel_S(model, vertex, pool, OT, 0) != (int)PRIMS);
        add(PRIMS);
        const Draw &d = draw();

        CHECK(d.count == 3);
        for (int i = 0; i < 3; i++) CHECK(matches(corner(d, i), far1[i]));
    }
}

/* The game clips terrain at depth 160. One vertex behind it gives four corners, and
 * the last two trade places. Two vertices behind it give three corners. */
static void test_near(void)
{
    static const SVECTOR v[2][3] = {
        {{-60, -40, 100, 0}, {-90, 70, 50, 0}, {80, 10, -399, 0}},
        {{-60, -40, 100, 0}, {-90, 70, -400, 0}, {80, 10, -399, 0}},
    };

    for (int behind = 0; behind < 2; behind++)
    {
        const SVECTOR *t = v[behind];
        Corner at[4];
        int points = 0, used = 0;

        for (int n = 0; n < 3; n++)
        {
            const SVECTOR &a = t[n], &b = t[(n + 1) % 3];
            double za = depth(a), zb = depth(b), part = (160.0 - za) / (zb - za);

            if (za >= 160.0)
            {
                at[points++] = exact(a.vx, a.vy, za);
            }

            if ((za >= 160.0) != (zb >= 160.0))
            {
                at[points++] = exact(a.vx + (b.vx - a.vx) * part, a.vy + (b.vy - a.vy) * part, 160.0);
            }
        }

        CHECK(test_near_clip((SVECTOR *)t, PRIMS, OT) == 1);
        add(PRIMS);
        const Draw &d = draw();

        CHECK(d.count == ((points == 4) ? 6 : 3));

        for (int i = 0; i < d.count; i++)
        {
            Corner c = corner(d, i);
            int k = 0;

            while ((k < points) && !matches(c, at[k])) k++;
            CHECK(k < points);
            used |= 1 << k;
        }

        CHECK(used == (1 << points) - 1);
    }
}

/* only opaque and exact polygons have an edges pass */
static void test_edges(void)
{
    POLY_F3 *flat = triangle(1, far1), *glass = triangle(2, far1);

    flat->x0++;
    glass->code |= 2;
    add(triangle(0, far1));
    add(flat);
    add(glass);
    draw();
    CHECK(draws.size() == 3);
    CHECK((draws[0].mode == GL_LINE) && (draws[0].count == 6));
    CHECK((draws[1].mode == GL_FILL) && (draws[1].count == 6));
    CHECK((draws[2].mode == GL_FILL) && (draws[2].count == 3));

    for (int i = 0; i < 3; i++)
    {
        CHECK(matches(corner(draws[0], i), far1[i]));
        CHECK(corner(draws[0], i + 3).x < -1024.0);
        CHECK(!corner(draws[1], i + 3).exact);
    }
}

/* PGXP off: whole pixels, one draw, and nothing in `a_zw` */
static void test_off(void)
{
    static const GrVertex none = {0};

    g_port_pgxp = 0;
    zwCalls = 0;
    POLY_F3 *p = triangle(0, far1);

    add(p);
    CHECK((g_vertexBuffer[1].x == p->x1) && (g_vertexBuffer[1].y == p->y1));
    CHECK((g_vertexBuffer[1]._p0 == none._p0) && (g_vertexBuffer[1]._p1 == none._p1));
    const Draw &d = draw();

    CHECK(draws.size() == 1);
    CHECK(zwCalls == 0);
    for (int i = 0; i < 3; i++) CHECK(!corner(d, i).exact);

    /* F7: off again after a frame with it on */
    for (int frame = 0; frame < 4; frame++)
    {
        g_port_pgxp = (frame < 2);
        add(triangle(0, far1));
        const Draw &e = draw();

        CHECK(corner(e, 0).exact == (frame < 2));
        CHECK((frame < 2) || (draws.size() == 1));
    }
}

static bool map_at(u_int address, size_t size)
{
    int flags = MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE;

    return mmap((void *)address, size, PROT_READ | PROT_WRITE, flags, -1, 0) != MAP_FAILED;
}

int main(void)
{
    static const struct { const char *name; void (*run)(void); } tests[] = {
        {"slots", test_slots}, {"rounded", test_rounded}, {"page", test_page}, {"exact", test_exact},
        {"limits", test_limits}, {"shared pixel", test_shared_pixel}, {"paused", test_paused}, {"stale", test_stale},
        {"half", test_half}, {"quad", test_quad}, {"terrain", test_terrain}, {"model", test_model},
        {"near", test_near}, {"edges", test_edges}, {"off", test_off},
    };
    int failed = 0;

    if (!map_at(PORT_PSX_RAM, PORT_PSX_RAM_SIZE) || !map_at(PORT_PSX_SCRATCHPAD, 4096))
    {
        perror("PSX memory");
        return 1;
    }

    _scratchData = (char *)PORT_PSX_SCRATCHPAD;

    if (!gladLoadGLLoader(loader))
    {
        fprintf(stderr, "glad\n");
        return 1;
    }

    GR_InitialisePSX();
    activeDispEnv.disp.w = 512;
    activeDispEnv.disp.h = 240;
    activeDrawEnv.clip.w = 512;
    activeDrawEnv.clip.h = 240;
    activeDrawEnv.dfe = 1;
    ClearSplits();

    for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); i++)
    {
        int status = 0;
        pid_t child = fork();

        if (child == 0)
        {
            testName = tests[i].name;
            g_port_pgxp = 1;
            camera();
            tests[i].run();
            _exit(0);
        }

        waitpid(child, &status, 0);

        if (status != 0)
        {
            fprintf(stderr, "FAILED: %s (status %d)\n", tests[i].name, status);
            failed++;
        }
    }

    printf("%d of %d failed\n", failed, (int)(sizeof(tests) / sizeof(tests[0])));

    return failed != 0;
}
