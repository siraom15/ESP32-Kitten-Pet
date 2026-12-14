// =====================================================================
//  settings_ui.h - page 3: settings (WiFi, display, pet, clock, weather, info)
// =====================================================================
#pragma once
#include "../core/game_types.h"

extern SetScreen setScreen;     // which settings screen is open
extern bool      setDirty;      // redraw on the next loop
extern uint32_t  setLastDraw;

void renderSettings();
void settingsTap(int x, int y);
void updateSettings(uint32_t now);   // WiFi scan / connect progress (runs on every page)
