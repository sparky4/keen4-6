/*
 * Commander Keen 4-6 Linux Port
 * Cache Manager - replaces ID_CA.C
 *
 * Handles loading game data files (graphics, maps, audio) from disk.
 * Replaces DOS assembly with portable C for Huffman decompression,
 * RLEW expansion, and Carmack decompression.
 *
 * Original: Copyright (C) 2021 K1n9_Duk3
 * Linux port under GPL v2.
 */

#include "id_heads_linux.h"
#include <strings.h>

#define THREEBYTEGRSTARTS
#define FILEPOSSIZE 3

/* ===== Types ===== */
typedef struct {
    unsigned bit0, bit1;
} huffnode;

typedef struct {
    unsigned RLEWtag;
    long headeroffsets[100];
    byte tileinfo[];
} mapfiletype;

/* ===== Global variables ===== */
byte      *tinf;
int       mapon;

unsigned  *mapsegs[3];
maptype   *mapheaderseg[NUMMAPS];
byte      *audiosegs[NUMSNDCHUNKS];
void      *grsegs[NUMCHUNKS];

byte      grneeded[NUMCHUNKS];
byte      ca_levelbit, ca_levelnum;

int       profilehandle, debughandle;

void (*drawcachebox)(char *title, unsigned numcache);
void (*updatecachebox)(void);
void (*finishcachebox)(void);

char *titleptr[8];

/* ===== Local variables ===== */
static long    *grstarts;
static long    *audiostarts;
static huffnode grhuffman[255];
static huffnode audiohuffman[255];
static int     grhandle = -1;
static int     maphandle = -1;
static int     audiohandle = -1;
static long    chunkcomplen, chunkexplen;

/* ===== Helper: case-insensitive file open ===== */
/* DOS filenames are case-insensitive; Linux is case-sensitive */
static int open_caseless(const char *name, int flags) {
    int fd;
    char lower[256], upper[256];
    int i;

    /* Try original name first */
    fd = open(name, flags);
    if (fd >= 0) return fd;

    /* Try all-uppercase */
    for (i = 0; name[i] && i < 255; i++)
        upper[i] = toupper(name[i]);
    upper[i] = '\0';
    fd = open(upper, flags);
    if (fd >= 0) return fd;

    /* Try all-lowercase */
    for (i = 0; name[i] && i < 255; i++)
        lower[i] = tolower(name[i]);
    lower[i] = '\0';
    fd = open(lower, flags);
    if (fd >= 0) return fd;

    return -1;
}

/* ===== Low-level I/O ===== */

void CA_OpenDebug(void) {
    unlink("DEBUG.TXT");
    debughandle = open("DEBUG.TXT", O_CREAT | O_WRONLY, 0644);
}

void CA_CloseDebug(void) {
    if (debughandle >= 0) close(debughandle);
}

boolean CA_FarRead(int handle, byte *dest, long length) {
    long bytesread;
    if (handle < 0) return false;
    bytesread = read(handle, dest, length);
    return (bytesread == length);
}

boolean CA_FarWrite(int handle, byte *source, long length) {
    long byteswritten;
    if (handle < 0) return false;
    byteswritten = write(handle, source, length);
    return (byteswritten == length);
}

boolean CA_ReadFile(char *filename, memptr *ptr) {
    int handle;
    long size;

    handle = open_caseless(filename, O_RDONLY);
    if (handle == -1) return false;

    size = lseek(handle, 0, SEEK_END);
    lseek(handle, 0, SEEK_SET);

    if (!CA_FarRead(handle, (byte *)*ptr, size)) {
        close(handle);
        return false;
    }
    close(handle);
    return true;
}

boolean CA_LoadFile(char *filename, memptr *ptr) {
    int handle;
    long size;

    handle = open_caseless(filename, O_RDONLY);
    if (handle == -1) return false;

    size = lseek(handle, 0, SEEK_END);
    lseek(handle, 0, SEEK_SET);

    MM_GetPtr(ptr, size);
    if (!CA_FarRead(handle, (byte *)*ptr, size)) {
        close(handle);
        return false;
    }
    close(handle);
    return true;
}

/* ===== Compression / Decompression ===== */

static void CAL_OptimizeNodes(huffnode *table) {
    huffnode *node;
    int i;
    node = table;
    for (i = 0; i < 255; i++) {
        if (node->bit0 >= 256)
            node->bit0 = (unsigned)(uintptr_t)(table + (node->bit0 - 256));
        if (node->bit1 >= 256)
            node->bit1 = (unsigned)(uintptr_t)(table + (node->bit1 - 256));
        node++;
    }
}

static void CAL_HuffExpand(byte *source, byte *dest, long length, huffnode *hufftable) {
    huffnode *headptr;
    huffnode *nodeon;
    byte *srcptr, *dstptr, *dstend;
    byte val, mask;

    headptr = hufftable + 254; /* head node is always node 254 */
    nodeon = headptr;
    srcptr = source;
    dstptr = dest;
    dstend = dest + length;

    val = *srcptr++;
    mask = 1;

    while (dstptr < dstend) {
        unsigned code;
        if (val & mask)
            code = nodeon->bit1;
        else
            code = nodeon->bit0;

        mask <<= 1;
        if (!mask) {
            val = *srcptr++;
            mask = 1;
        }

        if (code < 256) {
            *dstptr++ = (byte)code;
            nodeon = headptr;
        } else {
            nodeon = (huffnode *)(uintptr_t)code;
        }
    }
}

#define NEARTAG 0xa7
#define FARTAG  0xa8

static void CAL_CarmackExpand(unsigned *source, unsigned *dest, unsigned length) {
    unsigned ch, chhigh, count, offset;
    unsigned *copyptr, *inptr, *outptr;

    length /= 2;
    inptr = source;
    outptr = dest;

    while (length) {
        ch = *inptr++;
        chhigh = ch >> 8;
        if (chhigh == NEARTAG) {
            count = ch & 0xff;
            if (!count) {
                ch |= *((byte *)inptr);
                inptr = (unsigned *)((byte *)inptr + 1);
                *outptr++ = ch;
                length--;
            } else {
                offset = *((byte *)inptr);
                inptr = (unsigned *)((byte *)inptr + 1);
                copyptr = outptr - offset;
                length -= count;
                while (count--)
                    *outptr++ = *copyptr++;
            }
        } else if (chhigh == FARTAG) {
            count = ch & 0xff;
            if (!count) {
                ch |= *((byte *)inptr);
                inptr = (unsigned *)((byte *)inptr + 1);
                *outptr++ = ch;
                length--;
            } else {
                offset = *inptr++;
                copyptr = dest + offset;
                length -= count;
                while (count--)
                    *outptr++ = *copyptr++;
            }
        } else {
            *outptr++ = ch;
            length--;
        }
    }
}

long CA_RLEWCompress(unsigned *source, long length, unsigned *dest, unsigned rlewtag) {
    unsigned *start, *end;
    unsigned value, count, i;

    start = dest;
    end = source + (length + 1) / 2;

    do {
        count = 1;
        value = *source++;
        while (*source == value && source < end) {
            count++;
            source++;
        }
        if (count > 3 || value == rlewtag) {
            *dest++ = rlewtag;
            *dest++ = count;
            *dest++ = value;
        } else {
            for (i = 1; i <= count; i++)
                *dest++ = value;
        }
    } while (source < end);

    return 2 * (long)(dest - start);
}

void CA_RLEWexpand(unsigned *source, unsigned *dest, long length, unsigned rlewtag) {
    unsigned *end;
    unsigned value, count;

    end = dest + length / 2;

    while (dest < end) {
        value = *source++;
        if (value != rlewtag) {
            *dest++ = value;
        } else {
            count = *source++;
            value = *source++;
            while (count--) {
                *dest++ = value;
            }
        }
    }
}

/* ===== File position helper ===== */
static long GRFILEPOS(int c) {
    long value;
    byte *ptr;

    if (!grstarts) return -1;
    ptr = ((byte *)grstarts) + c * 3;
    value = (long)ptr[0] | ((long)ptr[1] << 8) | ((long)ptr[2] << 16);
    if (value == 0xFFFFFF)
        value = -1;
    return value;
}

static void CAL_GetGrChunkLength(int chunk) {
    lseek(grhandle, GRFILEPOS(chunk), SEEK_SET);
    read(grhandle, &chunkexplen, sizeof(chunkexplen));
    chunkcomplen = GRFILEPOS(chunk + 1) - GRFILEPOS(chunk) - 4;
}

/* ===== Setup routines ===== */

static void CAL_SetupGrFile(void) {
    int handle;
    memptr compseg;
    char fname[64];

    /* Load huffman dictionary */
    snprintf(fname, sizeof(fname), "%sDICT.%s", GREXT, EXTENSION);
    handle = open_caseless(fname, O_RDONLY);
    if (handle == -1) {
        printf("Warning: Can't open %s - graphics will be unavailable\n", fname);
        return;
    }
    read(handle, grhuffman, sizeof(grhuffman));
    close(handle);
    CAL_OptimizeNodes(grhuffman);

    /* Load data offsets */
    snprintf(fname, sizeof(fname), "%sHEAD.%s", GREXT, EXTENSION);
    MM_GetPtr((memptr *)&grstarts, (NUMCHUNKS + 1) * FILEPOSSIZE);
    handle = open_caseless(fname, O_RDONLY);
    if (handle == -1) {
        printf("Warning: Can't open %s\n", fname);
        return;
    }
    CA_FarRead(handle, (byte *)grstarts, (NUMCHUNKS + 1) * FILEPOSSIZE);
    close(handle);

    /* Open graphics file */
    snprintf(fname, sizeof(fname), "%sGRAPH.%s", GREXT, EXTENSION);
    grhandle = open_caseless(fname, O_RDONLY);
    if (grhandle == -1) {
        printf("Warning: Cannot open %s\n", fname);
        return;
    }

    /* Load pic table */
#if NUMPICS > 0
    MM_GetPtr((memptr *)&pictable, NUMPICS * sizeof(pictabletype));
    CAL_GetGrChunkLength(STRUCTPIC);
    MM_GetPtr(&compseg, chunkcomplen);
    CA_FarRead(grhandle, (byte *)compseg, chunkcomplen);
    CAL_HuffExpand((byte *)compseg, (byte *)pictable,
        NUMPICS * sizeof(pictabletype), grhuffman);
    MM_FreePtr(&compseg);
#endif

#if NUMPICM > 0
    MM_GetPtr((memptr *)&picmtable, NUMPICM * sizeof(pictabletype));
    CAL_GetGrChunkLength(STRUCTPICM);
    MM_GetPtr(&compseg, chunkcomplen);
    CA_FarRead(grhandle, (byte *)compseg, chunkcomplen);
    CAL_HuffExpand((byte *)compseg, (byte *)picmtable,
        NUMPICM * sizeof(pictabletype), grhuffman);
    MM_FreePtr(&compseg);
#endif

#if NUMSPRITES > 0
    MM_GetPtr((memptr *)&spritetable, NUMSPRITES * sizeof(spritetabletype));
    CAL_GetGrChunkLength(STRUCTSPRITE);
    MM_GetPtr(&compseg, chunkcomplen);
    CA_FarRead(grhandle, (byte *)compseg, chunkcomplen);
    CAL_HuffExpand((byte *)compseg, (byte *)spritetable,
        NUMSPRITES * sizeof(spritetabletype), grhuffman);
    MM_FreePtr(&compseg);
#endif
}

static void CAL_SetupMapFile(void) {
    int handle;
    long pos;
    int i;
    char fname[64];
    mapfiletype *maptmp;
    long length;

    snprintf(fname, sizeof(fname), "MAPHEAD.%s", EXTENSION);
    handle = open_caseless(fname, O_RDONLY);
    if (handle == -1) {
        printf("Warning: Can't open %s\n", fname);
        return;
    }

    length = lseek(handle, 0, SEEK_END);
    lseek(handle, 0, SEEK_SET);

    MM_GetPtr((memptr *)&maptmp, length);
    CA_FarRead(handle, (byte *)maptmp, length);
    close(handle);

    /* Parse header offsets */
    for (i = 0; i < NUMMAPS; i++) {
        pos = maptmp->headeroffsets[i];
        if (pos > 0) {
            MM_GetPtr((memptr *)&mapheaderseg[i], sizeof(maptype));
        }
    }

    /* Load tile info */
    tinf = (byte *)maptmp->tileinfo;

    snprintf(fname, sizeof(fname), "GAMEMAPS.%s", EXTENSION);
    maphandle = open_caseless(fname, O_RDONLY);
    if (maphandle == -1) {
        snprintf(fname, sizeof(fname), "MAPTEMP%d.%s", 1, EXTENSION);
        maphandle = open_caseless(fname, O_RDONLY);
    }

    if (maphandle == -1) {
        printf("Warning: Can't open map file\n");
    }
}

static void CAL_SetupAudioFile(void) {
    int handle;
    char fname[64];

    snprintf(fname, sizeof(fname), "AUDIOHED.%s", EXTENSION);
    handle = open_caseless(fname, O_RDONLY);
    if (handle == -1) {
        printf("Warning: Can't open %s\n", fname);
        return;
    }

    long length = lseek(handle, 0, SEEK_END);
    lseek(handle, 0, SEEK_SET);

    MM_GetPtr((memptr *)&audiostarts, length);
    CA_FarRead(handle, (byte *)audiostarts, length);
    close(handle);

    snprintf(fname, sizeof(fname), "AUDIO.%s", EXTENSION);
    audiohandle = open_caseless(fname, O_RDONLY);
    if (audiohandle == -1) {
        snprintf(fname, sizeof(fname), "AUDIOT.%s", EXTENSION);
        audiohandle = open_caseless(fname, O_RDONLY);
    }
}

/* ===== Public API ===== */

void CA_Startup(void) {
    CAL_SetupGrFile();
    CAL_SetupMapFile();
    CAL_SetupAudioFile();

    mapon = -1;
    ca_levelbit = 1;
    ca_levelnum = 0;
}

void CA_Shutdown(void) {
    if (grhandle >= 0) { close(grhandle); grhandle = -1; }
    if (maphandle >= 0) { close(maphandle); maphandle = -1; }
    if (audiohandle >= 0) { close(audiohandle); audiohandle = -1; }
}

void CA_CacheAudioChunk(int chunk) {
    long pos, compressed;
    memptr bigbuffer;

    if (audiosegs[chunk]) return;
    if (!audiostarts || audiohandle < 0) return;

    pos = audiostarts[chunk];
    compressed = audiostarts[chunk + 1] - pos;
    if (compressed <= 0) return;

    lseek(audiohandle, pos, SEEK_SET);

    MM_GetPtr((memptr *)&audiosegs[chunk], compressed);
    CA_FarRead(audiohandle, (byte *)audiosegs[chunk], compressed);
}

void CA_LoadAllSounds(void) {
    int i;
    for (i = 0; i < NUMSNDCHUNKS; i++) {
        CA_CacheAudioChunk(i);
    }
}

void CA_UpLevel(void) {
    if (ca_levelnum == 7)
        Quit("CA_UpLevel: Too many levels!");
    ca_levelnum++;
    ca_levelbit <<= 1;
}

void CA_DownLevel(void) {
    if (!ca_levelnum)
        Quit("CA_DownLevel: No levels to back out of!");
    ca_levelbit >>= 1;
    ca_levelnum--;
    CA_CacheMarks(NULL);
}

void CA_SetAllPurge(void) {
    int i;
    for (i = 0; i < NUMCHUNKS; i++) {
        if (grsegs[i])
            MM_SetPurge(&grsegs[i], 3);
    }
}

void CA_ClearMarks(void) {
    int i;
    for (i = 0; i < NUMCHUNKS; i++)
        grneeded[i] &= ~ca_levelbit;
}

void CA_ClearAllMarks(void) {
    memset(grneeded, 0, sizeof(grneeded));
    ca_levelbit = 1;
    ca_levelnum = 0;
}

void CA_CacheGrChunk(int chunk) {
    long pos, compressed, expanded;
    memptr compseg, expseg;

    if (grsegs[chunk]) return;
    if (grhandle < 0) return;

    pos = GRFILEPOS(chunk);
    if (pos < 0) return;
    compressed = GRFILEPOS(chunk + 1) - pos;
    if (compressed <= 0) return;

    lseek(grhandle, pos, SEEK_SET);

    /* Tiles: no explicit length header */
    if (chunk >= STARTTILE8 && chunk < STARTTILE8 + 1 + NUMTILE16 + NUMTILE16M) {
        MM_GetPtr(&grsegs[chunk], compressed);
        CA_FarRead(grhandle, (byte *)grsegs[chunk], compressed);
        return;
    }

    /* Everything else has a 4-byte expanded length header */
    read(grhandle, &expanded, 4);
    compressed -= 4;

    MM_GetPtr(&grsegs[chunk], expanded);
    MM_GetPtr(&compseg, compressed);
    CA_FarRead(grhandle, (byte *)compseg, compressed);
    CAL_HuffExpand((byte *)compseg, (byte *)grsegs[chunk], expanded, grhuffman);
    MM_FreePtr(&compseg);
}

void CA_CacheMap(int mapnum) {
    long pos, compressed, expanded;
    int plane;
    memptr compseg, bigbuffer;
    unsigned *source;

    if (maphandle < 0) return;
    if (!mapheaderseg[mapnum]) return;

    mapon = mapnum;

    /* Read map header */
    pos = 0; /* Simplified - in full implementation, read from maphead offsets */

    /* Allocate map segments */
    for (plane = 0; plane < MAPPLANES; plane++) {
        unsigned size = mapheaderseg[mapnum]->width * mapheaderseg[mapnum]->height * 2;
        if (!mapsegs[plane])
            MM_GetPtr((memptr *)&mapsegs[plane], size);
    }
}

void CA_CacheMarks(char *title) {
    int i;
    int numcache = 0;

    for (i = 0; i < NUMCHUNKS; i++) {
        if (grneeded[i] & ca_levelbit)
            numcache++;
    }

    if (!numcache) return;

    if (drawcachebox)
        drawcachebox(title, numcache);

    for (i = 0; i < NUMCHUNKS; i++) {
        if ((grneeded[i] & ca_levelbit) && !grsegs[i]) {
            CA_CacheGrChunk(i);
            if (updatecachebox)
                updatecachebox();
        }
    }

    if (finishcachebox)
        finishcachebox();
}

/* Stubs for routines called by game code */
void CA_FreeGraphics(void) {
    int i;
    for (i = 0; i < NUMCHUNKS; i++) {
        if (grsegs[i]) {
            MM_SetPurge(&grsegs[i], 3);
        }
    }
}

void CA_SetGrPurge(void) {
    int i;
    for (i = 0; i < NUMCHUNKS; i++) {
        if (grsegs[i])
            MM_SetPurge(&grsegs[i], 3);
    }
}
