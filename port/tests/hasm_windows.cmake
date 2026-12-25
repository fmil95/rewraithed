# The comparison of port/src/hasm with the assembly, for Windows. Linux builds it
# with the other tests (CMakeLists.txt). Not part of the default build:
#   cmake --build build --config Release --target test_hasm
set(_hasm_test "${PORT_DIR}/tests/native/hasm.c" "${PORT_DIR}/src/hasm/hasm_math.c"
    "${PORT_DIR}/src/hasm/hasm_quat.c" "${PORT_DIR}/src/hasm/hasm_collide.c"
    "${PORT_DIR}/src/hasm/hasm_bsp.c" "${PORT_DIR}/src/hasm/hasm_vm.c"
    "${PORT_DIR}/src/hasm/hasm_transform.c" "${PORT_DIR}/src/hasm/hasm_draw_model.c"
    "${PORT_DIR}/src/hasm/hasm_terrain.c" "${PORT_DIR}/src/hasm/hasm_polygon.c"
    "${PORT_DIR}/src/hasm/hasm_split_model.c")
get_target_property(_sources rewraithed SOURCES)
foreach(_source IN LISTS _sources)
    if(_source MATCHES "/Game/(VM|MATH3D)[.]c$")       # the sine table and MATH3D_FastSqrt
        list(APPEND _hasm_test "${_source}")
    endif()
endforeach()
add_executable(test_hasm EXCLUDE_FROM_ALL ${_hasm_test})
target_include_directories(test_hasm PRIVATE "$<TARGET_PROPERTY:rewraithed,INCLUDE_DIRECTORIES>")
target_compile_definitions(test_hasm PRIVATE "$<TARGET_PROPERTY:rewraithed,COMPILE_DEFINITIONS>")
target_compile_options(test_hasm PRIVATE "$<TARGET_PROPERTY:rewraithed,COMPILE_OPTIONS>")
target_link_libraries(test_hasm PRIVATE rewraithed_hasm_reference psycross SDL2::SDL2-static)
# the addresses of textures are above 2 GB
target_link_options(test_hasm PRIVATE /LARGEADDRESSAWARE)
