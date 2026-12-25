# Hand-written MIPS from soul-re (HASM_1.s, HASM_2.s), recompiled to C at
# build time by tools/hasm2c.py. Regenerated whenever soul-re's assembly or
# the tool changes, so it follows the decomp automatically. The prototype and
# the release share this assembly, so it is one library (rewraithed_hasm)
# linked into both game executables.
#
# Routines with a hand-written C version in port/src/hasm are in HASM_REPLACED:
# only their test recompiles them (port/tests/native/hasm.c).

find_package(Python3 REQUIRED COMPONENTS Interpreter)

# C-callable routines: NAME:ARGS[:ret]
set(HASM_ENTRIES
    DRAW_SplitModel_S:6:ret
)

# Routines that the game has in C (port/src/hasm). The test of the C versions
# compares them with the assembly, as asm_<name>.
set(HASM_REPLACED
    MATH3D_racos_S:1:ret
    RotMatrix:2:void
    RotMatrixZYX:2:void
    RotMatrixX:2:void
    RotMatrixY:2:void
    RotMatrixZ:2:void
    ScaleMatrix:2:ret
    rsin:1:ret
    rcos:1:ret
    G2Quat_ToMatrix_S:2:void
    G2Quat_FromMatrix_S:2:void
    G2Quat_FromEuler_S:2:void
    COLLIDE_IntersectLineAndPlane_S:5:ret
    COLLIDE_NearestPointOnLine_S:4:ret
    COLLIDE_NearestPointOnPlane_S:4:void
    BSP_MarkVisibleLeaves_S:3:void
    VM_ProcessVMObjectList_S:2:void
    VM_ProcessVMObjectSetColor_S:2:void
    DRAW_AnimatedModel_S:5:ret
    DRAW_DisplayPolytopeList_S:6:ret
    PIPE3D_TransformAnimatedInstanceVertices_S:8:ret
)
set(HASM_REPLACED_INTERNAL
    BSP_SphereIntersectsViewVolume_S
    func_80078458
    DRAW_DisplaySubdivPolytope_S
    DRAW_DisplayTFace_S
)

# Routines only called from other hand-written routines
set(HASM_INTERNAL
    DRAW_MFace3_S
)

set(_hasm1 "${SOULRE_DIR}/src/Game/HASM_1.s")
set(_hasm2 "${SOULRE_DIR}/src/Game/HASM_2.s")
set(HASM_SOURCES "${_hasm1}" "${_hasm2}")
set(HASM_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/hasm_recomp.c")

set(_hasm_args --gte "${SOULRE_DIR}/include/gte_macros.s" --out "${HASM_OUTPUT}")
foreach(_e IN LISTS HASM_ENTRIES)
    list(APPEND _hasm_args --entry ${_e})
endforeach()
foreach(_f IN LISTS HASM_INTERNAL)
    list(APPEND _hasm_args --func ${_f})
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

# The assembly of HASM_REPLACED, for the test. The games do not link it.
set(HASM_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/generated/hasm_reference.c")
set(_reference_args --gte "${SOULRE_DIR}/include/gte_macros.s" --out "${HASM_REFERENCE}" --extern MATH3D_FastSqrt:1
    --extern DRAW_Zclip_subdiv:3)
foreach(_e IN LISTS HASM_REPLACED)
    string(REGEX REPLACE ":.*" "" _name "${_e}")
    list(APPEND _reference_args --entry "${_e}:asm_${_name}")
endforeach()
foreach(_f IN LISTS HASM_REPLACED_INTERNAL)
    list(APPEND _reference_args --func ${_f})
endforeach()
add_custom_command(
    OUTPUT "${HASM_REFERENCE}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated"
    COMMAND Python3::Interpreter -I "${CMAKE_CURRENT_SOURCE_DIR}/tools/hasm2c.py" ${_reference_args} "${_hasm1}" "${_hasm2}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/tools/hasm2c.py" "${_hasm1}" "${_hasm2}" "${SOULRE_DIR}/include/gte_macros.s"
    COMMENT "Recompiling the replaced MIPS routines for their test"
    VERBATIM
)
set_source_files_properties("${HASM_REFERENCE}" PROPERTIES COMPILE_DEFINITIONS PORT_NATIVE GENERATED TRUE)
add_library(rewraithed_hasm_reference STATIC EXCLUDE_FROM_ALL "${HASM_REFERENCE}")
target_link_libraries(rewraithed_hasm_reference PUBLIC psycross)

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
