/*
 * Commander Keen 4-6 Linux Port
 * US Assembly replacements - replaces ID_US_A.ASM
 *
 * C implementations of the original x86 assembly utility routines.
 *
 * Original: Copyright (C) 2021 K1n9_Duk3
 * Linux port under GPL v2.
 */

#include "id_heads_linux.h"

/* The original US_A.ASM contained a random number table and
   a fast random number generator. */

static boolean rndtable_initialized = false;

static int rndindex;
static byte rndtable[256] = {
      0,   8, 109, 220, 222, 241, 149, 107,  75, 248, 254, 140,  16,  66,
     74,  21, 211,  47,  80, 242, 154,  27, 205, 128, 161,  89,  77,  36,
     95, 110,  85,  48, 212, 140, 211, 249,  22,  79, 200,  50,  28, 188,
     52, 140, 202, 120,  68, 145,  62,  70, 184, 190,  91, 197, 152, 224,
    149, 104,  25, 178, 252, 182, 202, 182, 141, 197,   4,  81, 181, 242,
    145,  42,  39, 227, 156, 198, 225, 193, 219,  93, 122,  68, 249, 208,
    168, 178, 229,  36, 244, 123,  89, 153, 111,  56,  33, 108, 113,  79,
     79, 111, 141,  88, 202, 109, 153, 120,  26, 188, 210, 183, 175,  59,
     25, 223, 195, 120, 147, 213, 204, 245, 193, 104, 163, 135, 145, 248,
    180,  97, 159,   6, 170, 169, 225,  43, 243,  95, 227,  52, 204, 117,
    177,  67, 156,  20, 175,  41, 228, 213, 120,  45,  55, 103, 167, 221,
    223, 132,  22, 147, 251, 159, 173, 232, 204, 108, 166, 115,  77, 197,
    100, 137, 229, 193, 240, 214, 102, 223, 229, 213, 194, 164,  14, 192,
    142,  71, 148, 120, 120, 173, 136, 130,  94, 223,  16, 115, 147,  52,
    175, 231, 216, 179, 247, 251, 204,  88, 178, 179, 162, 189, 116, 218,
    254, 195, 146,  40,  57, 149, 196, 132, 163, 152, 174, 191,   1,  76,
     96, 155,  16, 240,  48, 156,  32, 110, 222, 109,  53, 230, 119, 108,
    209, 118, 120, 104,  37,  71,  44, 186, 185, 153, 174, 147, 218, 116,
     79, 105,   7, 50
};

int US_RndT(void) {
    rndindex = (rndindex + 1) & 0xFF;
    return rndtable[rndindex];
}

void US_InitRndT(boolean randomize) {
    if (randomize) {
        rndindex = (int)(time(NULL) & 0xFF);
    } else {
        rndindex = 0;
    }
    rndtable_initialized = true;
}
