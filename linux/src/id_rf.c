/*
 * Commander Keen 4-6 Linux Port
 * Refresh Manager - replaces ID_RF.C + ID_RF_A.ASM
 *
 * Handles tile-based scrolling, sprite management, and screen updates.
 * Replaces all assembly with portable C.
 *
 * Original: Copyright (C) 2021 K1n9_Duk3
 * Linux port under GPL v2.
 */

#include "id_heads_linux.h"

/* ===== Local constants ===== */
#define SCREENTILESWIDE 20
#define SCREENTILESHIGH 13

#define SCREENSPACE     (SCREENWIDTH * 240)
#define FREEEGAMEM      (0x10000L - 3L * SCREENSPACE)

#define UPDATESCREENSIZE (UPDATEWIDE * PORTTILESHIGH + 2)
#define UPDATESPARESIZE  (UPDATEWIDE * 2 + 4)
#define UPDATESIZE       (UPDATESCREENSIZE + 2 * UPDATESPARESIZE)

#define G_EGASX_SHIFT 7
#define G_CGASX_SHIFT 6
#define G_SY_SHIFT    4

#define SY_T_SHIFT    4

#define EGAPORTSCREENWIDE 42
#define CGAPORTSCREENWIDE 84
#define PORTSCREENHIGH    224

#define MAXSCROLLEDGES 6
#define MAXANIMTYPES_DEF 80

/* ===== Types ===== */
typedef struct spriteliststruct {
    int screenx, screeny;
    int width, height;
    unsigned grseg, sourceofs, planesize;
    drawtype draw;
    unsigned tilex, tiley, tilewide, tilehigh;
    int priority, updatecount;
    struct spriteliststruct **prevptr, *nextsprite;
} spritelisttype;

typedef struct {
    int screenx, screeny;
    int width, height;
} eraseblocktype;

typedef struct {
    unsigned current;
    int count;
#ifdef KEEN6
    unsigned soundtile;
    unsigned visible;
    int sound;
#endif
} tiletype;

typedef struct animtilestruct {
    unsigned x, y, tile;
    tiletype *chain;
    unsigned *mapplane;
    struct animtilestruct **prevptr, *nexttile;
} animtiletype;

/* ===== Global variables ===== */
unsigned tics;
long     lasttimecount;

boolean  compatability;

unsigned mapwidth, mapheight, mapbyteswide, mapwordswide;
unsigned mapbytesextra, mapwordsextra;
unsigned mapbwidthtable[MAXMAPHEIGHT];

unsigned originxglobal, originyglobal;
unsigned originxtile, originytile;
unsigned originxscreen, originyscreen;
unsigned originmap;
unsigned originxmin, originxmax, originymin, originymax;

unsigned masterofs;

unsigned blockstarts[UPDATEWIDE * UPDATEHIGH];
unsigned updatemapofs[UPDATEWIDE * UPDATEHIGH];
unsigned uwidthtable[PORTTILESHIGH];

byte     update[2][UPDATESIZE];
byte     *updateptr, *baseupdateptr;
byte     *updatestart[2], *baseupdatestart[2];

unsigned SX_T_SHIFT;

/* ===== Local variables ===== */
static tiletype allanims[MAXANIMTYPES_DEF];
static unsigned numanimchains;

static void (*refreshvector)(void);

static spritelisttype spritearray[MAXSPRITES], *prioritystart[PRIORITIES];
static spritelisttype *spritefreeptr;
static int spritesdrawn;

static eraseblocktype eraselist[2][MAXSPRITES], *eraselistptr[2];

static animtiletype animarray[MAXANIMTILES];
static animtiletype *animhead, *animfreeptr;

static int screenpage;

static int scrolledge_north[MAXSCROLLEDGES];
static int scrolledge_south[MAXSCROLLEDGES];
static int scrolledge_east[MAXSCROLLEDGES];
static int scrolledge_west[MAXSCROLLEDGES];
static int num_scrolledges_ns, num_scrolledges_ew;

/* ===== Initialization ===== */

void RFL_InitAnimList(void) {
    int i;
    animhead = NULL;
    animfreeptr = &animarray[0];
    for (i = 0; i < MAXANIMTILES - 1; i++)
        animarray[i].nexttile = &animarray[i + 1];
    animarray[MAXANIMTILES - 1].nexttile = NULL;
}

static void RFL_InitSpriteList(void) {
    int i;
    spritefreeptr = &spritearray[0];
    for (i = 0; i < MAXSPRITES - 1; i++)
        spritearray[i].nextsprite = (spritelisttype *)&spritearray[i + 1];
    spritearray[MAXSPRITES - 1].nextsprite = NULL;

    for (i = 0; i < PRIORITIES; i++)
        prioritystart[i] = NULL;

    eraselistptr[0] = &eraselist[0][0];
    eraselistptr[1] = &eraselist[1][0];
}

void RF_Startup(void) {
    int i, x, y;

#if GRMODE == EGAGR
    SX_T_SHIFT = 1;
#elif GRMODE == CGAGR
    SX_T_SHIFT = 2;
#endif

    /* Build ylookup table (done in VW_SetLineWidth) */

    /* Build block start offset table */
    for (y = 0; y < UPDATEHIGH; y++) {
        uwidthtable[y] = y * UPDATEWIDE;
        for (x = 0; x < UPDATEWIDE; x++) {
            blockstarts[y * UPDATEWIDE + x] =
                ylookup[y * 16] + x * CHARWIDTH;
        }
    }

    RFL_InitSpriteList();
    RFL_InitAnimList();

    lasttimecount = (long)Platform_GetTicks();

    /* Set up screen pages */
    screenpage = 0;

    masterofs = 0;
#if GRMODE == EGAGR
    bufferofs = SCREENSPACE;
    displayofs = 0;
#elif GRMODE == CGAGR
    bufferofs = SCREENSPACE;
    displayofs = 0;
#endif

    /* Initialize update arrays */
    updatestart[0] = &update[0][UPDATESPARESIZE];
    updatestart[1] = &update[1][UPDATESPARESIZE];
    updateptr = updatestart[screenpage];
    baseupdatestart[0] = &update[0][0];
    baseupdatestart[1] = &update[1][0];
    baseupdateptr = baseupdatestart[screenpage];

    memset(update, 0, sizeof(update));
}

void RF_Shutdown(void) {
    /* Nothing to clean up on Linux */
}

/* ===== Map setup ===== */

void RF_FixOfs(void) {
#if GRMODE == EGAGR
    displayofs = 0;
    bufferofs = SCREENSPACE;
    masterofs = SCREENSPACE * 2;
#elif GRMODE == CGAGR
    displayofs = 0;
    bufferofs = SCREENSPACE;
    masterofs = 0; /* CGA uses single buffer */
#endif
    panx = pany = pansx = pansy = panadjust = 0;
    VW_SetScreen(displayofs, 0);
}

void RF_NewMap(void) {
    int i, x, y;

    mapwidth = mapheaderseg[mapon]->width;
    mapheight = mapheaderseg[mapon]->height;

#if GRMODE == EGAGR
    mapbyteswide = mapwidth * 2;
#elif GRMODE == CGAGR
    mapbyteswide = mapwidth * 4;
#endif
    mapwordswide = mapwidth;
    mapbytesextra = mapbyteswide - PORTTILESWIDE * CHARWIDTH * 2;
    mapwordsextra = mapwordswide - PORTTILESWIDE;

    for (i = 0; i < mapheight; i++)
        mapbwidthtable[i] = i * mapwordswide;

    originxmin = originymin = MAPBORDER * TILEGLOBAL;
    originxmax = (mapwidth - MAPBORDER - PORTTILESWIDE) * TILEGLOBAL;
    originymax = (mapheight - MAPBORDER - PORTTILESHIGH) * TILEGLOBAL;

    RFL_InitSpriteList();
    RFL_InitAnimList();

    /* Scan for animated tiles */
    numanimchains = 0;
    if (tinf) {
        /* Look through tile info for animated tiles */
        /* This would normally scan the ANIM section of tinf */
    }

    RF_FixOfs();

    /* Clear screen */
    VW_ClearVideo(BLACK);
}

void RF_MarkTileGraphics(void) {
    /* Mark graphics needed for current map tiles */
    int x, y;
    unsigned tile;

    if (!mapsegs[0] || !mapsegs[1]) return;

    for (y = 0; y < mapheight; y++) {
        for (x = 0; x < mapwidth; x++) {
            tile = mapsegs[0][mapbwidthtable[y] + x];
            if (tile >= NUMTILE16) continue;
            CA_MarkGrChunk(STARTTILE16 + tile);
        }
    }

    /* Mark foreground tiles */
    for (y = 0; y < mapheight; y++) {
        for (x = 0; x < mapwidth; x++) {
            tile = mapsegs[1][mapbwidthtable[y] + x];
            if (tile >= NUMTILE16M) continue;
            /* CA_MarkGrChunk for masked tiles */
        }
    }
}

void RF_SetScrollBlock(int x, int y, boolean horizontal) {
    if (horizontal) {
        if (num_scrolledges_ns < MAXSCROLLEDGES) {
            scrolledge_north[num_scrolledges_ns] = y;
            scrolledge_south[num_scrolledges_ns] = y;
            num_scrolledges_ns++;
        }
    } else {
        if (num_scrolledges_ew < MAXSCROLLEDGES) {
            scrolledge_east[num_scrolledges_ew] = x;
            scrolledge_west[num_scrolledges_ew] = x;
            num_scrolledges_ew++;
        }
    }
}

void RF_NewPosition(unsigned x, unsigned y) {
    int tx, ty;

    originxglobal = x;
    originyglobal = y;

    originxtile = x >> G_T_SHIFT;
    originytile = y >> G_T_SHIFT;

    originxscreen = (x >> G_EGASX_SHIFT) & 0xFF;
    originyscreen = (y >> G_SY_SHIFT) & 0xFF;

    originmap = mapbwidthtable[originytile] + originxtile;

    /* Calculate block starts for update map */
    for (ty = 0; ty < PORTTILESHIGH; ty++) {
        for (tx = 0; tx < PORTTILESWIDE; tx++) {
            updatemapofs[ty * UPDATEWIDE + tx] =
                mapbwidthtable[originytile + ty] + originxtile + tx;
        }
    }

    /* Force full redraw */
    memset(updateptr, 1, UPDATEWIDE * PORTTILESHIGH);

    num_scrolledges_ns = num_scrolledges_ew = 0;
}

void RF_Scroll(int x, int y) {
    originxglobal += x;
    originyglobal += y;

    if (originxglobal > originxmax) originxglobal = originxmax;
    if (originyglobal > originymax) originyglobal = originymax;
    if (originxglobal < originxmin) originxglobal = originxmin;
    if (originyglobal < originymin) originyglobal = originymin;

    RF_NewPosition(originxglobal, originyglobal);
}

/* ===== Map manipulation ===== */

void RF_MapToMap(unsigned srcx, unsigned srcy,
    unsigned destx, unsigned desty,
    unsigned width, unsigned height) {
    unsigned *src0, *dst0, *src1, *dst1;
    int x, y;

    if (!mapsegs[0]) return;

    for (y = 0; y < (int)height; y++) {
        for (x = 0; x < (int)width; x++) {
            unsigned srcofs = mapbwidthtable[srcy + y] + srcx + x;
            unsigned dstofs = mapbwidthtable[desty + y] + destx + x;
            mapsegs[0][dstofs] = mapsegs[0][srcofs];
            if (mapsegs[1])
                mapsegs[1][dstofs] = mapsegs[1][srcofs];
        }
    }
}

void RF_MemToMap(unsigned *source, unsigned plane,
    unsigned destx, unsigned desty,
    unsigned width, unsigned height) {
    int x, y;

    if (!mapsegs[plane]) return;

    for (y = 0; y < (int)height; y++) {
        for (x = 0; x < (int)width; x++) {
            unsigned dstofs = mapbwidthtable[desty + y] + destx + x;
            mapsegs[plane][dstofs] = *source++;
        }
    }
}

void RF_ClearBlock(int x, int y, int width, int height) {
    int tx, ty;
    for (ty = y; ty < y + height; ty++) {
        for (tx = x; tx < x + width; tx++) {
            if (tx >= 0 && tx < UPDATEWIDE && ty >= 0 && ty < PORTTILESHIGH)
                updateptr[uwidthtable[ty] + tx] = 1;
        }
    }
}

void RF_RedrawBlock(int x, int y, int width, int height) {
    RF_ClearBlock(x, y, width, height);
}

/* ===== Sprite management ===== */

void RF_PlaceSprite(void **user, unsigned globalx, unsigned globaly,
    unsigned spritenumber, drawtype draw, int priority) {
    spritelisttype *sprite;

    if (*user) {
        /* Update existing sprite */
        sprite = (spritelisttype *)*user;
    } else {
        /* Get new sprite from free list */
        if (!spritefreeptr) return;
        sprite = spritefreeptr;
        spritefreeptr = (spritelisttype *)sprite->nextsprite;
        *user = sprite;
    }

    /* Remove from old priority list if needed */
    if (sprite->prevptr) {
        *sprite->prevptr = sprite->nextsprite;
        if (sprite->nextsprite)
            ((spritelisttype *)sprite->nextsprite)->prevptr = sprite->prevptr;
    }

    sprite->screenx = globalx >> G_P_SHIFT;
    sprite->screeny = globaly >> G_P_SHIFT;
    sprite->grseg = spritenumber;
    sprite->draw = draw;
    sprite->priority = priority;
    sprite->updatecount = 2;

    if (grsegs[spritenumber]) {
        spritetabletype *spr = &spritetable[spritenumber - STARTSPRITES];
        spritetype *block = (spritetype *)grsegs[spritenumber];
        sprite->width = block->width[0];
        sprite->height = spr->height;
        sprite->sourceofs = block->sourceoffset[0];
        sprite->planesize = block->planesize[0];
    }

    /* Insert into priority list */
    sprite->prevptr = &prioritystart[priority];
    sprite->nextsprite = (spritelisttype *)prioritystart[priority];
    if (prioritystart[priority])
        prioritystart[priority]->prevptr = (spritelisttype **)&sprite->nextsprite;
    prioritystart[priority] = sprite;
}

void RF_RemoveSprite(void **user) {
    spritelisttype *sprite;

    if (!*user) return;
    sprite = (spritelisttype *)*user;

    /* Remove from priority list */
    if (sprite->prevptr) {
        *sprite->prevptr = sprite->nextsprite;
        if (sprite->nextsprite)
            ((spritelisttype *)sprite->nextsprite)->prevptr = sprite->prevptr;
    }

    /* Return to free list */
    sprite->prevptr = NULL;
    sprite->nextsprite = (spritelisttype *)spritefreeptr;
    spritefreeptr = sprite;

    *user = NULL;
}

/* ===== Timing ===== */

void RF_CalcTics(void) {
    long newtime;

    newtime = (long)Platform_GetTicks();

    tics = newtime - lasttimecount;

    if (tics < MINTICS) {
        SDL_Delay((MINTICS - tics) * 1000 / 70);
        newtime = (long)Platform_GetTicks();
        tics = newtime - lasttimecount;
    }

    lasttimecount = newtime;

    if (tics > MAXTICS) {
        if (DemoMode == demo_Playback)
            tics = DEMOTICS;
        else
            tics = MAXTICS;
    }
}

/* ===== Rendering ===== */

static void RFL_AnimateTiles(void) {
    /* Animate any tiles that need updating */
}

static void RFL_UpdateTiles(void) {
    int x, y;
    byte *spot;
    unsigned mapofs;
    unsigned tile;

    if (!updateptr || !mapsegs[0]) return;

    spot = updateptr;
    for (y = 0; y < PORTTILESHIGH; y++) {
        for (x = 0; x < PORTTILESWIDE; x++) {
            if (*spot) {
                mapofs = updatemapofs[y * UPDATEWIDE + x];
                tile = mapsegs[0][mapofs];

                /* Draw background tile */
                unsigned destofs = bufferofs + blockstarts[y * UPDATEWIDE + x];
#if GRMODE == EGAGR
                if (tile < NUMTILE16)
                    VW_DrawTile16(x * CHARWIDTH * 2 + bufferofs,
                        y * 16 + bufferofs, tile);
#endif
            }
            spot++;
        }
        spot++; /* Skip the extra column */
    }
}

static void RFL_MaskForegroundTiles(void) {
    /* Draw masked foreground tiles */
}

static void RFL_UpdateSprites(void) {
    spritelisttype *sprite;
    int portx, porty;
    int priority;
    unsigned dest;

    for (priority = 0; priority < PRIORITIES; priority++) {
        if (priority == MASKEDTILEPRIORITY)
            RFL_MaskForegroundTiles();

        for (sprite = prioritystart[priority]; sprite;
             sprite = (spritelisttype *)sprite->nextsprite) {
            portx = sprite->screenx - (originxglobal >> G_P_SHIFT);
            porty = sprite->screeny - (originyglobal >> G_P_SHIFT);

            if (portx + (int)sprite->width < 0 || portx >= SCREEN_WIDTH)
                continue;
            if (porty + (int)sprite->height < 0 || porty >= SCREEN_HEIGHT)
                continue;

            dest = bufferofs + ylookup[porty] + portx;

            if (sprite->draw == spritedraw) {
                VW_MaskBlock(grsegs[sprite->grseg], sprite->sourceofs,
                    dest, sprite->width, sprite->height, sprite->planesize);
            }
        }
    }
}

void RF_Refresh(void) {
    RFL_AnimateTiles();
    RFL_UpdateTiles();
    RFL_UpdateSprites();

    if (refreshvector)
        refreshvector();

    /* Present the frame */
#if GRMODE == EGAGR
    VW_SetScreen(bufferofs + panadjust, panx & 0x07);
    displayofs = bufferofs;
    screenpage ^= 1;
    bufferofs = SCREENSPACE * (screenpage + 1);
    updateptr = updatestart[screenpage];
    baseupdateptr = baseupdatestart[screenpage];
#elif GRMODE == CGAGR
    VW_CGAFullUpdate();
#endif

    Platform_Present();
    RF_CalcTics();
}

void RF_ForceRefresh(void) {
    memset(updateptr, 1, UPDATEWIDE * PORTTILESHIGH);
    RF_Refresh();
    memset(updateptr, 1, UPDATEWIDE * PORTTILESHIGH);
    RF_Refresh();
}

void RF_SetRefreshHook(void (*func)(void)) {
    refreshvector = func;
}

unsigned RF_FindFreeBuffer(void) {
    return masterofs;
}
