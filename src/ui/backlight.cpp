// =====================================================================
//  backlight.cpp - brightness, auto dim, auto screen off
// =====================================================================
#include <Arduino.h>
#include "../core/config.h"
#include "backlight.h"
#include "display.h"
#include "../net/settings_store.h"
#include "../core/util.h"

uint32_t lastTouchMs = 0;
int blNow = -1;

uint8_t pct255(int pct) { return (uint8_t)(pct * 255 / 100); }

// Seconds without touch before dimming (0 = never)
static uint32_t dimAfterSec() {
  uint32_t d = DIM_SEC[opt.dimIdx];
  if (opt.nightDim && timeValid() && isSleepHour(hourOf(time(nullptr))))
    d = d ? min(d, NIGHT_DIM_SEC) : NIGHT_DIM_SEC;
  return d;
}

// true = nobody touched the screen for a while, so it is dimmed or off right now
bool screenIdle(uint32_t now) {
#if !USE_BACKLIGHT_PWM
  return false;                                        // test flag: never dims, so a touch never only "wakes"
#endif
  uint32_t idle = msSince(now, lastTouchMs) / 1000;
  uint32_t d = dimAfterSec(), o = OFF_SEC[opt.offIdx];
  return (d && idle >= d) || (o && idle >= o);
}

uint8_t backlightTarget(uint32_t now) {
#if !USE_BACKLIGHT_PWM
  return 255;                                          // test flag: always full brightness, never off
#endif
  uint32_t idle = msSince(now, lastTouchMs) / 1000;
  uint32_t d = dimAfterSec(), o = OFF_SEC[opt.offIdx];
  if (o && idle >= o) return 0;                        // screen off
  int pct = opt.brightness;
  if (d && idle >= d) pct = min(pct, (int)DIM_LEVEL_PCT);
  return pct255(pct);
}

void updateBacklight(uint32_t now) {
  int t = backlightTarget(now);
  if (t != blNow) { blNow = t; lcd.setBrightness(t); }
}

void initBacklight() {
#if USE_BACKLIGHT_PWM
  blNow = pct255(opt.brightness); lcd.setBrightness(blNow);
#else
  pinMode(PIN_BL, OUTPUT); digitalWrite(PIN_BL, HIGH);   // no PWM: plain HIGH, always full brightness
  blNow = 255;
#endif
}
