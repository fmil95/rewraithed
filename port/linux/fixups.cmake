# Source fixups for GCC and Linux, included by port/fixups.cmake.
# PsyCross already writes to stdout. The Linux logging adapter redirects
# stdout when enabled, so avoid also creating a second case-variant file.
psycross_fixup(PsyX_main.cpp
    FIND    "\tPsyX_Log_Initialise();"
    REPLACE "\t/* logging is configured by pc_main */")
# SDL can unload the GL driver when the last window closes. Release
# the renderer while its context and entry points are still valid.
psycross_fixup(PsyX_main.cpp
    FIND "\tSDL_DestroyWindow(g_window);\n\tg_window = NULL;\n\n\tGR_Shutdown();"
    REPLACE "\tSDL_GLContext context = SDL_GL_GetCurrentContext();\n\tif (context)\n\t{\n\t\tGR_Shutdown();\n\t\tSDL_GL_DeleteContext(context);\n\t}\n\tSDL_DestroyWindow(g_window);\n\tg_window = NULL;")
# Haptics may be unavailable even with working SDL controller input.
psycross_fixup(pad/PsyX_pad.cpp
    FIND "SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER | SDL_INIT_HAPTIC)"
    REPLACE "SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER)")
# Match the types in PsyCross headers on the ILP32 ABI.
psycross_fixup(psx/LIBGTE.C FIND "inline int fst_min(" REPLACE "static inline int fst_min(")
psycross_fixup(psx/LIBGTE.C FIND "inline int fst_max(" REPLACE "static inline int fst_max(")
psycross_fixup(psx/LIBAPI.C FIND "#include \"psx/libapi.h\"" REPLACE "struct EXEC;\n#include \"psx/libapi.h\"")
psycross_fixup(psx/LIBGPU.C FIND "u_short LoadTPage(u_int* pix" REPLACE "u_short LoadTPage(u_long* pix")
psycross_fixup(gpu/PsyX_GPU.cpp
    FIND    "OT_TAG prim_terminator = { -1, 0 }"
    REPLACE "OT_TAG prim_terminator = { 0xFFFFFFu, 0 }")
psycross_fixup(PsyX_main.cpp FIND "_stricmp(s1, s2) strcasecmp(s1, s2)" REPLACE "_stricmp(s1, s2) SDL_strcasecmp(s1, s2)")
game_fixup(Game/PSX/SUPPORT.c FIND "va_arg(arg, char)" REPLACE "(char)va_arg(arg, int)")
game_fixup(Game/DEBUG.c FIND "int isdigit(char c)" REPLACE "#undef isdigit\nint isdigit(int c)")
game_fixup(Overlays/alukabss/alukabss.c FIND "long *temp; // not from debug symbols" REPLACE "int *temp;")
game_fixup(Overlays/cinemax/cinemax.c FIND "StSetRing((unsigned long*)buffer" REPLACE "StSetRing((u_int*)buffer")
game_fixup(Overlays/cinemax/cinemax.c FIND "StFreeRing((unsigned long*)buffer" REPLACE "StFreeRing((u_int*)buffer")
game_fixup(Overlays/cinemax/cinemax.c
    FIND    "(unsigned long**)&buffer, (unsigned long**)&header"
    REPLACE "(u_int**)&buffer, (u_int**)&header")
# The disc folder's path has backslashes (port/linux/src/win32.c).
psycross_fixup(psx/LIBCD.C
    FIND    "\t\tg_imageFile.fp = fopen(g_cdImageBinaryFileName"
    REPLACE "\t\tFILE *port_fopen(const char *path, const char *mode);\n\t\tg_imageFile.fp = port_fopen(g_cdImageBinaryFileName")
