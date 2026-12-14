// =====================================================================
//  input.h - touch: taps, swipes between pages, long press
// =====================================================================
#pragma once
#include "../core/game_types.h"

extern Page page;               // page on screen: widget (1) -> game (2) -> settings (3)

void showPage(Page p);
void pollTouch(uint32_t now);   // call every loop
