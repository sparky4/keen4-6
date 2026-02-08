/*
 * Commander Keen 4-6 Linux Port
 * User Manager Part 2 - replaces ID_US_2.C
 *
 * Control panel, menus, game save/load UI.
 *
 * Original: Copyright (C) 2021 K1n9_Duk3
 * Linux port under GPL v2.
 */

#include "id_heads_linux.h"

extern boolean ingame, abortgame, loadedgame;
extern GameDiff restartgame;

/* ===== Menu constants ===== */
#define MENU_X      30
#define MENU_Y      40
#define MENU_W      260
#define MENU_H      150
#define MENU_ITEM_H 12

/* ===== Control Panel ===== */

static void DrawMenu(const char **items, int numitems, int selected) {
    int i;
    word w, h;

    VWB_Bar(MENU_X, MENU_Y, MENU_W, MENU_H, WHITE);
    VWB_Hlin(MENU_X, MENU_X + MENU_W - 1, MENU_Y, BLACK);
    VWB_Hlin(MENU_X, MENU_X + MENU_W - 1, MENU_Y + MENU_H - 1, BLACK);
    VWB_Vlin(MENU_Y, MENU_Y + MENU_H - 1, MENU_X, BLACK);
    VWB_Vlin(MENU_Y, MENU_Y + MENU_H - 1, MENU_X + MENU_W - 1, BLACK);

    for (i = 0; i < numitems; i++) {
        px = PrintX = MENU_X + 20;
        py = PrintY = MENU_Y + 10 + i * MENU_ITEM_H;

        if (i == selected) {
            VWB_Bar(MENU_X + 5, MENU_Y + 8 + i * MENU_ITEM_H,
                MENU_W - 10, MENU_ITEM_H, SECONDCOLOR);
            fontcolor = WHITE;
        } else {
            fontcolor = BLACK;
        }
        VWB_DrawPropString((char *)items[i]);
    }
    fontcolor = BLACK;
    VW_UpdateScreen();
}

void US_ControlPanel(void) {
    static const char *main_items[] = {
        "New Game",
        "Load Game",
        "Save Game",
        "Configure",
        "Return to Game",
        "End Game",
        "Quit"
    };
    int num_items = 7;
    int selected = 0;
    boolean done = false;
    ControlInfo ci;

    if (!ingame) {
        num_items = 4;  /* Only New Game, Load, Configure, Quit */
    }

    IN_ClearKeysDown();

    while (!done) {
        DrawMenu(main_items, num_items, selected);

        IN_PumpEvents();
        IN_ReadControl(0, &ci);

        if (ci.yaxis == motion_Up || LastScan == sc_UpArrow) {
            selected--;
            if (selected < 0) selected = num_items - 1;
            LastScan = sc_None;
            SDL_Delay(100);
        } else if (ci.yaxis == motion_Down || LastScan == sc_DownArrow) {
            selected++;
            if (selected >= num_items) selected = 0;
            LastScan = sc_None;
            SDL_Delay(100);
        }

        if (LastScan == sc_Escape) {
            done = true;
            LastScan = sc_None;
        }

        if (LastScan == sc_Return || ci.button0) {
            LastScan = sc_None;

            if (!ingame) {
                switch (selected) {
                case 0: /* New Game */
                    restartgame = gd_Normal;
                    done = true;
                    break;
                case 1: /* Load Game */
                    /* TODO: Load game UI */
                    break;
                case 2: /* Configure */
                    /* TODO: Config UI */
                    break;
                case 3: /* Quit */
                    Quit(NULL);
                    break;
                }
            } else {
                switch (selected) {
                case 0: /* New Game */
                    restartgame = gd_Normal;
                    done = true;
                    break;
                case 1: /* Load Game */
                    break;
                case 2: /* Save Game */
                    break;
                case 3: /* Configure */
                    break;
                case 4: /* Return to Game */
                    done = true;
                    break;
                case 5: /* End Game */
                    abortgame = true;
                    done = true;
                    break;
                case 6: /* Quit */
                    Quit(NULL);
                    break;
                }
            }
        }

        SDL_Delay(16);
    }

    IN_ClearKeysDown();
}
