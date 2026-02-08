/*
 * Commander Keen 4-6 Linux Port
 * Platform abstraction layer
 *
 * Replaces DOS-specific types, macros, and constructs with
 * portable equivalents for modern Linux/SDL2 compilation.
 *
 * Copyright (C) 2021 K1n9_Duk3 (original reconstruction)
 * Linux port additions are under the same GPL v2 license.
 */

#ifndef __ID_PLATFORM_H__
#define __ID_PLATFORM_H__

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>

#include <SDL.h>

/* ===== DOS type compatibility ===== */

/* Fundamental types matching Borland C 16-bit sizes */
typedef enum { false_val, true_val } boolean_type;
#ifndef __cplusplus
typedef int boolean;
#define false 0
#define true 1
#endif

typedef uint8_t   byte;
typedef uint16_t  word;
typedef uint32_t  longword;
typedef byte     *Ptr;

typedef struct { int x, y; } Point;
typedef struct { Point ul, lr; } Rect;

#define nil NULL

/* SDL-style integer types (used in CK_DEF.H) */
typedef uint16_t Uint16;
typedef int16_t  Sint16;
typedef uint8_t  Uint8;
typedef int8_t   Sint8;
typedef uint32_t Uint32;
typedef int32_t  Sint32;

/* ===== DOS keyword elimination ===== */

/* Far/near/seg pointers are flat on modern systems */
#define far
#define near
#define _seg
#define huge
#define _seg
#define interrupt
#define cdecl
#define pascal

/* Segment/offset macros - treat pointers as flat addresses */
#define FP_SEG(p)   ((unsigned)(uintptr_t)(p))
#define FP_OFF(p)   ((unsigned)0)
#define MK_FP(s, o) ((void *)(uintptr_t)((s) + (o)))

/* memptr: In DOS this was 'void _seg *' (segment pointer).
   On Linux it's just a void pointer. */
typedef void *memptr;

/* ===== DOS I/O port stubs ===== */
/* These are no-ops on Linux; hardware access is done through SDL2 */
static inline void outportb(unsigned port, unsigned char val) { (void)port; (void)val; }
static inline unsigned char inportb(unsigned port) { (void)port; return 0; }
static inline void outport(unsigned port, unsigned val) { (void)port; (void)val; }
static inline unsigned inport(unsigned port) { (void)port; return 0; }

/* ===== DOS inline assembly stubs ===== */
/* All 'asm' keywords in the original code need to be replaced.
   These macros make them compile away silently. */
#define asm
#define __asm
#define geninterrupt(x)

/* ===== DOS BIOS/interrupt stubs ===== */
#define bioskey(x) 0
#define _AX 0
#define _AH 0
#define _AL 0
#define _BX 0
#define _BH 0
#define _BL 0
#define _CX 0
#define _CH 0
#define _CL 0
#define _DX 0
#define _DH 0
#define _DL 0
#define _SI 0
#define _DI 0
#define _ES 0
#define _DS 0
#define _BP 0

#define getvect(x) NULL
#define setvect(x, y)
#define peek(s, o) 0
#define peekb(s, o) 0
#define poke(s, o, v)
#define pokeb(s, o, v)

/* ===== DOS memory functions ===== */
#define movedata(ss, so, ds, do_, n) memmove((void*)(uintptr_t)((ds)*16+(do_)), (void*)(uintptr_t)((ss)*16+(so)), (n))
#define _fmemcpy memcpy
#define _fmemset memset
#define _fmemmove memmove
#define farmalloc(s) malloc(s)
#define farfree(p) free(p)
#define coreleft() (1024*1024)       /* Report 1MB free */
#define farcoreleft() (4*1024*1024)  /* Report 4MB free */

/* ===== DOS file functions ===== */
#define O_BINARY 0
#define filelength(h) lseek(h, 0, SEEK_END); lseek(h, 0, SEEK_SET)

static inline long dos_filelength(int handle) {
    long cur = lseek(handle, 0, SEEK_CUR);
    long end = lseek(handle, 0, SEEK_END);
    lseek(handle, cur, SEEK_SET);
    return end;
}

/* ===== DOS console stubs ===== */
#define gotoxy(x, y)
#define getch() getchar()
#define cputs(s) fputs(s, stdout)
#define cprintf printf
#define clrscr()

/* ===== DOS process stubs ===== */
#define execlp(a, ...) ((void)0)

/* ===== Borland C pragma stubs ===== */
#define pragma

/* ===== Argc/Argv compatibility ===== */
/* Borland uses _argc/_argv */
extern int _argc;
extern char **_argv;

/* ===== Graphics mode constants ===== */
#define TEXTGR 0
#define CGAGR  1
#define EGAGR  2
#define VGAGR  3

/* ===== Screen dimensions ===== */
/* Virtual screen size in the original EGA engine */
#define SCREEN_WIDTH   320
#define SCREEN_HEIGHT  200
#define SCREEN_SCALE   3    /* Default scale factor */

/* ===== SDL2 globals ===== */
extern SDL_Window   *sdl_window;
extern SDL_Renderer *sdl_renderer;
extern SDL_Texture  *sdl_texture;

/* Platform initialization/shutdown (called from VW_Startup/Shutdown) */
void Platform_Init(void);
void Platform_Shutdown(void);
void Platform_Present(void);

/* Timer functions */
longword Platform_GetTicks(void);  /* Returns time in 70Hz ticks */
void Platform_Delay(unsigned ms);

#endif /* __ID_PLATFORM_H__ */
