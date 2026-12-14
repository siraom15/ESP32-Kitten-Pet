// =====================================================================
//  game_ui.h - page 2: the pet's room, icon bars, feeding animation, mini-game
// =====================================================================
#pragma once
#include "../core/game_types.h"
#include "display.h"

extern Mode mode;               // what the room shows right now

void drawBars();                // icon bars (drawn straight to the LCD)
void renderGame();              // room sprite -> screen
void gameTap(int x, int y);     // a tap on the game page (screen coordinates)
void updateGameAnimation(uint32_t now);   // walking + animation frames (every 500 ms)
void updateEating(uint32_t now);          // feeding sequence
void updateGameModes(uint32_t now);       // close menus/messages when their time is up
bool currentBubble(Need& b);    // the thought bubble to show now (also used by the widget)

// Room drawing kit (also used by the mini games)
void showMsg(MsgKind k, const char* text, uint32_t ms);   // short message scene, then back to the room
void drawHouse(bool lightsOn);                            // wall, window, floor, decorations
void roomText(const char* s, int x, int y, int color = 1, uint8_t datum = middle_center);
void roomTitle(const char* s, int x, int y, int color = 1);   // 8x8 font at 2x, capitals only
void roomBanner(const char* s, int y = 6);                // text in a white box
