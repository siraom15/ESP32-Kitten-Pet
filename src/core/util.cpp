// =====================================================================
//  util.cpp - small helpers
// =====================================================================
#include <Arduino.h>
#include <ctype.h>
#include <esp_system.h>   // esp_reset_reason()
#include "util.h"
#include "../net/settings_store.h"

uint32_t msSince(uint32_t now, uint32_t since) {
  return (int32_t)(now - since) > 0 ? now - since : 0;
}

bool timeValid() { return time(nullptr) > 1700000000; }   // has NTP synced yet?
int hourOf(time_t t) { struct tm tmv; localtime_r(&t, &tmv); return tmv.tm_hour; }

bool isNightNow() {
  if (!timeValid()) return false;
  int h = hourOf(time(nullptr));
  return h >= 18 || h < 6;
}

// "13:05" or "1:05 PM", depending on the clock setting
void fmtClock(char* out, size_t n, int h, int m) {
  if (opt.clock24) snprintf(out, n, "%02d:%02d", h, m);
  else             snprintf(out, n, "%d:%02d %s", (h % 12) ? h % 12 : 12, m, h < 12 ? "AM" : "PM");
}
// "06:32" (from the weather API) -> clock format
void fmtHHMM(char* out, size_t n, const char* hhmm) {
  if (strlen(hhmm) < 5 || hhmm[2] != ':') { snprintf(out, n, "%s", hhmm); return; }
  fmtClock(out, n, atoi(hhmm), atoi(hhmm + 3));
}

void upcase(char* s) { for (; *s; ++s) *s = toupper((unsigned char)*s); }

// Why did the board start? (printed at boot and shown in Settings > Info)
const char* resetReasonText() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:   return "power on";
    case ESP_RST_EXT:       return "reset pin";
    case ESP_RST_SW:        return "software";
    case ESP_RST_PANIC:     return "CRASH (panic)";
    case ESP_RST_INT_WDT:   return "CRASH (int watchdog)";
    case ESP_RST_TASK_WDT:  return "CRASH (task watchdog)";
    case ESP_RST_WDT:       return "CRASH (watchdog)";
    case ESP_RST_BROWNOUT:  return "POWER DIP (brownout)";
    case ESP_RST_DEEPSLEEP: return "deep sleep";
    default:                return "unknown";
  }
}
