/*
 * Commander Keen 4-6 Linux Port
 * Input Manager - replaces ID_IN.C
 *
 * Uses SDL2 for keyboard, mouse, and gamepad input.
 * Maps SDL keycodes to the original DOS scan codes.
 *
 * Original: Copyright (C) 2021 K1n9_Duk3
 * Linux port under GPL v2.
 */

#include "id_heads_linux.h"

/* ===== Global variables ===== */
boolean    Keyboard[NumCodes];
boolean    JoysPresent[MaxJoys];
boolean    MousePresent;
boolean    Paused;
char       LastASCII;
ScanCode   LastScan;
KeyboardDef KbdDefs[MaxKbds] = {{0x1d, 0x38, 0x47, 0x48, 0x49, 0x4b, 0x4d, 0x4f, 0x50, 0x51}};
JoystickDef JoyDefs[MaxJoys];
ControlType Controls[MaxPlayers];
boolean    GravisGamepad;
word       GravisAction[4];
word       GravisMap[4];

Demo       DemoMode = demo_Off;
byte       *DemoBuffer;
word       DemoOffset, DemoSize;

/* ===== Local variables ===== */
static boolean IN_Started;
static void (*INL_KeyHook)(void);

/* SDL gamepad */
static SDL_GameController *sdl_gamepad = NULL;

/* Direction lookup table */
static Direction DirTable[] = {
    dir_NorthWest, dir_North,  dir_NorthEast,
    dir_West,      dir_None,   dir_East,
    dir_SouthWest, dir_South,  dir_SouthEast
};

/* SDL scancode to DOS scancode mapping */
static ScanCode SDLToDOS(SDL_Scancode sdlsc) {
    switch (sdlsc) {
    case SDL_SCANCODE_ESCAPE:     return 0x01;
    case SDL_SCANCODE_1:          return 0x02;
    case SDL_SCANCODE_2:          return 0x03;
    case SDL_SCANCODE_3:          return 0x04;
    case SDL_SCANCODE_4:          return 0x05;
    case SDL_SCANCODE_5:          return 0x06;
    case SDL_SCANCODE_6:          return 0x07;
    case SDL_SCANCODE_7:          return 0x08;
    case SDL_SCANCODE_8:          return 0x09;
    case SDL_SCANCODE_9:          return 0x0a;
    case SDL_SCANCODE_0:          return 0x0b;
    case SDL_SCANCODE_MINUS:      return 0x0c;
    case SDL_SCANCODE_EQUALS:     return 0x0d;
    case SDL_SCANCODE_BACKSPACE:  return 0x0e;
    case SDL_SCANCODE_TAB:        return 0x0f;
    case SDL_SCANCODE_Q:          return 0x10;
    case SDL_SCANCODE_W:          return 0x11;
    case SDL_SCANCODE_E:          return 0x12;
    case SDL_SCANCODE_R:          return 0x13;
    case SDL_SCANCODE_T:          return 0x14;
    case SDL_SCANCODE_Y:          return 0x15;
    case SDL_SCANCODE_U:          return 0x16;
    case SDL_SCANCODE_I:          return 0x17;
    case SDL_SCANCODE_O:          return 0x18;
    case SDL_SCANCODE_P:          return 0x19;
    case SDL_SCANCODE_LEFTBRACKET: return 0x1a;
    case SDL_SCANCODE_RIGHTBRACKET: return 0x1b;
    case SDL_SCANCODE_RETURN:     return 0x1c;
    case SDL_SCANCODE_LCTRL:
    case SDL_SCANCODE_RCTRL:      return 0x1d;
    case SDL_SCANCODE_A:          return 0x1e;
    case SDL_SCANCODE_S:          return 0x1f;
    case SDL_SCANCODE_D:          return 0x20;
    case SDL_SCANCODE_F:          return 0x21;
    case SDL_SCANCODE_G:          return 0x22;
    case SDL_SCANCODE_H:          return 0x23;
    case SDL_SCANCODE_J:          return 0x24;
    case SDL_SCANCODE_K:          return 0x25;
    case SDL_SCANCODE_L:          return 0x26;
    case SDL_SCANCODE_SEMICOLON:  return 0x27;
    case SDL_SCANCODE_APOSTROPHE: return 0x28;
    case SDL_SCANCODE_GRAVE:      return 0x29;
    case SDL_SCANCODE_LSHIFT:     return 0x2a;
    case SDL_SCANCODE_BACKSLASH:  return 0x2b;
    case SDL_SCANCODE_Z:          return 0x2c;
    case SDL_SCANCODE_X:          return 0x2d;
    case SDL_SCANCODE_C:          return 0x2e;
    case SDL_SCANCODE_V:          return 0x2f;
    case SDL_SCANCODE_B:          return 0x30;
    case SDL_SCANCODE_N:          return 0x31;
    case SDL_SCANCODE_M:          return 0x32;
    case SDL_SCANCODE_COMMA:      return 0x33;
    case SDL_SCANCODE_PERIOD:     return 0x34;
    case SDL_SCANCODE_SLASH:      return 0x35;
    case SDL_SCANCODE_RSHIFT:     return 0x36;
    case SDL_SCANCODE_LALT:
    case SDL_SCANCODE_RALT:       return 0x38;
    case SDL_SCANCODE_SPACE:      return 0x39;
    case SDL_SCANCODE_CAPSLOCK:   return 0x3a;
    case SDL_SCANCODE_F1:         return 0x3b;
    case SDL_SCANCODE_F2:         return 0x3c;
    case SDL_SCANCODE_F3:         return 0x3d;
    case SDL_SCANCODE_F4:         return 0x3e;
    case SDL_SCANCODE_F5:         return 0x3f;
    case SDL_SCANCODE_F6:         return 0x40;
    case SDL_SCANCODE_F7:         return 0x41;
    case SDL_SCANCODE_F8:         return 0x42;
    case SDL_SCANCODE_F9:         return 0x43;
    case SDL_SCANCODE_F10:        return 0x44;
    case SDL_SCANCODE_HOME:       return 0x47;
    case SDL_SCANCODE_UP:         return 0x48;
    case SDL_SCANCODE_PAGEUP:     return 0x49;
    case SDL_SCANCODE_LEFT:       return 0x4b;
    case SDL_SCANCODE_RIGHT:      return 0x4d;
    case SDL_SCANCODE_END:        return 0x4f;
    case SDL_SCANCODE_DOWN:       return 0x50;
    case SDL_SCANCODE_PAGEDOWN:   return 0x51;
    case SDL_SCANCODE_INSERT:     return 0x52;
    case SDL_SCANCODE_DELETE:     return 0x53;
    case SDL_SCANCODE_F11:        return 0x57;
    case SDL_SCANCODE_F12:        return 0x58;
    case SDL_SCANCODE_PAUSE:      return 0x45;
    default:                       return sc_None;
    }
}

/* Get ASCII char from SDL key event */
static char SDLToASCII(SDL_Keycode key, int shifted) {
    if (key >= SDLK_a && key <= SDLK_z)
        return shifted ? (key - SDLK_a + 'A') : (key - SDLK_a + 'a');
    if (key >= SDLK_0 && key <= SDLK_9) {
        if (shifted) {
            const char *shifted_nums = ")!@#$%^&*(";
            return shifted_nums[key - SDLK_0];
        }
        return key;
    }
    switch (key) {
    case SDLK_RETURN:    return '\r';
    case SDLK_ESCAPE:    return 0x1b;
    case SDLK_SPACE:     return ' ';
    case SDLK_BACKSPACE: return 8;
    case SDLK_TAB:       return 9;
    case SDLK_DELETE:    return 127;
    case SDLK_MINUS:     return shifted ? '_' : '-';
    case SDLK_EQUALS:    return shifted ? '+' : '=';
    case SDLK_COMMA:     return shifted ? '<' : ',';
    case SDLK_PERIOD:    return shifted ? '>' : '.';
    case SDLK_SLASH:     return shifted ? '?' : '/';
    case SDLK_SEMICOLON: return shifted ? ':' : ';';
    case SDLK_QUOTE:     return shifted ? '"' : '\'';
    default:             return 0;
    }
}

/* Process SDL events and update input state */
void IN_PumpEvents(void) {
    SDL_Event ev;

    while (SDL_PollEvent(&ev)) {
        switch (ev.type) {
        case SDL_QUIT:
            Quit(NULL);
            break;

        case SDL_KEYDOWN: {
            ScanCode sc = SDLToDOS(ev.key.keysym.scancode);
            if (sc != sc_None && sc < NumCodes) {
                Keyboard[sc] = true;
                LastScan = sc;

                int shifted = (ev.key.keysym.mod & (KMOD_LSHIFT | KMOD_RSHIFT)) != 0;
                char ascii = SDLToASCII(ev.key.keysym.sym, shifted);
                if (ascii)
                    LastASCII = ascii;
            }

            /* Handle F11 for fullscreen toggle */
            if (ev.key.keysym.scancode == SDL_SCANCODE_F11) {
                static int fullscreen = 0;
                fullscreen = !fullscreen;
                SDL_SetWindowFullscreen(sdl_window,
                    fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
            }

            if (INL_KeyHook)
                INL_KeyHook();
            break;
        }

        case SDL_KEYUP: {
            ScanCode sc = SDLToDOS(ev.key.keysym.scancode);
            if (sc != sc_None && sc < NumCodes)
                Keyboard[sc] = false;
            break;
        }

        case SDL_CONTROLLERBUTTONDOWN:
        case SDL_CONTROLLERBUTTONUP:
            /* Gamepad support handled in ReadControl */
            break;

        case SDL_CONTROLLERDEVICEADDED:
            if (!sdl_gamepad && SDL_IsGameController(ev.cdevice.which)) {
                sdl_gamepad = SDL_GameControllerOpen(ev.cdevice.which);
                JoysPresent[0] = (sdl_gamepad != NULL);
            }
            break;

        case SDL_CONTROLLERDEVICEREMOVED:
            if (sdl_gamepad) {
                SDL_GameControllerClose(sdl_gamepad);
                sdl_gamepad = NULL;
                JoysPresent[0] = false;
            }
            break;
        }
    }
}

/* ===== Public API ===== */

void IN_Startup(void) {
    int i;
    boolean checkjoys = true, checkmouse = true;

    if (IN_Started)
        return;

    IN_ClearKeysDown();

    MousePresent = true; /* SDL always provides mouse */

    /* Initialize gamepad subsystem */
    SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER);
    for (i = 0; i < SDL_NumJoysticks(); i++) {
        if (SDL_IsGameController(i) && !sdl_gamepad) {
            sdl_gamepad = SDL_GameControllerOpen(i);
            JoysPresent[0] = (sdl_gamepad != NULL);
            break;
        }
    }

    IN_Started = true;
}

void IN_Shutdown(void) {
    if (!IN_Started)
        return;

    if (sdl_gamepad) {
        SDL_GameControllerClose(sdl_gamepad);
        sdl_gamepad = NULL;
    }

    IN_Started = false;
}

void IN_Default(boolean gotit, ControlType in) {
    if (!gotit ||
        ((in == ctrl_Joystick1) && !JoysPresent[0]) ||
        ((in == ctrl_Joystick2) && !JoysPresent[1]) ||
        ((in == ctrl_Mouse) && !MousePresent))
        in = ctrl_Keyboard1;
    IN_SetControlType(0, in);
}

void IN_SetKeyHook(void (*hook)()) {
    INL_KeyHook = hook;
}

void IN_ClearKeysDown(void) {
    int i;
    LastScan = sc_None;
    LastASCII = key_None;
    for (i = 0; i < NumCodes; i++)
        Keyboard[i] = false;
}

void IN_ReadCursor(CursorInfo *info) {
    int dx, dy;
    Uint32 buttons;

    info->x = info->y = 0;
    info->button0 = info->button1 = false;

    IN_PumpEvents();

    if (MousePresent) {
        buttons = SDL_GetRelativeMouseState(&dx, &dy);
        info->x += dx;
        info->y += dy;
        if (buttons & SDL_BUTTON(1)) info->button0 = true;
        if (buttons & SDL_BUTTON(3)) info->button1 = true;
    }
}

void IN_ReadControl(int player, ControlInfo *info) {
    boolean realdelta;
    byte dbyte;
    word buttons;
    int dx, dy;
    Motion mx, my;
    ControlType type;
    KeyboardDef *def;

    IN_PumpEvents();

    dx = dy = 0;
    mx = my = motion_None;
    buttons = 0;

    if (DemoMode == demo_Playback) {
        dbyte = DemoBuffer[DemoOffset + 1];
        my = (dbyte & 3) - 1;
        mx = ((dbyte >> 2) & 3) - 1;
        buttons = (dbyte >> 4) & 3;

        if (!(--DemoBuffer[DemoOffset])) {
            DemoOffset += 2;
            if (DemoOffset >= DemoSize)
                DemoMode = demo_PlayDone;
        }
        realdelta = false;
    } else if (DemoMode == demo_PlayDone) {
        Quit("Demo playback exceeded");
    } else {
        switch (type = Controls[player]) {
        case ctrl_Keyboard1:
        case ctrl_Keyboard2:
            def = &KbdDefs[type - ctrl_Keyboard];

            if (Keyboard[def->upleft])
                mx = motion_Left, my = motion_Up;
            else if (Keyboard[def->upright])
                mx = motion_Right, my = motion_Up;
            else if (Keyboard[def->downleft])
                mx = motion_Left, my = motion_Down;
            else if (Keyboard[def->downright])
                mx = motion_Right, my = motion_Down;

            if (Keyboard[def->up])
                my = motion_Up;
            else if (Keyboard[def->down])
                my = motion_Down;

            if (Keyboard[def->left])
                mx = motion_Left;
            else if (Keyboard[def->right])
                mx = motion_Right;

            if (Keyboard[def->button0])
                buttons += 1 << 0;
            if (Keyboard[def->button1])
                buttons += 1 << 1;
            realdelta = false;
            break;

        case ctrl_Joystick1:
        case ctrl_Joystick2:
            if (sdl_gamepad) {
                int ax = SDL_GameControllerGetAxis(sdl_gamepad, SDL_CONTROLLER_AXIS_LEFTX);
                int ay = SDL_GameControllerGetAxis(sdl_gamepad, SDL_CONTROLLER_AXIS_LEFTY);
                dx = ax / 256;
                dy = ay / 256;
                if (SDL_GameControllerGetButton(sdl_gamepad, SDL_CONTROLLER_BUTTON_A))
                    buttons |= 1;
                if (SDL_GameControllerGetButton(sdl_gamepad, SDL_CONTROLLER_BUTTON_B))
                    buttons |= 2;
                /* D-pad support */
                if (SDL_GameControllerGetButton(sdl_gamepad, SDL_CONTROLLER_BUTTON_DPAD_UP))
                    dy = -127;
                if (SDL_GameControllerGetButton(sdl_gamepad, SDL_CONTROLLER_BUTTON_DPAD_DOWN))
                    dy = 127;
                if (SDL_GameControllerGetButton(sdl_gamepad, SDL_CONTROLLER_BUTTON_DPAD_LEFT))
                    dx = -127;
                if (SDL_GameControllerGetButton(sdl_gamepad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT))
                    dx = 127;
            }
            realdelta = true;
            break;

        case ctrl_Mouse: {
            int mdx, mdy;
            Uint32 mb = SDL_GetRelativeMouseState(&mdx, &mdy);
            dx = mdx;
            dy = mdy;
            if (mb & SDL_BUTTON(1)) buttons |= 1;
            if (mb & SDL_BUTTON(3)) buttons |= 2;
            realdelta = true;
            break;
        }
        default:
            realdelta = false;
            break;
        }
    }

    if (realdelta) {
        mx = (dx < 0) ? motion_Left : ((dx > 0) ? motion_Right : motion_None);
        my = (dy < 0) ? motion_Up   : ((dy > 0) ? motion_Down  : motion_None);
    } else {
        dx = mx * 127;
        dy = my * 127;
    }

    info->x = dx;
    info->xaxis = mx;
    info->y = dy;
    info->yaxis = my;
    info->button0 = buttons & (1 << 0);
    info->button1 = buttons & (1 << 1);
    info->dir = DirTable[((my + 1) * 3) + (mx + 1)];

    if (DemoMode == demo_Record) {
        dbyte = (buttons << 4) | ((mx + 1) << 2) | (my + 1);
        if ((DemoBuffer[DemoOffset + 1] == dbyte) &&
            (DemoBuffer[DemoOffset] < 255))
            (DemoBuffer[DemoOffset])++;
        else {
            if (DemoOffset || DemoBuffer[DemoOffset])
                DemoOffset += 2;
            if (DemoOffset >= DemoSize)
                Quit("Demo buffer overflow");
            DemoBuffer[DemoOffset] = 1;
            DemoBuffer[DemoOffset + 1] = dbyte;
        }
    }
}

void IN_SetControlType(int player, ControlType type) {
    Controls[player] = type;
}

void IN_GetJoyAbs(word joy, word *xp, word *yp) {
    if (sdl_gamepad && joy == 0) {
        *xp = (SDL_GameControllerGetAxis(sdl_gamepad, SDL_CONTROLLER_AXIS_LEFTX) + 32768) / 13;
        *yp = (SDL_GameControllerGetAxis(sdl_gamepad, SDL_CONTROLLER_AXIS_LEFTY) + 32768) / 13;
    } else {
        *xp = *yp = 0;
    }
}

void IN_SetupJoy(word joy, word minx, word maxx, word miny, word maxy) {
    (void)joy; (void)minx; (void)maxx; (void)miny; (void)maxy;
}

word IN_GetJoyButtonsDB(word joy) {
    if (sdl_gamepad && joy == 0) {
        word buttons = 0;
        if (SDL_GameControllerGetButton(sdl_gamepad, SDL_CONTROLLER_BUTTON_A))
            buttons |= 1;
        if (SDL_GameControllerGetButton(sdl_gamepad, SDL_CONTROLLER_BUTTON_B))
            buttons |= 2;
        return buttons;
    }
    return 0;
}

boolean IN_StartDemoRecord(word bufsize) {
    if (!bufsize) return false;
    MM_GetPtr((memptr *)&DemoBuffer, bufsize);
    DemoMode = demo_Record;
    DemoSize = bufsize & ~1;
    DemoOffset = 0;
    DemoBuffer[0] = DemoBuffer[1] = 0;
    return true;
}

void IN_StartDemoPlayback(byte *buffer, word bufsize) {
    DemoBuffer = buffer;
    DemoMode = demo_Playback;
    DemoSize = bufsize & ~1;
    DemoOffset = 0;
}

void IN_StopDemo(void) {
    if ((DemoMode == demo_Record) && DemoOffset)
        DemoOffset += 2;
    DemoMode = demo_Off;
}

void IN_FreeDemoBuffer(void) {
    if (DemoBuffer)
        MM_FreePtr((memptr *)&DemoBuffer);
}

byte *IN_GetScanName(ScanCode scan) {
    static byte *names[] = {
        (byte *)"?", (byte *)"Esc", (byte *)"1", (byte *)"2", (byte *)"3",
        (byte *)"4", (byte *)"5", (byte *)"6", (byte *)"7", (byte *)"8",
        (byte *)"9", (byte *)"0", (byte *)"-", (byte *)"=", (byte *)"BkSp",
        (byte *)"Tab"
    };
    if (scan < 16) return names[scan];
    return (byte *)"?";
}

ScanCode IN_WaitForKey(void) {
    ScanCode result;
    while (!(result = LastScan))
        IN_PumpEvents();
    LastScan = 0;
    return result;
}

char IN_WaitForASCII(void) {
    char result;
    while (!(result = LastASCII))
        IN_PumpEvents();
    LastASCII = '\0';
    return result;
}

void IN_Ack(void) {
    IN_ClearKeysDown();
    LastScan = sc_None;
    IN_AckBack();
}

void IN_AckBack(void) {
    while (!LastScan) {
        IN_PumpEvents();
        SDL_Delay(10);
    }
    IN_ClearKey(LastScan);
    LastScan = sc_None;
}

boolean IN_IsUserInput(void) {
    IN_PumpEvents();
    return (LastScan != sc_None);
}

boolean IN_UserInput(longword delay, boolean clear) {
    longword starttime = Platform_GetTicks();

    do {
        IN_PumpEvents();
        if (IN_IsUserInput()) {
            if (clear)
                IN_AckBack();
            return true;
        }
        SDL_Delay(1);
    } while (Platform_GetTicks() - starttime < delay);
    return false;
}
