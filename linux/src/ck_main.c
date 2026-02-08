/*
 * Commander Keen 4-6 Linux Port
 * Main entry point - replaces CK_MAIN.C
 *
 * Provides the SDL2-compatible main() function and game initialization.
 * This is a Linux-native reimplementation of the original DOS main.
 *
 * Original: Copyright (C) 2021 K1n9_Duk3
 * Linux port under GPL v2.
 */

#include "id_heads_linux.h"

/* ===== Global variables ===== */
boolean tedlevel;
Uint16  tedlevelnum;

char str[80], str2[20];
boolean storedemo, jerk;

extern boolean ingame, abortgame, loadedgame;
extern GameDiff restartgame;
boolean debugok;

/* Forward declarations */
static void InitGame(void);
static void DemoLoop(void);

/* ===== Shutdown ===== */

static void ShutdownId(void) {
    US_Shutdown();
    SD_Shutdown();
    IN_Shutdown();
    RF_Shutdown();
    VW_Shutdown();
    CA_Shutdown();
    MM_Shutdown();
}

/* ===== Quit ===== */

void Quit(char *error) {
    VW_ClearVideo(BLACK);
    ShutdownId();

    if (error && *error) {
        fprintf(stderr, "Error: %s\n", error);
        exit(1);
    }

    printf("Thanks for playing Commander Keen!\n");
    exit(0);
}

/* ===== SizeText ===== */

void SizeText(char *text, Uint16 *width, Uint16 *height) {
    char *ptr;
    char c;
    Uint16 w, h;
    char strbuf[80];

    *width = *height = 0;
    ptr = &strbuf[0];
    while ((c = *(text++)) != '\0') {
        *(ptr++) = c;
        if (c == '\n' || !*text) {
            *ptr = '\0';
            USL_MeasureString(strbuf, &w, &h);
            *height += h;
            if (*width < w)
                *width = w;
            ptr = &strbuf[0];
        }
    }
}

/* ===== InitGame ===== */

static void InitGame(void) {
    static char *ParmStrings_main[] = {"JERK", ""};
    int i;

    for (i = 1; i < _argc; i++) {
        if (US_CheckParm(_argv[i], ParmStrings_main) == 0)
            jerk = true;
    }

    MM_Startup();
    VW_Startup();
    RF_Startup();
    IN_Startup();
    SD_Startup();
    US_Startup();

    CA_Startup();
    US_Setup();

    US_SetLoadSaveHooks(NULL, NULL, NULL);

    /* Load and lock basic chunks */
    CA_ClearMarks();
    CA_MarkGrChunk(STARTFONT);
    CA_MarkGrChunk(STARTTILE8);
    CA_MarkGrChunk(STARTTILE8M);
#if GRMODE == EGAGR
#ifdef CORDPICM
    CA_MarkGrChunk(CORDPICM);
    CA_MarkGrChunk(METALPOLEPICM);
#endif
#endif

    CA_CacheMarks(NULL);

    MM_SetLock(&grsegs[STARTFONT], true);
    MM_SetLock(&grsegs[STARTTILE8], true);
    MM_SetLock(&grsegs[STARTTILE8M], true);

    fontcolor = WHITE;

    VW_SetScreenMode(GRMODE);
#if GRMODE == CGAGR
    VW_ColorBorder(6); /* BROWN */
#else
    VW_ColorBorder(3); /* CYAN */
#endif
    VW_ClearVideo(BLACK);
}

/* ===== DemoLoop ===== */

static void DemoLoop(void) {
    int state = 0;
    boolean running = true;

    while (running) {
        switch (state++) {
        case 0:
            /* Show title screen */
            VW_ClearVideo(BLACK);
            px = 80; py = 80;
            fontcolor = WHITE;
#if defined(KEEN4)
            VWB_DrawPropString("Commander Keen 4 - Secret of the Oracle");
#elif defined(KEEN5)
            VWB_DrawPropString("Commander Keen 5 - The Armageddon Machine");
#elif defined(KEEN6)
            VWB_DrawPropString("Commander Keen 6 - Aliens Ate My Babysitter");
#endif
            px = 80; py = 100;
            VWB_DrawPropString("Linux SDL2 Port");
            px = 80; py = 120;
            VWB_DrawPropString("Press any key to start...");
            VW_UpdateScreen();
            IN_Ack();
            break;

        case 1:
            /* Show control panel */
            US_ControlPanel();
            break;

        case 2:
            state = 0;
            break;
        }

        /* Handle game restart */
        while (restartgame != gd_Continue) {
            /* Start a new game */
            VW_ClearVideo(BLACK);
            px = 100; py = 90;
            fontcolor = WHITE;
            VWB_DrawPropString("Game starting...");
            px = 80; py = 110;
            VWB_DrawPropString("(Game data files needed in working directory)");
            px = 80; py = 130;
            VWB_DrawPropString("Press ESC to return to menu");
            VW_UpdateScreen();

            restartgame = gd_Continue;
            IN_Ack();
        }
    }
}

/* ===== Main Entry Point ===== */

int main(int argc, char *argv[]) {
    /* Store argc/argv for the engine modules */
    _argc = argc;
    _argv = argv;

    printf("Commander Keen 4-6 Linux Port\n");
    printf("Original reconstruction by K1n9_Duk3\n");
    printf("SDL2 port for Ubuntu Linux\n\n");

    if (US_ParmPresent("DEMO"))
        storedemo = true;

    InitGame();

    if (NoWait || tedlevel)
        debugok = true;

    DemoLoop();
    Quit("Demo loop exited");
    return 0;
}
