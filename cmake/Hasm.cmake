# Hand-written MIPS from soul-re (HASM_1.s, HASM_2.s), recompiled to C at
# build time by tools/hasm2c.py. Regenerated whenever soul-re's assembly or
# the tool changes, so it follows the decomp automatically. The prototype and
# the release share this assembly, so it is one library (rewraithed_hasm)
# linked into both game executables.
#
# Routines with a hand-written C version in port/src/hasm are not listed here.

find_package(Python3 REQUIRED COMPONENTS Interpreter)

# C-callable routines: NAME:ARGS[:ret]
set(HASM_ENTRIES
    # maths and collision
    MATH3D_racos_S:1:ret
    RotMatrixZYX:2:ret
    # libgte routines the game carries in its own assembly. PsyCross has its
    # own versions under the same names (and ScaleMatrix scales rows where
    # PsyQ scales columns), so these are exported as port_<name> and the game
    # is routed to them by port/include/port/libgte_game.h.
    RotMatrix:2:ret:port_RotMatrix
    RotMatrixX:2:ret:port_RotMatrixX
    RotMatrixY:2:ret:port_RotMatrixY
    RotMatrixZ:2:ret:port_RotMatrixZ
    ScaleMatrix:2:ret:port_ScaleMatrix
    rsin:1:ret:port_rsin
    rcos:1:ret:port_rcos
    G2Quat_ToMatrix_S:2
    G2Quat_FromMatrix_S:2
    G2Quat_FromEuler_S:2
    COLLIDE_IntersectLineAndPlane_S:5:ret
    COLLIDE_NearestPointOnLine_S:4:ret
    COLLIDE_NearestPointOnPlane_S:4
    # rendering
    DRAW_DisplayPolytopeList_S:6:ret
    BSP_MarkVisibleLeaves_S:3
    DRAW_AnimatedModel_S:5:ret
    PIPE3D_TransformAnimatedInstanceVertices_S:8:ret
    DRAW_SplitModel_S:6:ret
    VM_ProcessVMObjectList_S:2
    VM_ProcessVMObjectSetColor_S:2
)

# Routines only called from other hand-written routines.
set(HASM_INTERNAL
    DRAW_DisplaySubdivPolytope_S
    DRAW_DisplayTFace_S
    DRAW_MFace3_S
    BSP_SphereIntersectsViewVolume_S
    func_80078458
)

# C functions the assembly calls: NAME:ARGS
set(HASM_EXTERNS
    DRAW_Zclip_subdiv:3
    MATH3D_FastSqrt:1
    port_qol_projectile_terrain_light:3
    port_daylight_vertex:2
)

# Terrain uses one dynamic light per BSP leaf. Check the Reaver
# projectile and ember lights alongside the native light in scratchpad.
set(_hasm1 "${SOULRE_DIR}/src/Game/HASM_1.s")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_hasm1}")
file(READ "${_hasm1}" _hasm1_text)
set(_terrain_light_draw [=[    addu       $a0, $s0, $zero
    addu       $a1, $s6, $zero
    jal        DRAW_DisplaySubdivPolytope_S]=])
set(_terrain_light_anchor "  .L8002711C:\n${_terrain_light_draw}")
set(_terrain_light_hook [=[    addu       $a0, $v1, $zero
    addu       $a1, $s2, $zero
    jal        port_qol_projectile_terrain_light
    addiu      $a2, $s5, 0x18]=])
string(FIND "${_hasm1_text}" "${_terrain_light_anchor}" _terrain_light_pos)
if(_terrain_light_pos EQUAL -1)
    message(FATAL_ERROR "Could not locate the terrain light hook in HASM_1.s")
endif()
string(REPLACE "${_terrain_light_anchor}"
    "  .L8002711C:\n${_terrain_light_hook}\n${_terrain_light_draw}"
    _hasm1_text "${_hasm1_text}")

# PGXP follows `lwc2` from the vertex pool to the GTE. The assembly loads the third
# corner of a model's face through a CPU register, where PGXP cannot follow it.
set(_model_corner "    mtc2       $t7, $14\n")
string(FIND "${_hasm1_text}" "${_model_corner}" _model_corner_pos)
if(_model_corner_pos EQUAL -1)
    message(FATAL_ERROR "Could not locate the model corner in HASM_1.s")
endif()
string(REPLACE "${_model_corner}" "    lwc2       $14, 0x0($t1)\n" _hasm1_text "${_hasm1_text}")
set(_hasm1_patched "${CMAKE_CURRENT_BINARY_DIR}/generated/HASM_1.s")
file(CONFIGURE OUTPUT "${_hasm1_patched}" CONTENT "${_hasm1_text}" @ONLY)

# -uncut: each colour that a vertex object writes gets the light of the time of
# day (port/src/uncut_daylight.c).
set(_hasm2 "${SOULRE_DIR}/src/Game/HASM_2.s")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_hasm2}")
file(READ "${_hasm2}" _hasm2_text)
set(_vertex_color [=[  .L800786F8:
    sb         $t5, 0x9($t3)
    sb         $t6, 0xA($t3)
]=])
string(FIND "${_hasm2_text}" "${_vertex_color}" _vertex_color_pos)
if(_vertex_color_pos EQUAL -1)
    message(FATAL_ERROR "Could not locate the vertex object colour hook in HASM_2.s")
endif()
string(REPLACE "${_vertex_color}"
    "${_vertex_color}    addu       $a0, $s7, $zero\n    jal        port_daylight_vertex\n    addu       $a1, $t3, $zero\n"
    _hasm2_text "${_hasm2_text}")
set(_hasm2_patched "${CMAKE_CURRENT_BINARY_DIR}/generated/HASM_2.s")
file(CONFIGURE OUTPUT "${_hasm2_patched}" CONTENT "${_hasm2_text}" @ONLY)

set(HASM_SOURCES "${_hasm1_patched}" "${_hasm2_patched}")
set(HASM_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/hasm_recomp.c")

set(_hasm_args --gte "${SOULRE_DIR}/include/gte_macros.s" --out "${HASM_OUTPUT}")
foreach(_e IN LISTS HASM_ENTRIES)
    list(APPEND _hasm_args --entry ${_e})
endforeach()
foreach(_f IN LISTS HASM_INTERNAL)
    list(APPEND _hasm_args --func ${_f})
endforeach()
foreach(_x IN LISTS HASM_EXTERNS)
    list(APPEND _hasm_args --extern ${_x})
endforeach()

add_custom_command(
    OUTPUT "${HASM_OUTPUT}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated"
    COMMAND Python3::Interpreter -I "${CMAKE_CURRENT_SOURCE_DIR}/tools/hasm2c.py" ${_hasm_args} ${HASM_SOURCES}
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tools/hasm2c.py" ${HASM_SOURCES} "${SOULRE_DIR}/include/gte_macros.s"
    COMMENT "Recompiling soul-re hand-written MIPS to C"
    VERBATIM
)

# Standalone C: no game prefix.
set_source_files_properties("${HASM_OUTPUT}" PROPERTIES COMPILE_DEFINITIONS PORT_NATIVE GENERATED TRUE)

# --- the PsyQ libgte routines linked into the executable ----------------------
# soul-re's splat output (asm/lib/libgte, not part of its git tree) holds the
# original library code. When present, the pure GTE routines are recompiled
# from it and the game uses them (as port_<name>, port/include/port/libgte_game.h)
# instead of PsyCross's reimplementations. Routines that need the library's
# own data (PushMatrix/PopMatrix, InitGeom, SetFogNearFar, ratan2) stay with
# PsyCross.
set(LIBGTE_ASM_DIR "${SOULRE_DIR}/asm/lib/libgte")
set(LIBGTE_ENTRIES
    TransposeMatrix:2:ret
    LoadAverageShort12:5
    LoadAverageCol:5
    MulMatrix0:3:ret
    MulMatrix2:2:ret
    CompMatrix:3:ret
    ApplyMatrix:3:ret
    ApplyMatrixSV:3:ret
    ApplyMatrixLV:3:ret
    TransMatrix:2:ret
    RotTrans:3:ret
    SetRotMatrix:1
    SetLightMatrix:1
    SetColorMatrix:1
    SetTransMatrix:1
    SetDQA:1
    SetDQB:1
    SetBackColor:3
    SetFarColor:3
    SetGeomOffset:2
    SetGeomScreen:1
)

set(LIBGTE_OUTPUT "")
file(GLOB LIBGTE_SOURCES "${LIBGTE_ASM_DIR}/*.s")
if(LIBGTE_SOURCES)
    set(LIBGTE_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/libgte_recomp.c")
    set(_libgte_args --gte "${SOULRE_DIR}/include/gte_macros.s" --out "${LIBGTE_OUTPUT}")
    foreach(_e IN LISTS LIBGTE_ENTRIES)
        string(REGEX REPLACE ":.*" "" _name "${_e}")
        if(_e MATCHES ":ret$")
            list(APPEND _libgte_args --entry "${_e}:port_${_name}")
        else()
            list(APPEND _libgte_args --entry "${_e}:void:port_${_name}")
        endif()
    endforeach()

    add_custom_command(
        OUTPUT "${LIBGTE_OUTPUT}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated"
        COMMAND Python3::Interpreter -I "${CMAKE_CURRENT_SOURCE_DIR}/tools/hasm2c.py" ${_libgte_args} ${LIBGTE_SOURCES}
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tools/hasm2c.py" ${LIBGTE_SOURCES} "${SOULRE_DIR}/include/gte_macros.s"
        COMMENT "Recompiling the game's PsyQ libgte routines to C"
        VERBATIM
    )
    set_source_files_properties("${LIBGTE_OUTPUT}" PROPERTIES COMPILE_DEFINITIONS PORT_NATIVE GENERATED TRUE)
    set(PORT_GAME_LIBGTE 1)
    message(STATUS "rewraithed: using the game's own libgte routines from ${LIBGTE_ASM_DIR}")
else()
    set(PORT_GAME_LIBGTE 0)
    message(WARNING "rewraithed: ${LIBGTE_ASM_DIR} not found (run splat in soul-re); using PsyCross's libgte, which differs from PsyQ in places")
endif()

add_library(rewraithed_hasm STATIC "${HASM_OUTPUT}" ${LIBGTE_OUTPUT})
target_link_libraries(rewraithed_hasm PUBLIC psycross)
