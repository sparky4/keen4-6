/*
 * Commander Keen 4-6 Linux Port
 * Master include header - replaces per-game ID_HEADS.H / ID_GLOB.H
 *
 * This file is included instead of the original ID_HEADS.H when
 * building for Linux. It provides all necessary type definitions,
 * platform abstractions, and subsystem headers.
 */

#ifndef __ID_HEADS_LINUX_H__
#define __ID_HEADS_LINUX_H__

/* Platform abstraction (types, macros, SDL2) */
#include "id_platform.h"

/* ===== Game identity ===== */
#ifndef KEEN
#define KEEN
#endif

/* ===== Type system guards ===== */
/* These guards prevent original headers from trying to include
   ID_TYPES.H, ID_GLOB.H etc. which don't exist on Linux.
   Our types are already defined in id_platform.h. */
#define __TYPES__
#define __ID_GLOB__

/* ===== Graphics mode setup ===== */
#ifndef GRMODE
#define GRMODE EGAGR
#endif

#if GRMODE == EGAGR
#define GREXT "EGA"
#elif GRMODE == CGAGR
#define GREXT "CGA"
#endif

/* ===== Episode-specific headers ===== */
/* Graphics chunk headers (just #defines, no portability issues) */
#if defined(KEEN4)
#define EXTENSION "CK4"
#include "GFXE_CK4.H"
#elif defined(KEEN5)
#define EXTENSION "CK5"
#include "GFXE_CK5.H"
#elif defined(KEEN6)
#define EXTENSION "CK6"
#include "GFXE_CK6.H"
#endif

/* Audio headers - using local Linux copies (in src/) with Borland
   compile-time enum checks removed. The src/ directory comes first
   in the include path, so these override the originals. */
#if defined(KEEN4)
#include "AUDIOCK4.H"
#elif defined(KEEN5)
#include "AUDIOCK5.H"
#elif defined(KEEN6)
#include "AUDIOCK6.H"
#endif

/* The original intro screen data - provide a stub */
extern char introscn;

/* ===== Engine subsystem headers ===== */
/* Note: These include the ORIGINAL headers from KEEN4-6/ directory.
   The implementations are replaced by our Linux versions in src/.
   Our id_platform.h has already defined the DOS compatibility types
   and macros (#define far, #define _seg, etc.) that make these
   headers compile on Linux. */

#include "ID_MM.H"
#include "ID_CA.H"
#include "ID_VW.H"

/* Override EGA hardware macros from ID_VW.H.
   The originals contain x86 inline assembly that won't compile on Linux.
   Replace them with no-ops since we use SDL2 for all rendering. */
#undef EGAWRITEMODE
#undef EGABITMASK
#undef EGAMAPMASK
#undef EGAREADMAP
#define EGAWRITEMODE(x)
#define EGABITMASK(x)
#define EGAMAPMASK(x)
#define EGAREADMAP(x)

#include "ID_RF.H"
#include "ID_IN.H"
#include "ID_SD.H"
#include "ID_US.H"

/* ===== Required function declarations ===== */
void Quit(char *error);

#endif /* __ID_HEADS_LINUX_H__ */
