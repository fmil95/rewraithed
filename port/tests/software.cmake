# The Software renderer, on Windows too (CMakeLists.txt there). Not part of the
# default build:
#   cmake --build build --config Release --target test_software
add_executable(test_software EXCLUDE_FROM_ALL "${PORT_DIR}/tests/native/software.cpp")
target_include_directories(test_software PRIVATE "${PORT_DIR}/include")
target_link_libraries(test_software PRIVATE psycross)
if(MSVC)
    # the addresses of textures are above 2 GB, and SDL's own main is not used
    target_link_options(test_software PRIVATE /LARGEADDRESSAWARE)
endif()
