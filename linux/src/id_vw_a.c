/*
 * Commander Keen 4-6 Linux Port
 * VW Assembly replacements - replaces ID_VW_A.ASM, ID_VW_AC.ASM, ID_VW_AE.ASM
 *
 * C implementations of the original x86 assembly graphics routines.
 *
 * Original: Copyright (C) 2021 K1n9_Duk3
 * Linux port under GPL v2.
 */

#include "id_heads_linux.h"

/* Shift tables for sprite drawing at sub-tile offsets */
static unsigned shifttable_data[8][256];
unsigned *shifttabletable[8];

void VW_SetupShiftTables(void) {
    int i, j;
    for (i = 0; i < 8; i++) {
        shifttabletable[i] = shifttable_data[i];
        for (j = 0; j < 256; j++) {
            shifttable_data[i][j] = (unsigned)(j << (8 - i));
        }
    }
}

/*
 * CAL_ShiftSprite - Shift a sprite's data for sub-pixel alignment.
 * This is used by the cache manager when loading sprite data.
 *
 * In EGA mode, sprites need to be pre-shifted to align with the 8-pixel
 * byte boundaries. This creates shifted copies of the sprite data.
 */
void CAL_ShiftSprite(unsigned segment, unsigned source, unsigned dest,
    unsigned width, unsigned height, unsigned pixshift) {
    byte *data = (byte *)segment;
    byte *src, *dst;
    unsigned x, y, plane;
    unsigned srcwidth, dstwidth;
    unsigned planesize;

    if (!data) return;

    src = data + source;
    dst = data + dest;

    srcwidth = width;
    dstwidth = width + 1; /* Shifted sprites are 1 byte wider */

#if GRMODE == EGAGR
    planesize = srcwidth * height;

    /* For each plane (mask + 4 color planes) */
    for (plane = 0; plane < 5; plane++) {
        byte *psrc = src + plane * planesize;
        byte *pdst = dst + plane * dstwidth * height;

        for (y = 0; y < height; y++) {
            unsigned carry = 0;
            if (plane == 0) carry = 0xFF; /* mask carry is all 1s */

            for (x = 0; x < srcwidth; x++) {
                unsigned val = psrc[y * srcwidth + x];
                unsigned shifted = (val >> pixshift) | (carry << (8 - pixshift));
                pdst[y * dstwidth + x] = shifted & 0xFF;
                carry = val & ((1 << pixshift) - 1);
            }
            /* Last byte gets the carry */
            unsigned lastval = (carry << (8 - pixshift));
            if (plane == 0)
                lastval |= (0xFF >> (8 - pixshift)); /* fill mask with 1s */
            pdst[y * dstwidth + srcwidth] = lastval & 0xFF;
        }
    }
#elif GRMODE == CGAGR
    /* CGA doesn't need shifting in the same way */
    planesize = srcwidth * height;
    memcpy(dst, src, planesize * 2); /* mask + data */
#endif
}
