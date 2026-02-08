/*
 * Commander Keen 4-6 Linux Port
 * Video Manager - replaces ID_VW.C
 *
 * Uses SDL2 for display. Maintains a software framebuffer that
 * emulates the original EGA/CGA video memory layout, then
 * presents it through SDL2's texture rendering.
 *
 * Original: Copyright (C) 2021 K1n9_Duk3
 * Linux port under GPL v2.
 */

#include "id_heads_linux.h"

/* ===== SDL2 globals ===== */
SDL_Window   *sdl_window = NULL;
SDL_Renderer *sdl_renderer = NULL;
SDL_Texture  *sdl_texture = NULL;

int _argc = 0;
char **_argv = NULL;

/* Intro screen stub */
char introscn = 0;

/* ===== Video framebuffer ===== */
/* We emulate the EGA video memory as a flat byte array.
   For EGA mode: each byte represents one pixel (0-15 palette index).
   The original used planar EGA format, but we use chunky pixels. */
#define VRAM_SIZE (512 * 300)  /* VIRTUALWIDTH * VIRTUALHEIGHT */
static byte vram[VRAM_SIZE];

/* EGA 16-color palette (default CGA/EGA colors) */
static uint32_t ega_palette[16] = {
    0x000000, 0x0000AA, 0x00AA00, 0x00AAAA,
    0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
    0x555555, 0x5555FF, 0x55FF55, 0x55FFFF,
    0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF
};

/* Current palette mapping (for fades) */
static int palette_map[16] = {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15};

/* Pixel buffer for SDL texture (ARGB8888) */
static uint32_t pixels[SCREEN_WIDTH * SCREEN_HEIGHT];

/* ===== Global variables ===== */
cardtype  videocard;
grtype    grmode;

unsigned  bufferofs;
unsigned  displayofs;
unsigned  panx, pany;
unsigned  pansx, pansy;
unsigned  panadjust;

unsigned  screenseg;
unsigned  linewidth;
unsigned  ylookup[VIRTUALHEIGHT];

unsigned  fontnumber;

boolean   screenfaded;

pictabletype  *pictable;
pictabletype  *picmtable;
spritetabletype *spritetable;

int       bordercolor;
boolean   nopan;

/* ASM-replacement globals (defined in id_vw_a.c) */
extern unsigned  *shifttabletable[8];
unsigned  bufferwidth, bufferheight, screenspot;

/* Font drawing globals */
int       px, py;
byte      pdrawmode, fontcolor;

/* Cursor state */
static int cursorvisible;
static int cursornumber, cursorwidth, cursorheight, cursorx, cursory;
static memptr cursorsave;
static unsigned cursorspot;

/* ===== Platform initialization ===== */

void Platform_Init(void) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) < 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        exit(1);
    }

    sdl_window = SDL_CreateWindow(
        "Commander Keen 4-6",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        SCREEN_WIDTH * SCREEN_SCALE, SCREEN_HEIGHT * SCREEN_SCALE,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE
    );
    if (!sdl_window) {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        exit(1);
    }

    sdl_renderer = SDL_CreateRenderer(sdl_window, -1,
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!sdl_renderer) {
        sdl_renderer = SDL_CreateRenderer(sdl_window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!sdl_renderer) {
        fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        exit(1);
    }

    SDL_RenderSetLogicalSize(sdl_renderer, SCREEN_WIDTH, SCREEN_HEIGHT);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");

    sdl_texture = SDL_CreateTexture(sdl_renderer,
        SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING,
        SCREEN_WIDTH, SCREEN_HEIGHT);
    if (!sdl_texture) {
        fprintf(stderr, "SDL_CreateTexture failed: %s\n", SDL_GetError());
        exit(1);
    }
}

void Platform_Shutdown(void) {
    if (sdl_texture)  { SDL_DestroyTexture(sdl_texture);   sdl_texture = NULL; }
    if (sdl_renderer) { SDL_DestroyRenderer(sdl_renderer); sdl_renderer = NULL; }
    if (sdl_window)   { SDL_DestroyWindow(sdl_window);     sdl_window = NULL; }
    SDL_Quit();
}

void Platform_Present(void) {
    int x, y;
    unsigned srcofs;

    /* Convert indexed framebuffer to ARGB pixels */
    srcofs = displayofs + panadjust;
    for (y = 0; y < SCREEN_HEIGHT; y++) {
        for (x = 0; x < SCREEN_WIDTH; x++) {
            unsigned vramofs = srcofs + ylookup[y] + x;
            byte color_idx;
            if (vramofs < VRAM_SIZE)
                color_idx = vram[vramofs];
            else
                color_idx = 0;
            /* Apply palette mapping for fades */
            if (color_idx < 16)
                color_idx = palette_map[color_idx];
            if (color_idx > 15) color_idx = 0;
            pixels[y * SCREEN_WIDTH + x] = 0xFF000000 | ega_palette[color_idx];
        }
    }

    SDL_UpdateTexture(sdl_texture, NULL, pixels, SCREEN_WIDTH * sizeof(uint32_t));
    SDL_RenderClear(sdl_renderer);
    SDL_RenderCopy(sdl_renderer, sdl_texture, NULL, NULL);
    SDL_RenderPresent(sdl_renderer);
}

longword Platform_GetTicks(void) {
    /* Convert SDL ticks (ms) to 70Hz game ticks */
    return (longword)(SDL_GetTicks() * 70ULL / 1000ULL);
}

void Platform_Delay(unsigned ms) {
    SDL_Delay(ms);
}

/* ===== VW_Startup / VW_Shutdown ===== */

static char *ParmStrings_VW[] = {"HIDDENCARD", "NOPAN", ""};

void VW_Startup(void) {
    int i, n;

    videocard = VGAcard;

    for (i = 1; i < _argc; i++) {
        n = US_CheckParm(_argv[i], ParmStrings_VW);
        if (n == 0) {
            videocard = EGAcard;
        } else if (n == 1) {
            nopan = true;
        }
    }

    if (!videocard)
        videocard = VGAcard;

#if GRMODE == EGAGR
    grmode = EGAgr;
#elif GRMODE == CGAGR
    grmode = CGAgr;
#endif

    Platform_Init();
    cursorvisible = 0;

    /* Set default line width */
    VW_SetLineWidth(SCREENWIDTH);
}

void VW_Shutdown(void) {
    Platform_Shutdown();
}

/* ===== Video mode functions ===== */

cardtype VW_VideoID(void) {
    return VGAcard;
}

void VW_SetScreenMode(int mode) {
    if (mode == TEXTGR) {
        return; /* No text mode on SDL */
    }
    VW_SetLineWidth(SCREENWIDTH);
}

void VW_SetLineWidth(int width) {
    int i, offset;

    linewidth = width;
    offset = 0;
    for (i = 0; i < VIRTUALHEIGHT; i++) {
        ylookup[i] = offset;
        offset += width;
    }
}

void VW_SetSplitScreen(int line) {
    (void)line;
}

void VW_SetScreen(unsigned crtc, unsigned pelpan) {
    displayofs = crtc;
    (void)pelpan;
}

void VW_ClearVideo(int color) {
    memset(vram, color & 0x0F, VRAM_SIZE);
}

void VW_WaitVBL(int number) {
    /* Approximate VBL wait at 70Hz */
    SDL_Delay(number * 14);
}

/* ===== Palette / Fade functions ===== */

char colors[7][17] = {
    {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,0,1,2,3,4,5,6,7,0},
    {0,0,0,0,0,0,0,0,0x18,0x19,0x1a,0x1b,0x1c,0x1d,0x1e,0x1f,0},
    {0,1,2,3,4,5,6,7,0x18,0x19,0x1a,0x1b,0x1c,0x1d,0x1e,0x1f,0},
    {0,1,2,3,4,5,6,7,0x1f,0x1f,0x1f,0x1f,0x1f,0x1f,0x1f,0x1f,0},
    {0x1f,0x1f,0x1f,0x1f,0x1f,0x1f,0x1f,0x1f,0x1f,0x1f,0x1f,0x1f,0x1f,0x1f,0x1f,0x1f,0x1f},
    {0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0}
};

void VW_ColorBorder(int color) {
    bordercolor = color;
}

void VW_SetPalette(byte *palette) {
    int i;
    byte p;

    for (i = 0; i < 15; i++) {
        p = palette[i];
        colors[0][i] = 0;
        colors[1][i] = (p > 0x10) ? (p & 0x0f) : 0;
        colors[2][i] = (p > 0x10) ? p : 0;
        colors[3][i] = p;
        colors[4][i] = (p > 0x10) ? 0x1f : p;
        colors[5][i] = 0x1f;
    }
}

static void ApplyPalette(int level) {
    int i;
    /* Map each logical color through the fade table */
    for (i = 0; i < 16; i++) {
        int mapped = colors[level][i];
        /* The fade table values are EGA attribute register values.
           For simplicity, map to 0-15 range. */
        if (mapped >= 0x18)
            palette_map[i] = (mapped - 0x18) + 8;
        else if (mapped <= 0x0f)
            palette_map[i] = mapped & 0x0f;
        else
            palette_map[i] = mapped & 0x0f;
    }
}

void VW_SetDefaultColors(void) {
    int i;
    for (i = 0; i < 16; i++)
        palette_map[i] = i;
    screenfaded = false;
}

void VW_FadeOut(void) {
    int i;
    for (i = 3; i >= 0; i--) {
        ApplyPalette(i);
        Platform_Present();
        VW_WaitVBL(6);
    }
    screenfaded = true;
}

void VW_FadeIn(void) {
    int i;
    for (i = 0; i < 4; i++) {
        ApplyPalette(i);
        Platform_Present();
        VW_WaitVBL(6);
    }
    screenfaded = false;
}

void VW_FadeUp(void) {
    int i;
    for (i = 3; i < 6; i++) {
        ApplyPalette(i);
        Platform_Present();
        VW_WaitVBL(6);
    }
    screenfaded = true;
}

void VW_FadeDown(void) {
    int i;
    for (i = 5; i > 2; i--) {
        ApplyPalette(i);
        Platform_Present();
        VW_WaitVBL(6);
    }
    screenfaded = false;
}

void VW_SetAtrReg(int reg, int value) {
    (void)reg;
    (void)value;
}

/* ===== Block drawing primitives ===== */

/* Access a pixel in the virtual framebuffer */
static inline void SetPixel(unsigned ofs, byte color) {
    if (ofs < VRAM_SIZE)
        vram[ofs] = color;
}

static inline byte GetPixel(unsigned ofs) {
    if (ofs < VRAM_SIZE)
        return vram[ofs];
    return 0;
}

/*
 * VW_MemToScreen - Copy a block from memory to the virtual screen.
 *
 * For EGA mode, the original format stores data in 4 planes sequentially.
 * Each plane has (width * height) bytes.
 * We need to interleave planes into our chunky pixel format.
 *
 * 'width' is in bytes (each byte = 8 pixels in EGA mode).
 */
void VW_MemToScreen(memptr source, unsigned dest, unsigned width, unsigned height) {
    byte *src = (byte *)source;
    unsigned x, y, plane;
    unsigned planesize;

    if (!src) return;

#if GRMODE == EGAGR
    planesize = width * height;
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            unsigned srcofs = y * width + x;
            int bit;
            for (bit = 7; bit >= 0; bit--) {
                byte color = 0;
                for (plane = 0; plane < 4; plane++) {
                    if (src[plane * planesize + srcofs] & (1 << bit))
                        color |= (1 << plane);
                }
                unsigned dstofs = dest + ylookup[y] + x * 8 + (7 - bit);
                SetPixel(dstofs, color);
            }
        }
    }
#elif GRMODE == CGAGR
    /* CGA: 2 bits per pixel, 4 pixels per byte */
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            byte b = src[y * width + x];
            int px_idx;
            for (px_idx = 3; px_idx >= 0; px_idx--) {
                byte color = (b >> (px_idx * 2)) & 0x03;
                unsigned dstofs = dest + ylookup[y] + x * 4 + (3 - px_idx);
                SetPixel(dstofs, color);
            }
        }
    }
#endif
}

void VW_ScreenToMem(unsigned source, memptr dest, unsigned width, unsigned height) {
    byte *dst = (byte *)dest;
    unsigned x, y, plane;
    unsigned planesize;

    if (!dst) return;

#if GRMODE == EGAGR
    planesize = width * height;
    memset(dst, 0, planesize * 4);
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            unsigned dstofs = y * width + x;
            int bit;
            for (bit = 7; bit >= 0; bit--) {
                byte color = GetPixel(source + ylookup[y] + x * 8 + (7 - bit));
                for (plane = 0; plane < 4; plane++) {
                    if (color & (1 << plane))
                        dst[plane * planesize + dstofs] |= (1 << bit);
                }
            }
        }
    }
#elif GRMODE == CGAGR
    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            byte b = 0;
            int px_idx;
            for (px_idx = 3; px_idx >= 0; px_idx--) {
                byte color = GetPixel(source + ylookup[y] + x * 4 + (3 - px_idx));
                b |= (color & 0x03) << (px_idx * 2);
            }
            dst[y * width + x] = b;
        }
    }
#endif
}

void VW_ScreenToScreen(unsigned source, unsigned dest, unsigned width, unsigned height) {
    unsigned y;
    for (y = 0; y < height; y++) {
        unsigned srcline = source + ylookup[y];
        unsigned dstline = dest + ylookup[y];
#if GRMODE == EGAGR
        unsigned px;
        for (px = 0; px < width * 8; px++) {
            SetPixel(dstline + px, GetPixel(srcline + px));
        }
#elif GRMODE == CGAGR
        unsigned px;
        for (px = 0; px < width * 4; px++) {
            SetPixel(dstline + px, GetPixel(srcline + px));
        }
#endif
    }
}

/*
 * VW_MaskBlock - Draw a masked block.
 * Format: mask plane, then color planes (EGA) or mask+data interleaved (CGA).
 */
void VW_MaskBlock(memptr segm, unsigned ofs, unsigned dest,
    unsigned wide, unsigned height, unsigned planesize) {
    byte *src = (byte *)segm;
    unsigned x, y;

    if (!src) return;
    src += ofs;

#if GRMODE == EGAGR
    {
        byte *mask = src;
        byte *planes[4];
        unsigned plane;

        for (plane = 0; plane < 4; plane++)
            planes[plane] = src + (plane + 1) * planesize;

        for (y = 0; y < height; y++) {
            for (x = 0; x < wide; x++) {
                unsigned maskofs = y * wide + x;
                byte maskbyte = mask[maskofs];
                int bit;
                for (bit = 7; bit >= 0; bit--) {
                    if (!(maskbyte & (1 << bit))) {
                        byte color = 0;
                        for (plane = 0; plane < 4; plane++) {
                            if (planes[plane][maskofs] & (1 << bit))
                                color |= (1 << plane);
                        }
                        unsigned dstofs = dest + ylookup[y] + x * 8 + (7 - bit);
                        SetPixel(dstofs, color);
                    }
                }
            }
        }
    }
#elif GRMODE == CGAGR
    {
        byte *mask = src;
        byte *data = src + planesize;

        for (y = 0; y < height; y++) {
            for (x = 0; x < wide; x++) {
                unsigned srcofs = y * wide + x;
                byte maskbyte = mask[srcofs];
                byte databyte = data[srcofs];
                int px_idx;
                for (px_idx = 3; px_idx >= 0; px_idx--) {
                    byte maskbit = (maskbyte >> (px_idx * 2)) & 0x03;
                    byte databit = (databyte >> (px_idx * 2)) & 0x03;
                    unsigned dstofs = dest + ylookup[y] + x * 4 + (3 - px_idx);
                    if (maskbit != 0x03) {
                        byte existing = GetPixel(dstofs);
                        existing &= maskbit;
                        existing |= databit;
                        SetPixel(dstofs, existing);
                    }
                }
            }
        }
    }
#endif
}

void VW_InverseMask(memptr segm, unsigned ofs, unsigned dest,
    unsigned wide, unsigned height) {
    /* Used in CGA mode for inverse mask drawing */
    byte *src = (byte *)segm;
    unsigned x, y;

    if (!src) return;
    src += ofs;

    for (y = 0; y < height; y++) {
        for (x = 0; x < wide; x++) {
            unsigned srcofs = y * wide + x;
            byte maskbyte = src[srcofs];
            int px_idx;
            for (px_idx = 3; px_idx >= 0; px_idx--) {
                unsigned dstofs = dest + ylookup[y] + x * 4 + (3 - px_idx);
                byte existing = GetPixel(dstofs);
                byte maskbit = (maskbyte >> (px_idx * 2)) & 0x03;
                existing &= ~maskbit;
                SetPixel(dstofs, existing);
            }
        }
    }
}

/* ===== Tile drawing ===== */

void VW_DrawTile8(unsigned x, unsigned y, unsigned tile) {
    byte *src;
    unsigned srcofs, dstofs;
    int row, col;

    src = (byte *)grsegs[STARTTILE8];
    if (!src) return;

#if GRMODE == EGAGR
    srcofs = tile * 32; /* 8x8 tiles, 4 planes, 1 byte per row per plane = 32 bytes */
    for (row = 0; row < 8; row++) {
        for (col = 0; col < 8; col++) {
            byte color = 0;
            int plane;
            for (plane = 0; plane < 4; plane++) {
                if (src[srcofs + plane * 8 + row] & (0x80 >> col))
                    color |= (1 << plane);
            }
            dstofs = ylookup[y + row] + x * 8 + col;
            SetPixel(dstofs, color);
        }
    }
#elif GRMODE == CGAGR
    srcofs = tile * 16; /* 8x8 tiles, 2 bytes per row = 16 bytes */
    for (row = 0; row < 8; row++) {
        for (col = 0; col < 8; col++) {
            int bytenum = col / 4;
            int shift = (3 - (col % 4)) * 2;
            byte color = (src[srcofs + row * 2 + bytenum] >> shift) & 0x03;
            dstofs = ylookup[y + row] + x * 4 + col;
            SetPixel(dstofs, color);
        }
    }
#endif
}

/* ===== Pixel drawing primitives ===== */

void VW_Plot(unsigned x, unsigned y, unsigned color) {
    SetPixel(bufferofs + ylookup[y] + x, color & 0x0F);
}

void VW_Hlin(unsigned xl, unsigned xh, unsigned y, unsigned color) {
    unsigned x;
    unsigned base = bufferofs + ylookup[y];
    color &= 0x0F;
    for (x = xl; x <= xh; x++)
        SetPixel(base + x, color);
}

void VW_Vlin(unsigned yl, unsigned yh, unsigned x, unsigned color) {
    unsigned y;
    color &= 0x0F;
    for (y = yl; y <= yh; y++)
        SetPixel(bufferofs + ylookup[y] + x, color);
}

void VW_Bar(unsigned x, unsigned y, unsigned width, unsigned height, unsigned color) {
    unsigned row;
    color &= 0x0F;
    for (row = 0; row < height; row++) {
        unsigned base = bufferofs + ylookup[y + row];
        unsigned col;
        for (col = x; col < x + width; col++)
            SetPixel(base + col, color);
    }
}

/* ===== String measurement and drawing ===== */

#if NUMFONT + NUMFONTM > 0
static void VWL_MeasureString(char *string, word *width, word *height,
    fontstruct *font) {
    *height = font->height;
    *width = 0;
    for (; *string; string++)
        *width += font->width[(byte)*string];
}

void VW_MeasurePropString(char *string, word *width, word *height) {
    fontstruct *font = (fontstruct *)grsegs[STARTFONT + fontnumber];
    if (font)
        VWL_MeasureString(string, width, height, font);
    else {
        *width = strlen(string) * 8;
        *height = 8;
    }
}

void VW_MeasureMPropString(char *string, word *width, word *height) {
    fontstruct *font = (fontstruct *)grsegs[STARTFONTM + fontnumber];
    if (font)
        VWL_MeasureString(string, width, height, font);
    else {
        *width = strlen(string) * 8;
        *height = 8;
    }
}
#endif

/*
 * VW_DrawPropString - Draw a proportional font string.
 * Font format in EGA: for each character, the font data is stored at
 * font->location[ch], with width font->width[ch] and height font->height.
 * The data is in EGA planar format.
 */
void VW_DrawPropString(char *string) {
    fontstruct *font;
    byte *fontsrc;
    int ch_width, ch_height;
    unsigned destofs;
    int total_width = 0;

    font = (fontstruct *)grsegs[STARTFONT + fontnumber];
    if (!font) return;

    fontsrc = (byte *)font;
    ch_height = font->height;
    destofs = bufferofs + ylookup[py] + px;

    while (*string) {
        byte ch = (byte)*string++;
        int cw = font->width[ch];
        int loc = font->location[ch];
        int row, col;

        if (cw == 0) continue;

        /* Simplified font drawing: assume chunky pixel data after header */
        for (row = 0; row < ch_height; row++) {
            for (col = 0; col < cw; col++) {
                /* Read font pixel from planar data */
#if GRMODE == EGAGR
                int byteofs = loc + row * ((cw + 7) / 8);
                int bitpos = 7 - (col % 8);
                byte color = 0;
                int plane;
                int planesize = ((cw + 7) / 8) * ch_height;
                int bytenum = col / 8;

                for (plane = 0; plane < 4; plane++) {
                    byte b = fontsrc[loc + plane * planesize + row * ((cw + 7) / 8) + bytenum];
                    if (b & (1 << bitpos))
                        color |= (1 << plane);
                }
#else
                byte color = fontcolor;
#endif
                if (color) {
                    if (pdrawmode) {
                        /* XOR mode */
                        byte existing = GetPixel(destofs + ylookup[row] + total_width + col);
                        SetPixel(destofs + ylookup[row] + total_width + col, existing ^ color);
                    } else {
                        SetPixel(destofs + ylookup[row] + total_width + col, fontcolor);
                    }
                }
            }
        }
        total_width += cw;
    }

    bufferwidth = (total_width + 7) / 8;
    bufferheight = ch_height;
}

void VW_DrawMPropString(char *string) {
    /* Masked proportional string - similar to DrawPropString but with mask */
    VW_DrawPropString(string);
}

/* ===== Pics and Sprites ===== */

#if NUMPICS > 0
void VW_DrawPic(unsigned x, unsigned y, unsigned chunknum) {
    int picnum = chunknum - STARTPICS;
    memptr source;
    unsigned dest, width, height;

    source = grsegs[chunknum];
    dest = ylookup[y] + x + bufferofs;
    width = pictable[picnum].width;
    height = pictable[picnum].height;

    VW_MemToScreen(source, dest, width, height);
}
#endif

#if NUMPICM > 0
void VW_DrawMPic(unsigned x, unsigned y, unsigned chunknum) {
    int picnum = chunknum - STARTPICM;
    memptr source;
    unsigned dest, width, height;

    source = grsegs[chunknum];
    dest = ylookup[y] + x + bufferofs;
    width = picmtable[picnum].width;
    height = picmtable[picnum].height;

    VW_MaskBlock(source, 0, dest, width, height, width * height);
}

void VW_ClipDrawMPic(unsigned x, int y, unsigned chunknum) {
    int picnum = chunknum - STARTPICM;
    memptr source;
    unsigned dest, width, ofs, plane;
    int height;

    source = grsegs[chunknum];
    width = picmtable[picnum].width;
    height = picmtable[picnum].height;
    plane = width * height;

    ofs = 0;
    if (y < 0) {
        ofs = -y * width;
        height += y;
        y = 0;
    } else if (y + height > 216) {
        height -= (y - 216);
    }
    dest = ylookup[y] + x + bufferofs;
    if (height < 1) return;

    VW_MaskBlock(source, ofs, dest, width, height, plane);
}
#endif

#if NUMSPRITES > 0
void VW_DrawSprite(int x, int y, unsigned chunknum) {
    spritetabletype *spr;
    spritetype *block;
    unsigned dest, shift;

    spr = &spritetable[chunknum - STARTSPRITES];
    block = (spritetype *)grsegs[chunknum];
    if (!block) return;

    y += spr->orgy >> G_P_SHIFT;
    x += spr->orgx >> G_P_SHIFT;

#if GRMODE == EGAGR
    shift = (x & 7) / 2;
#elif GRMODE == CGAGR
    shift = 0;
#endif

    dest = bufferofs + ylookup[y];
    if (x >= 0)
        dest += x / SCREENXDIV;
    else
        dest += (x + 1) / SCREENXDIV;

    VW_MaskBlock((memptr)block, block->sourceoffset[shift], dest,
        block->width[shift], spr->height, block->planesize[shift]);
}
#endif

/* ===== Double buffer management ===== */

void VW_InitDoubleBuffer(void) {
    VW_SetScreen(displayofs + panadjust, 0);
}

void VW_FixRefreshBuffer(void) {
#if GRMODE == EGAGR
    VW_ScreenToScreen(displayofs, bufferofs,
        PORTTILESWIDE * 4 * CHARWIDTH, (PORTTILESHIGH - 1) * 16);
#endif
}

void VW_QuitDoubleBuffer(void) {
}

/* Update block tracking */
extern unsigned uwidthtable[PORTTILESHIGH];
extern byte *updateptr;

int VW_MarkUpdateBlock(int x1, int y1, int x2, int y2) {
    int x, y, xt1, yt1, xt2, yt2, nextline;
    byte *mark;

    #define PIXTOBLOCK 4

    xt1 = x1 >> PIXTOBLOCK;
    yt1 = y1 >> PIXTOBLOCK;
    xt2 = x2 >> PIXTOBLOCK;
    yt2 = y2 >> PIXTOBLOCK;

    if (xt1 < 0) xt1 = 0;
    else if (xt1 >= UPDATEWIDE - 1) return 0;

    if (yt1 < 0) yt1 = 0;
    else if (yt1 > UPDATEHIGH) return 0;

    if (xt2 < 0) return 0;
    else if (xt2 >= UPDATEWIDE - 1) xt2 = UPDATEWIDE - 2;

    if (yt2 < 0) return 0;
    else if (yt2 >= UPDATEHIGH) yt2 = UPDATEHIGH - 1;

    if (!updateptr) return 1;

    mark = updateptr + uwidthtable[yt1] + xt1;
    nextline = UPDATEWIDE - (xt2 - xt1) - 1;

    for (y = yt1; y <= yt2; y++) {
        for (x = xt1; x <= xt2; x++)
            *mark++ = 1;
        mark += nextline;
    }

    return 1;
    #undef PIXTOBLOCK
}

void VW_UpdateScreen(void) {
    /* For the Linux port, we present the full screen each frame */
    Platform_Present();
}

void VW_CGAFullUpdate(void) {
    Platform_Present();

    if (updateptr) {
        /* Clear update array */
        byte *baseupdateptr_local = updateptr;
        memset(baseupdateptr_local, 0, UPDATEWIDE * UPDATEHIGH);
        *(unsigned *)(updateptr + UPDATEWIDE * PORTTILESHIGH) = UPDATETERMINATE;
    }
}

/* ===== Cursor routines ===== */

void VW_ShowCursor(void) { cursorvisible++; }
void VW_HideCursor(void) { cursorvisible--; }
void VW_MoveCursor(int x, int y) { cursorx = x; cursory = y; }

void VW_SetCursor(int spritenum) {
    VW_FreeCursor();
    cursornumber = spritenum;
    CA_CacheGrChunk(spritenum);
    MM_SetLock(&grsegs[spritenum], true);
    cursorwidth = spritetable[spritenum - STARTSPRITES].width + 1;
    cursorheight = spritetable[spritenum - STARTSPRITES].height;
    MM_GetPtr(&cursorsave, cursorwidth * cursorheight * 5);
    MM_SetLock(&cursorsave, true);
}

void VW_FreeCursor(void) {
    if (cursornumber) {
        MM_SetLock(&grsegs[cursornumber], false);
        MM_SetPurge(&grsegs[cursornumber], 3);
        MM_SetLock(&cursorsave, false);
        MM_FreePtr(&cursorsave);
        cursornumber = 0;
    }
}

/* ===== Buffered drawing wrappers ===== */

void VWB_DrawTile8(int x, int y, int tile) {
    x += pansx;
    y += pansy;
    if (VW_MarkUpdateBlock(x & SCREENXMASK, y, (x & SCREENXMASK) + 7, y + 7))
        VW_DrawTile8(x / SCREENXDIV, y, tile);
}

void VWB_DrawTile8M(int x, int y, int tile) {
    int xb;
    x += pansx;
    y += pansy;
    xb = x / SCREENXDIV;
    if (VW_MarkUpdateBlock(x & SCREENXMASK, y, (x & SCREENXMASK) + 7, y + 7))
        VW_DrawTile8M(xb, y, tile);
}

void VWB_DrawTile16(int x, int y, int tile) {
    x += pansx;
    y += pansy;
    if (VW_MarkUpdateBlock(x & SCREENXMASK, y, (x & SCREENXMASK) + 15, y + 15))
        VW_DrawTile16(x / SCREENXDIV, y, tile);
}

void VWB_DrawTile16M(int x, int y, int tile) {
    int xb;
    x += pansx;
    y += pansy;
    xb = x / SCREENXDIV;
    if (VW_MarkUpdateBlock(x & SCREENXMASK, y, (x & SCREENXMASK) + 15, y + 15))
        VW_DrawTile16M(xb, y, tile);
}

#if NUMPICS
void VWB_DrawPic(int x, int y, int chunknum) {
    int picnum = chunknum - STARTPICS;
    memptr source;
    unsigned dest, width, height;

    x += pansx;
    y += pansy;
    x /= SCREENXDIV;

    source = grsegs[chunknum];
    dest = ylookup[y] + x + bufferofs;
    width = pictable[picnum].width;
    height = pictable[picnum].height;

    if (VW_MarkUpdateBlock(x * SCREENXDIV, y, (x + width) * SCREENXDIV - 1, y + height - 1))
        VW_MemToScreen(source, dest, width, height);
}
#endif

#if NUMPICM > 0
void VWB_DrawMPic(int x, int y, int chunknum) {
    int picnum = chunknum - STARTPICM;
    memptr source;
    unsigned dest, width, height;

    x += pansx;
    y += pansy;
    x /= SCREENXDIV;

    source = grsegs[chunknum];
    dest = ylookup[y] + x + bufferofs;
    width = picmtable[picnum].width;
    height = picmtable[picnum].height;

    if (VW_MarkUpdateBlock(x * SCREENXDIV, y, (x + width) * SCREENXDIV - 1, y + height - 1))
        VW_MaskBlock(source, 0, dest, width, height, width * height);
}
#endif

void VWB_Bar(int x, int y, int width, int height, int color) {
    x += pansx;
    y += pansy;
    if (VW_MarkUpdateBlock(x, y, x + width, y + height - 1))
        VW_Bar(x, y, width, height, color);
}

#if NUMFONT
void VWB_DrawPropString(char *string) {
    int x, y;
    x = px + pansx;
    y = py + pansy;
    VW_DrawPropString(string);
    VW_MarkUpdateBlock(x, y, x + bufferwidth * 8 - 1, y + bufferheight - 1);
}
#endif

#if NUMFONTM
void VWB_DrawMPropString(char *string) {
    int x, y;
    x = px + pansx;
    y = py + pansy;
    VW_DrawMPropString(string);
    VW_MarkUpdateBlock(x, y, x + bufferwidth * 8 - 1, y + bufferheight - 1);
}
#endif

#if NUMSPRITES
void VWB_DrawSprite(int x, int y, int chunknum) {
    spritetabletype *spr;
    spritetype *block;
    unsigned dest, shift, width, height;

    x += pansx;
    y += pansy;

    spr = &spritetable[chunknum - STARTSPRITES];
    block = (spritetype *)grsegs[chunknum];
    if (!block) return;

    y += spr->orgy >> G_P_SHIFT;
    x += spr->orgx >> G_P_SHIFT;

#if GRMODE == EGAGR
    shift = (x & 7) / 2;
#elif GRMODE == CGAGR
    shift = 0;
#endif

    dest = bufferofs + ylookup[y];
    if (x >= 0)
        dest += x / SCREENXDIV;
    else
        dest += (x + 1) / SCREENXDIV;

    width = block->width[shift];
    height = spr->height;

    if (VW_MarkUpdateBlock(x & SCREENXMASK, y,
        (x & SCREENXMASK) + width * SCREENXDIV - 1, y + height - 1))
        VW_MaskBlock((memptr)block, block->sourceoffset[shift], dest,
            width, height, block->planesize[shift]);
}
#endif

void VWB_Plot(int x, int y, int color) {
    x += pansx;
    y += pansy;
    if (VW_MarkUpdateBlock(x, y, x, y))
        VW_Plot(x, y, color);
}

void VWB_Hlin(int x1, int x2, int y, int color) {
    x1 += pansx;
    x2 += pansx;
    y += pansy;
    if (VW_MarkUpdateBlock(x1, y, x2, y))
        VW_Hlin(x1, x2, y, color);
}

void VWB_Vlin(int y1, int y2, int x, int color) {
    x += pansx;
    y1 += pansy;
    y2 += pansy;
    if (VW_MarkUpdateBlock(x, y1, x, y2))
        VW_Vlin(y1, y2, x, color);
}

/* ===== main() wrapper ===== */
/* The original code uses void main(void); we need int main(int, char**) */
extern void keen_main(void);  /* We'll rename the original main */
