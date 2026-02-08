/*
 * Commander Keen 4-6 Linux Port
 * Memory Manager - replaces ID_MM.C
 *
 * On Linux we use standard malloc/free instead of the DOS segment-based
 * memory manager. This module provides the same API but with flat memory.
 *
 * Original: Copyright (C) 2021 K1n9_Duk3
 * Linux port under GPL v2.
 */

#include "id_heads_linux.h"

#define MAXBLOCKS 1200
#define BUFFERSIZE 0x1000

typedef struct mmblockstruct {
    void *ptr;
    unsigned long length;
    unsigned attributes;
    memptr *useptr;
    int locked;
    int purge;
    struct mmblockstruct *next;
} mmblocktype;

/* ===== Global variables ===== */
mminfotype mminfo;
memptr     bufferseg;
boolean    mmerror;

void (*beforesort)(void);
void (*aftersort)(void);

/* ===== Local variables ===== */
static boolean    mmstarted;
static mmblocktype mmblocks[MAXBLOCKS];
static mmblocktype *mmhead;
static mmblocktype *mmfree;
static boolean    bombonerror;

static mmblocktype *GetFreeBlock(void) {
    mmblocktype *b = mmfree;
    if (!b) {
        if (bombonerror)
            Quit("MM: Out of memory blocks!");
        return NULL;
    }
    mmfree = mmfree->next;
    memset(b, 0, sizeof(*b));
    return b;
}

static void FreeBlock(mmblocktype *b) {
    if (b->ptr && b->useptr) {
        *b->useptr = NULL;
    }
    if (b->ptr) {
        free(b->ptr);
        b->ptr = NULL;
    }
    b->next = mmfree;
    mmfree = b;
}

void MM_Startup(void) {
    int i;

    if (mmstarted)
        MM_Shutdown();

    mmstarted = true;
    bombonerror = true;

    /* Initialize free list */
    mmhead = NULL;
    mmfree = &mmblocks[0];
    for (i = 0; i < MAXBLOCKS - 1; i++)
        mmblocks[i].next = &mmblocks[i + 1];
    mmblocks[MAXBLOCKS - 1].next = NULL;

    /* Report generous memory availability */
    mminfo.nearheap = 512L * 1024L;
    mminfo.farheap = 4L * 1024L * 1024L;
    mminfo.EMSmem = 0;
    mminfo.XMSmem = 0;
    mminfo.mainmem = mminfo.nearheap + mminfo.farheap;

    /* Allocate the misc buffer */
    MM_GetPtr(&bufferseg, BUFFERSIZE);
}

void MM_Shutdown(void) {
    mmblocktype *b;
    int i;

    if (!mmstarted)
        return;

    /* Free all allocated blocks */
    for (i = 0; i < MAXBLOCKS; i++) {
        if (mmblocks[i].ptr) {
            free(mmblocks[i].ptr);
            mmblocks[i].ptr = NULL;
        }
    }

    mmstarted = false;
}

void MM_MapEMS(void) {
    /* No EMS on Linux */
}

void MM_GetPtr(memptr *baseptr, unsigned long size) {
    mmblocktype *b;
    void *p;

    if (size == 0)
        size = 1;

    p = malloc(size);
    if (!p) {
        if (bombonerror)
            Quit("MM_GetPtr: Out of memory!");
        mmerror = true;
        *baseptr = NULL;
        return;
    }
    memset(p, 0, size);

    b = GetFreeBlock();
    if (!b) {
        free(p);
        *baseptr = NULL;
        return;
    }

    b->ptr = p;
    b->length = size;
    b->useptr = baseptr;
    b->locked = 0;
    b->purge = 0;

    /* Insert into linked list */
    b->next = mmhead;
    mmhead = b;

    *baseptr = p;
}

void MM_FreePtr(memptr *baseptr) {
    mmblocktype *scan, *last;

    if (!baseptr || !*baseptr)
        return;

    last = NULL;
    scan = mmhead;

    while (scan) {
        if (scan->useptr == baseptr) {
            if (last)
                last->next = scan->next;
            else
                mmhead = scan->next;

            free(scan->ptr);
            scan->ptr = NULL;
            *baseptr = NULL;

            scan->next = mmfree;
            mmfree = scan;
            return;
        }
        last = scan;
        scan = scan->next;
    }

    /* Block not found - just free the pointer directly */
    free(*baseptr);
    *baseptr = NULL;
}

void MM_SetPurge(memptr *baseptr, int purge) {
    mmblocktype *scan = mmhead;
    while (scan) {
        if (scan->useptr == baseptr) {
            scan->purge = purge;
            return;
        }
        scan = scan->next;
    }
}

void MM_SetLock(memptr *baseptr, boolean locked) {
    mmblocktype *scan = mmhead;
    while (scan) {
        if (scan->useptr == baseptr) {
            scan->locked = locked;
            return;
        }
        scan = scan->next;
    }
}

void MM_SortMem(void) {
    /* On Linux with flat memory, sorting/compacting is unnecessary */
    if (beforesort) beforesort();
    if (aftersort) aftersort();
}

void MM_ShowMemory(void) {
    printf("MM_ShowMemory: Using standard malloc/free on Linux\n");
    printf("  Total allocated blocks in use\n");
}

long MM_UnusedMemory(void) {
    return 4L * 1024L * 1024L; /* Report 4MB free */
}

long MM_TotalFree(void) {
    return 8L * 1024L * 1024L; /* Report 8MB free */
}

void MM_BombOnError(boolean bomb) {
    bombonerror = bomb;
}

/* Stub for MML_UseSpace - called from original code to reclaim memory.
   Not needed on Linux. */
void MML_UseSpace(unsigned segstart, unsigned seglength) {
    (void)segstart;
    (void)seglength;
}
