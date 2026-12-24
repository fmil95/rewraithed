# Third-party libraries fetched at configure time and linked statically.
include(FetchContent)

set(FETCHCONTENT_QUIET OFF)

# --- SDL2 -------------------------------------------------------------------
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON  CACHE BOOL "" FORCE)
set(SDL_TEST   OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL2
    URL https://github.com/libsdl-org/SDL/releases/download/release-2.30.9/SDL2-2.30.9.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

# --- OpenAL Soft ------------------------------------------------------------
set(LIBTYPE STATIC CACHE STRING "" FORCE)
set(ALSOFT_UTILS        OFF CACHE BOOL "" FORCE)
set(ALSOFT_EXAMPLES     OFF CACHE BOOL "" FORCE)
set(ALSOFT_TESTS        OFF CACHE BOOL "" FORCE)
set(ALSOFT_INSTALL      OFF CACHE BOOL "" FORCE)
set(ALSOFT_INSTALL_CONFIG    OFF CACHE BOOL "" FORCE)
set(ALSOFT_INSTALL_HRTF_DATA OFF CACHE BOOL "" FORCE)
set(ALSOFT_INSTALL_AMBDEC_PRESETS OFF CACHE BOOL "" FORCE)
set(ALSOFT_INSTALL_EXAMPLES  OFF CACHE BOOL "" FORCE)
set(ALSOFT_INSTALL_UTILS     OFF CACHE BOOL "" FORCE)
FetchContent_Declare(openal
    URL https://github.com/kcat/openal-soft/archive/refs/tags/1.24.1.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

# --- pl_mpeg (MIT): MPEG-1 video of the Dreamcast movies (port/src/dc_movies.c)
FetchContent_Declare(pl_mpeg
    URL https://github.com/phoboslab/pl_mpeg/archive/c871f2be022ece7ef4f64230b4fb8e1fb9eb6023.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_MakeAvailable(SDL2 openal pl_mpeg)

# OpenAL Soft in a 32-bit build: a 64-bit shift in a branch that is not
# compiled in (C4293), and a signed limit compared with an unsigned (C4018).
if(MSVC)
    target_compile_options(OpenAL PRIVATE /wd4293 /wd4018)
endif()
