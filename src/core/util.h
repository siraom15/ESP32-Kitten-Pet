// =====================================================================
//  util.h - small helpers: time, clock text, strings
// =====================================================================
#pragma once
#include <Arduino.h>
#include <time.h>

// Milliseconds from `since` to `now`, never "negative".
// (A timestamp taken with millis() AFTER `now` was read would make the unsigned
//  subtraction wrap around to ~4 billion and end timers instantly.)
uint32_t msSince(uint32_t now, uint32_t since);

bool timeValid();                 // has NTP synced yet?
int  hourOf(time_t t);
bool isNightNow();                // 18:00-06:00 (for the room window)
void fmtClock(char* out, size_t n, int h, int m);   // "13:05" or "1:05 PM" (Settings > Clock)
void fmtHHMM(char* out, size_t n, const char* hhmm); // "06:32" -> clock format
void upcase(char* s);             // the 8x8 pixel font only has capitals
const char* resetReasonText();    // why the board started (crash, brownout, ...)
