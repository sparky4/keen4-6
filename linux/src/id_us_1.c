/*
 * Commander Keen 4-6 Linux Port
 * User Manager Part 1 - replaces ID_US_1.C
 *
 * Handles user interface, config, save games, high scores, printing.
 *
 * Original: Copyright (C) 2021 K1n9_Duk3
 * Linux port under GPL v2.
 */

#include "id_heads_linux.h"

/* ===== Imports ===== */
extern boolean showscorebox;
#ifdef KEEN
extern boolean jerk;
extern boolean oldshooting;
extern ScanCode firescan;
#else
ScanCode firescan;
#endif

/* ===== Global variables ===== */
char     *abortprogram;
boolean  NoWait;
boolean  HighScoresDirty;
word     PrintX, PrintY;
word     WindowX, WindowY, WindowW, WindowH;

boolean  Button0, Button1, CursorBad;
int      CursorX, CursorY;

void (*USL_MeasureString)(char *, word *, word *) = VW_MeasurePropString;
void (*USL_DrawString)(char *) = VWB_DrawPropString;

boolean (*USL_SaveGame)(int);
boolean (*USL_LoadGame)(int);
void    (*USL_ResetGame)(void);

SaveGame Games[MaxSaveGames];
HighScore Scores[MaxScores] = {
    {"Id Software - '91", 10000, 0},
    {"", 10000, 0},
    {"Jason Blochowiak", 10000, 0},
    {"Adrian Carmack", 10000, 0},
    {"John Carmack", 10000, 0},
    {"Tom Hall", 10000, 0},
    {"John Romero", 10000, 0},
    {"", 10000, 0},
};

/* ===== Internal variables ===== */
#define ConfigVersion 4

static char *ParmStrings[] = {"TEDLEVEL", "NOWAIT", ""};
static char *ParmStrings2[] = {"COMP", "NOCOMP", ""};
static boolean US_Started;

boolean  ingame, abortgame, loadedgame;
#ifdef KEEN6
boolean  checkpassed;
#endif
GameDiff restartgame;

/* ===== Config file handling ===== */

static char *USL_GiveSaveName_internal(word game) {
    static char filename[32];
    snprintf(filename, sizeof(filename), "SAVEGAM%d.%s", game, EXTENSION);
    return filename;
}

char *USL_GiveSaveName(word game) {
    return USL_GiveSaveName_internal(game);
}

static void USL_SaveConfig(void) {
    int handle;
    word version = ConfigVersion;
    char filename[32];

    snprintf(filename, sizeof(filename), "CONFIG.%s", EXTENSION);
    handle = open(filename, O_CREAT | O_WRONLY | O_TRUNC, 0644);
    if (handle < 0) return;

    write(handle, &version, sizeof(version));
    write(handle, Scores, sizeof(Scores));
    write(handle, &SoundMode, sizeof(SoundMode));
    write(handle, &MusicMode, sizeof(MusicMode));
    write(handle, &Controls[0], sizeof(Controls[0]));

    close(handle);
}

static void USL_LoadConfig(void) {
    int handle;
    word version;
    char filename[32];

    snprintf(filename, sizeof(filename), "CONFIG.%s", EXTENSION);
    handle = open(filename, O_RDONLY);
    if (handle < 0) return;

    read(handle, &version, sizeof(version));
    if (version != ConfigVersion) {
        close(handle);
        return;
    }

    read(handle, Scores, sizeof(Scores));
    read(handle, &SoundMode, sizeof(SoundMode));
    read(handle, &MusicMode, sizeof(MusicMode));
    read(handle, &Controls[0], sizeof(Controls[0]));

    close(handle);
}

/* ===== Param checking ===== */

int US_CheckParm(char *parm, char **strings) {
    int i;
    char cp, cs;

    while (!isalpha(*parm))
        parm++;

    for (i = 0; *strings[i]; i++) {
        char *p = parm, *s = strings[i];
        while (*s) {
            cp = toupper(*p);
            cs = toupper(*s);
            if (cp != cs) break;
            p++;
            s++;
        }
        if (!*s) return i;
    }
    return -1;
}

boolean US_ParmPresent(char *arg) {
    int i;
    char cp, ca;

    for (i = 1; i < _argc; i++) {
        char *p = _argv[i];
        char *a = arg;
        boolean match = true;

        while (*a) {
            if (!*p) { match = false; break; }
            cp = toupper(*p);
            ca = toupper(*a);
            if (cp != ca) { match = false; break; }
            p++;
            a++;
        }
        if (match) return true;
    }
    return false;
}

/* ===== Startup / Shutdown ===== */

void US_Startup(void) {
    int i, n;

    if (US_Started) return;

    /* Check for TEDLEVEL and NOWAIT */
    for (i = 1; i < _argc; i++) {
        n = US_CheckParm(_argv[i], ParmStrings);
        switch (n) {
        case 0: /* TEDLEVEL */
            tedlevel = true;
            if (i + 1 < _argc)
                tedlevelnum = atoi(_argv[i + 1]);
            break;
        case 1: /* NOWAIT */
            NoWait = true;
            break;
        }
    }

    /* Check for COMP/NOCOMP */
    for (i = 1; i < _argc; i++) {
        n = US_CheckParm(_argv[i], ParmStrings2);
        switch (n) {
        case 0: /* COMP */
            compatability = true;
            break;
        case 1: /* NOCOMP */
            compatability = false;
            break;
        }
    }

    USL_LoadConfig();

    US_InitRndT(true);

    US_Started = true;
}

void US_Setup(void) {
    /* Set up default controls if needed */
    if (Controls[0] == 0)
        Controls[0] = ctrl_Keyboard1;
}

void US_Shutdown(void) {
    if (!US_Started) return;
    USL_SaveConfig();
    US_Started = false;
}

/* ===== Text screen stubs ===== */

void US_TextScreen(void) {
    printf("Commander Keen 4-6 - Linux Port\n");
    printf("Loading...\n");
}

void US_UpdateTextScreen(void) {
    /* Nothing to do on Linux */
}

void US_FinishTextScreen(void) {
    /* Nothing to do on Linux */
}

/* ===== Window management ===== */

void US_DrawWindow(word x, word y, word w, word h) {
    WindowX = x * 8;
    WindowY = y * 8;
    WindowW = w * 8;
    WindowH = h * 8;
    PrintX = WindowX;
    PrintY = WindowY;

    VWB_Bar(WindowX, WindowY, WindowW, WindowH, WHITE);
    VWB_Hlin(WindowX, WindowX + WindowW - 1, WindowY, BLACK);
    VWB_Hlin(WindowX, WindowX + WindowW - 1, WindowY + WindowH - 1, BLACK);
    VWB_Vlin(WindowY, WindowY + WindowH - 1, WindowX, BLACK);
    VWB_Vlin(WindowY, WindowY + WindowH - 1, WindowX + WindowW - 1, BLACK);
}

void US_CenterWindow(word w, word h) {
    US_DrawWindow((MaxX / 8 - w) / 2, (MaxY / 8 - h) / 2, w, h);
}

void US_SaveWindow(WindowRec *win) {
    win->x = WindowX;
    win->y = WindowY;
    win->w = WindowW;
    win->h = WindowH;
    win->px = PrintX;
    win->py = PrintY;
}

void US_RestoreWindow(WindowRec *win) {
    WindowX = win->x;
    WindowY = win->y;
    WindowW = win->w;
    WindowH = win->h;
    PrintX = win->px;
    PrintY = win->py;
}

void US_ClearWindow(void) {
    VWB_Bar(WindowX, WindowY, WindowW, WindowH, WHITE);
    PrintX = WindowX;
    PrintY = WindowY;
}

/* ===== Printing ===== */

void US_SetPrintRoutines(void (*measure)(char *, word *, word *),
    void (*print)(char *)) {
    USL_MeasureString = measure;
    USL_DrawString = print;
}

void US_Print(char *s) {
    char c;
    char *se;
    word w, h;

    while (*s) {
        se = s;
        while ((c = *se) != '\0' && c != '\n')
            se++;
        *se = '\0';

        USL_MeasureString(s, &w, &h);
        px = PrintX;
        py = PrintY;
        USL_DrawString(s);

        PrintX += w;

        *se = c;
        s = se;
        if (c) {
            s++;
            PrintX = WindowX;
            PrintY += h;
        }
    }
}

void US_PrintCentered(char *s) {
    word w, h;
    USL_MeasureString(s, &w, &h);
    px = PrintX = WindowX + (WindowW - w) / 2;
    py = PrintY;
    USL_DrawString(s);
    PrintY += h;
}

void US_CPrint(char *s) {
    char c;
    char *se;
    word w, h;

    while (*s) {
        se = s;
        while ((c = *se) != '\0' && c != '\n')
            se++;
        *se = '\0';

        USL_MeasureString(s, &w, &h);
        px = PrintX = WindowX + (WindowW - w) / 2;
        py = PrintY;
        USL_DrawString(s);

        *se = c;
        s = se;
        if (c) {
            s++;
            PrintY += h;
        }
    }
}

void US_CPrintLine(char *s) {
    word w, h;
    USL_MeasureString(s, &w, &h);
    px = PrintX = WindowX + (WindowW - w) / 2;
    py = PrintY;
    USL_DrawString(s);
    PrintY += h;
}

void US_PrintUnsigned(longword n) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%lu", (unsigned long)n);
    US_Print(buf);
}

void US_PrintSigned(long n) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%ld", n);
    US_Print(buf);
}

void USL_PrintInCenter(char *s, Rect r) {
    word w, h;
    USL_MeasureString(s, &w, &h);
    px = PrintX = r.ul.x + ((r.lr.x - r.ul.x) - w) / 2;
    py = PrintY = r.ul.y + ((r.lr.y - r.ul.y) - h) / 2;
    USL_DrawString(s);
}

/* ===== Save/Load hooks ===== */

void US_SetLoadSaveHooks(boolean (*load)(int), boolean (*save)(int),
    void (*reset)(void)) {
    USL_LoadGame = load;
    USL_SaveGame = save;
    USL_ResetGame = reset;
}

/* ===== Cursor ===== */

void US_StartCursor(void) {
    CursorX = CursorY = 0;
}

void US_ShutCursor(void) {
}

boolean US_UpdateCursor(void) {
    return false;
}

/* ===== Line Input ===== */

boolean US_LineInput(int x, int y, char *buf, char *def, boolean escok,
    int maxchars, int maxwidth) {
    boolean done, result;
    char c;
    int len;
    word w, h;

    if (def)
        strcpy(buf, def);
    else
        buf[0] = '\0';

    len = strlen(buf);
    done = false;
    result = true;

    while (!done) {
        /* Draw the current input */
        VWB_Bar(x, y, maxwidth, 10, WHITE);
        px = x;
        py = y;
        USL_DrawString(buf);
        VW_UpdateScreen();

        IN_PumpEvents();
        if (LastASCII) {
            c = LastASCII;
            LastASCII = 0;

            switch (c) {
            case '\r':
                done = true;
                result = true;
                break;
            case 0x1b:
                if (escok) {
                    buf[0] = '\0';
                    done = true;
                    result = false;
                }
                break;
            case 8: /* Backspace */
                if (len > 0)
                    buf[--len] = '\0';
                break;
            default:
                if (c >= ' ' && len < maxchars) {
                    USL_MeasureString(buf, &w, &h);
                    if (w < (unsigned)maxwidth - 10) {
                        buf[len++] = c;
                        buf[len] = '\0';
                    }
                }
                break;
            }
        }
        SDL_Delay(16);
    }

    return result;
}

/* ===== High scores ===== */

void US_CheckHighScore(long score, word other) {
    int i, j;
    HighScore new_entry;

    new_entry.score = score;
    new_entry.completed = other;
    new_entry.name[0] = '\0';

    for (i = 0; i < MaxScores; i++) {
        if (score > Scores[i].score ||
            (score == Scores[i].score && other > Scores[i].completed)) {
            /* Shift lower scores down */
            for (j = MaxScores - 1; j > i; j--)
                Scores[j] = Scores[j - 1];
            Scores[i] = new_entry;

            /* Get name from user */
            US_CenterWindow(20, 3);
            US_Print("  New high score!\n  Your name: ");
            VW_UpdateScreen();
            US_LineInput(PrintX, PrintY, Scores[i].name, NULL, false,
                MaxHighName, 100);

            HighScoresDirty = true;
            break;
        }
    }
}

void US_DisplayHighScores(int which) {
    int i;
    char buf[64];

    for (i = 0; i < MaxScores; i++) {
        snprintf(buf, sizeof(buf), "%2d. %-20s %7ld", i + 1,
            Scores[i].name, Scores[i].score);
        PrintY = 50 + i * 12;
        PrintX = 30;
        px = PrintX;
        py = PrintY;
        USL_DrawString(buf);
    }
}
