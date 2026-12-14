// =====================================================================
//  backlight.h - brightness, auto dim, auto screen off (USE_BACKLIGHT_PWM)
// =====================================================================
#pragma once
#include <stdint.h>

extern uint32_t lastTouchMs;    // last time the screen was touched
extern int      blNow;          // brightness currently sent to the panel (0..255)

void    initBacklight();
uint8_t pct255(int pct);
bool    screenIdle(uint32_t now);       // dimmed/off because nobody touched it?
uint8_t backlightTarget(uint32_t now);
void    updateBacklight(uint32_t now);
