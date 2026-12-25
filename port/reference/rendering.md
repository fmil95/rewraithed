# Rendering: known bugs, old patches and seams

What the rewrite of the game's hand-written assembly in C (`port/src/hasm`) brought
to light. Each entry says how sure it is:

- **Confirmed**: the code does this, and `port/tests/native/hasm.c` compares it with
  the assembly, or the source shows it directly.
- **Suspected**: follows from reading the code. Nobody has seen it in the game yet.

## 1. Is all the rendering in C?

Yes. No game executable contains recompiled assembly any more.

| Part | Where |
| --- | --- |
| Hand-written in the original: terrain, characters, cut models, vertex objects, BSP visibility, matrices, quaternions | `port/src/hasm` |
| The rest: near clip, effects, shadows, lights, `PIPE3D.c`, `FX.c` | soul-re's decompiled C, with the changes in `port/fixups.cmake` |
| GTE instructions, and the GPU | PsyCross (C++), with fixups |
| PsyQ's maths library | PsyCross and `port/src/psyq_extra.c`, see section 3 |

- `ApplyMatrix_S` is the only maths or rendering routine in `HASM_1.s` and `HASM_2.s`
  without a C version in the game. The game never calls it. There is a translation in
  `port/reference/hasm`.
- `tools/hasm2c.py` still recompiles the assembly, but only as the reference of the
  test. It would also recompile the maths library if its disassembly were there.

## 2. Bugs of the original

### Kept, so that the game looks and plays the same

| Routine | What happens | Effect |
| --- | --- | --- |
| `DRAW_AnimatedModel_S` | An untextured Gouraud face with lit corners uses its vertex numbers as the first corner's colour. The register was reused. | Wrong colour in one corner |
| `PIPE3D_TransformAnimatedInstanceVertices_S` | Vertices go in threes. If two are left over in a bone, the fog of a fading model is worked out for the first only. The second one has the fog of its own depth. | Slightly wrong colour of single vertices while a model fades |
| `VM_ProcessVMObjectList_S`, `VM_ProcessVMObjectSetColor_S` | The BSP tree's number counts in fours, not in trees, so the water level is right for tree 0 only. | Vertex objects under water in other trees can use the wrong height |
| `DRAW_SplitModel_S` | Untextured Gouraud faces have no normal for corner 1. | That corner only has the ambient light |
| `DRAW_SplitModel_S` | Corners made by the cut take the light of one end of the edge, not a mix. | The light jumps at the cut |
| `DRAW_SplitModel_S` | With two corners above the plane, the part below differs by which corner is alone: one case has another light, and one is semi-transparent. | Uneven look just under the surface |
| `COLLIDE_NearestPointOnLine_S` | For a line shorter than about 64 units it does not divide, and returns leftovers of its registers. | Wrong nearest point. Used by collision with triangle edges and by the camera |

All are **confirmed**. To fix one, change the C and make the test expect the difference,
as `clear_differences` does.

### Fixed

| Where | Bug |
| --- | --- |
| `DRAW_SplitModel_S` | Untextured Gouraud faces in fog never got their corner positions, so they were drawn with old ones. The C writes them. This is the only intended difference from the assembly's picture. |
| `DRAW.c`, Raziel's shadow | Triangles of the shadow could sort behind the floor (fixup). |
| `COLLIDE_FindCollisionFaceNormal` | Wrote 6 bytes into a 4-byte variable (fixup). |
| Push blocks | A signed distance was divided by an unsigned time: stacked blocks fell through the floor on a plane shift (fixup). |
| Many | Reads through `NULL`, harmless on the PSX, where address 0 holds zeros. Each has a comment in `port/fixups.cmake`; the C versions use `hasm_input`. |

### Terrain and near clip, not fixed

1. **Fog of divided faces (confirmed).** `draw_part` fogs all three corners of a part
   with one value, that of its last corner. `draw_whole` has one for each corner. The
   parts of a face, and its neighbours, so can have a step in colour along their edges.
2. **No fog on clipped parts (confirmed).** A part that goes to `DRAW_Zclip_subdiv`
   goes with its colours from before the fog. It only shows where fog reaches a face
   that crosses the camera or is too large for the PSX's GPU.
3. **Clipped parts lose `sortPush` (confirmed).** The clip sorts by depth only, so a
   face that is pushed back or forward can change its order when the camera is near.
4. **Two roundings of the same middle (confirmed).** `draw_divided` halves with `>> 1`
   (down), and the clip with `/ 2` (towards zero). For odd negative sums they are one
   unit apart. See section 5.
5. **Large faces can vanish (suspected).** If a vertex behind the camera turns a face
   around, `draw_face` keeps it only while its *first* vertex is within 0x800. A long
   floor with a far first vertex is dropped.
6. **A thin part ends its face (suspected).** If one part of a divided face has no area
   after rounding, `draw_divided` returns, and leaves out the other parts and slivers.
7. **Texture offsets are signed (confirmed, no known level).** `TFace.textoff` is
   unsigned, but is read as signed. Past 2,730 textures in a level the address is
   wrong. This matters for edited levels.
8. **Room for polygons (suspected).** Each BSP leaf needs only 0xC00 free bytes, for any
   number of faces. A full leaf of divided faces can need more, and write past the end
   of the pool.

## 3. The missing PsyQ maths library

`cmake/Hasm.cmake` can recompile the game's own copy of PsyQ's `libgte`. It looks for
soul-re's splat output in `soul-re/asm/lib/libgte`, which is not in its git tree.
Without it CMake warns, sets `PORT_GAME_LIBGTE` to 0, and the game uses PsyCross's
versions. **Nobody has compared those with the originals**, so this is a risk and not a
list of visible faults.

| Function | State |
| --- | --- |
| `RotMatrix`, `RotMatrixX/Y/Z`, `RotMatrixZYX`, `ScaleMatrix`, `rsin`, `rcos` | Safe: from the game's own assembly, in C and tested. PsyCross's `ScaleMatrix` scales rows where PsyQ's scales columns. |
| `MulMatrix`, `MulMatrix2` | Was wrong: they also overwrote the translation with whatever was on the stack, and push blocks vanished. Fixed (fixup). |
| `CompMatrix` | Marked `UNTESTED` in PsyCross. It joins most models' matrices with the camera's. It cuts the second translation to 16 bits. **Compare this one first.** |
| `InitGeom` | Suspected: it starts the fog with a `DQB` of 340, where PsyCross's own `SetFogNear` uses 20971520. The game sets the fog itself afterwards. |
| `SetFogNearFar` | Not compared. It does nothing if near and far are less than 100 apart, and so keeps the fog from before. |
| `MulMatrix0`, `ApplyMatrix`, `ApplyMatrixSV`, `ApplyMatrixLV`, `ratan2` | PsyCross says they follow PsyQ. Not compared. |
| `TransposeMatrix`, `LoadAverageShort12`, `LoadAverageCol` | Our own, in `psyq_extra.c`. Not compared. |
| `RotTrans`, `TransMatrix`, `PushMatrix`, `PopMatrix`, the `Set...` functions | Simple register or memory copies. Low risk. |

To close the gap:

1. Take `SLUS_007.08` from the disc, and run splat on it in soul-re (`make split-exe`
   for the July 14 prototype, `make split-retail` for retail).
2. Retail's output goes to `soul-re/retail/asm`, where `LIBGTE_ASM_DIR` does not look.
   Point it there.
3. Do not ship the recompiled code. Compare it with the C in a test like that of
   `port/src/hasm`, then fix what differs. `PushMatrix`, `PopMatrix`, `InitGeom`,
   `SetFogNearFar` and `ratan2` use the library's data, and need a separate check.

## 4. The patches over the recompiled assembly

There is **nothing to reapply**: all of them are part of the C now. This is what has to
survive if somebody replaces or rewrites those files. Search for the names.

| Old patch | What for | Now |
| --- | --- | --- |
| Call at `.L8002711C` in `HASM_1.s` (`DRAW_DisplayPolytopeList_S`) | The light of the Reaver's projectiles and embers on terrain | `port_qol_projectile_terrain_light`, called by `find_light` in `hasm_terrain.c` |
| `mtc2 $t7, $14` turned into `lwc2 $14, 0x0($t1)` in `DRAW_AnimatedModel_S` | PGXP could not follow a model's third corner | `port_pgxp_load`, called by `load_corner` in `hasm_draw_model.c` |
| Call at `.L800786F8` in `HASM_2.s` (vertex objects) | `-uncut`: the light of the time of day | `port_daylight_vertex`, called in `hasm_vm.c` |

The converter itself also did three things:

| In `tools/hasm2c.py` | Now |
| --- | --- |
| Read `NULL` as zeros | `hasm_input` in `hasm_math.h`. Any new routine that takes pointers needs it. |
| Reported each `swc2` and `lwc2` of a position to PGXP | The `gte_stsxy` macros (`port/include/port/gte_compat.h`). Store positions with `gte_stsxy3`, not with `MFC2(12)`, or that polygon loses PGXP. |
| Exported PsyQ's names as `port_<name>` | `port/include/port/libgte_game.h` |

These are still text patches, and are **not** part of the C versions. CMake warns if one
no longer applies:

- `DRAW.c`: `port_pgxp_clip` and `port_pgxp_swap` in the near clip, and the shadow's order.
- `LIGHT3D.c`: `port_qol_nearest_light`, the Reaver's light on characters.
- `PIPE3D.c`: `port_frame30`, the speed of animated textures.
- `LIBGTE.C` (PsyCross): `MulMatrix` and `MulMatrix2`.

The Dreamcast models take paths of their own (`hasm_is_port_model`): no culling, and a depth
buffer. `test_hasm` does not cover those.

After a change run `test_hasm`. It covers the calls for the Reaver's light and the time of day
with stand-ins, but not what `qol.c` and `uncut_daylight.c` do in them, nor PGXP. Check
those in the game.

## 5. Seams and cracks

`pillars9` has a seam in the floor and a patch of fog with a visible edge. Release 0.99w,
from before the C versions, has them too, so the rewrite did not cause them. The causes
below are in the code. **Which of them makes each fault in `pillars9` is not proven.**

### Why they are there

A face is divided in four when it is near (a vertex within 640), large on the screen, or
crosses the camera's plane, as the PSX could not draw large textures straight. Its
neighbour may stay whole. The two then share an edge that has an extra corner on one
side only.

1. **The middle is not on the edge.** Vertices are whole units, so the middle is up to
   half a unit off. On the screen that is `0.5 * 320 / depth`: one PSX pixel at the near
   plane (160), a quarter of one at 640. A PSX pixel is four lines at 960 lines, so a
   crack that was barely visible on the PSX is clear now.
2. **The slivers do not cover everything.** The original hides the cracks with three thin
   triangles behind each divided face. The near clip divides again, into quarters, and
   has none. A face that stops early (bug 6) has none either.
3. **The clip rounds the other way** (bug 4), so the same middle can be in two places.
4. **PGXP's own filling is limited.** Its first pass (`port_pgxp_pass`) draws the edges of
   polygons to fill gaps, but one real pixel wide, and only for opaque polygons. Distant
   terrain in fog is a blended texture over a layer of fog, so only the fog's edges are
   drawn there, and a gap shows as a line in the fog's colour.
5. **Steps in colour look like seams.** Bugs 1 and 2 make them without any gap. They fit
   the patch of fog best.

### How to fix them

All of this can be done in C now. Smallest and safest first:

| Step | Change | Fixes | Risk |
| --- | --- | --- | --- |
| A | In `draw_part`, fog each corner by its own depth (three `gte_rtps`, as `draw_face` does), also before the near clip | Colour steps | Low |
| B | Round the clip's middles down, as `draw_divided` does | Cracks beside clipped faces | Low |
| C | With PGXP on, give the middle corners their exact position. A new `port_pgxp_middle` would halve the edge without rounding, as `port_pgxp_clip` already does for clipped corners | Most cracks with PGXP on | Medium: also needed in the near clip |
| D | Always draw the slivers, and add them to the near clip's parts | Cracks with PGXP off | Medium: more polygons, see bug 8 |
| E | With PGXP on, do not divide at all. Its textures are already straight. Only faces that cross the camera would be clipped | The cause itself, for PGXP | High: the parts also sort one by one, so large floors could cover objects. PGXP's limit of 1024 pixels would have to go |

Recommended: **A and B, then C.** Look at `pillars9` after each one, as that also shows
which cause it was. D is for those who play with PGXP off. E is an experiment.

Each step changes the picture on purpose, and `test_hasm` requires the assembly's. Put
the changes behind a setting or a flag that the test leaves off, so that it still guards
everything else.
