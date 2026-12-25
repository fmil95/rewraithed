/*
 * The built-in mods (mod_list.h): one entry each, in the order of the Mods
 * window. None for now.
 */
#include <stddef.h>

#include "mod_list.h"

const PortMod port_mods[MOD_COUNT + 1] = {
    { NULL, NULL, NULL, NULL, -1 }      /* the end */
};
