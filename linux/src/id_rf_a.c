/*
 * Commander Keen 4-6 Linux Port
 * RF Assembly replacements - replaces ID_RF_A.ASM
 *
 * C implementations of the original x86 assembly refresh routines.
 *
 * Original: Copyright (C) 2021 K1n9_Duk3
 * Linux port under GPL v2.
 */

#include "id_heads_linux.h"

/*
 * RF_MemToMap - Copy a block from a memory buffer to the tile map.
 * Used for map manipulation during gameplay.
 */

/* These are implemented inline in id_rf.c */
