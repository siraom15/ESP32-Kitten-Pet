// =====================================================================
//  minigames.h - the Game icon: catch fish, pet the cat, whack-a-mouse
// =====================================================================
#pragma once
#include <stdint.h>

void openGameMenu();                 // show the 3-game menu (Game icon)
void gameMenuTap(int x, int y);      // tap in the menu (room coordinates)
bool miniGameActive();               // a game is running (live touch, faster frames)
void miniGameTouch(int x, int y, bool first, uint32_t now);   // finger on the room (room coordinates)
void miniGameRelease();              // finger lifted
void updateMiniGame(uint32_t now);   // game logic (call every loop)
void drawMiniGame();                 // draw the menu or the running game into the room sprite
