# Commander Keen 4-6 - Linux Port

## Overview

This is a modernized Linux port of the reconstructed Commander Keen 4-6
source code. The original DOS code has been ported to use SDL2 for graphics,
input, and audio, replacing all DOS-specific hardware access, x86 assembly,
and Borland C++ constructs with portable C99 code.

## Requirements

- **Ubuntu Linux** (18.04 or later recommended)
- **CMake** 3.10+
- **GCC** or **Clang** C compiler
- **SDL2** development libraries
- **Original game data files** (not included - you need a legitimate copy)

### Install dependencies on Ubuntu:

```bash
sudo apt update
sudo apt install build-essential cmake libsdl2-dev
```

## Building

```bash
cd linux
mkdir build && cd build

# Build Keen 4 (default, EGA mode):
cmake ..
make

# Build Keen 5:
cmake .. -DKEEN_EPISODE=5
make

# Build Keen 6:
cmake .. -DKEEN_EPISODE=6
make

# Build CGA mode (any episode):
cmake .. -DKEEN_EPISODE=4 -DGRMODE=CGAGR
make
```

## Running

Place the original game data files in the same directory as the executable:
- `EGAGRAPH.CK4` (or CK5/CK6) - Graphics data
- `GAMEMAPS.CK4` (or CK5/CK6) - Map data
- `AUDIO.CK4` (or CK5/CK6) - Audio data
- `EGAHEAD.CK4` (or CK5/CK6) - Graphics header
- `MAPHEAD.CK4` (or CK5/CK6) - Map header
- `AUDIOHED.CK4` (or CK5/CK6) - Audio header
- `EGADICT.CK4` (or CK5/CK6) - Graphics dictionary

Then run:
```bash
./keen4    # or keen5, keen6
```

## Keyboard Controls

- **Arrow keys**: Move
- **Ctrl**: Jump
- **Alt**: Pogo / Fire
- **Space**: Status
- **F1-F10**: Function keys (same as original)
- **Escape**: Menu
- **F11**: Toggle fullscreen

## Architecture

The port replaces the following DOS subsystems with modern equivalents:

| Original (DOS)      | Linux Port           |
|---------------------|----------------------|
| ID_VW.C + ASM       | SDL2 software renderer with indexed color framebuffer |
| ID_RF.C + ASM       | Pure C refresh/scroll manager |
| ID_IN.C             | SDL2 keyboard, mouse, gamepad |
| ID_SD.C             | SDL2 audio (PC speaker emulation) |
| ID_MM.C             | Standard malloc/free |
| ID_CA.C             | Portable file I/O with Huffman/RLEW/Carmack decompression in C |
| Borland C++ types   | stdint.h fixed-width types |
| far/near/seg ptrs   | Flat memory model |
| x86 inline assembly | Pure C implementations |

## License

GNU General Public License v2 (same as original reconstruction)
