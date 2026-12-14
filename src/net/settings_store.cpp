// =====================================================================
//  settings_store.cpp - user settings saved in flash
// =====================================================================
#include <Arduino.h>
#include <Preferences.h>
#include "../core/config.h"
#include "settings_store.h"
#include "../../secrets.h"

Settings opt;

static const uint32_t SETTINGS_MAGIC = 0x53455431; // 'SET1'
static Preferences setPrefs;                       // NVS namespace "settings" (separate from the pet save)

const char* wifiSsid() { return opt.wifiSsid[0] ? opt.wifiSsid : WIFI_SSID; }
const char* wifiPass() { return opt.wifiSsid[0] ? opt.wifiPass : WIFI_PASS; }

// Cat bedtime from Settings (works across midnight, e.g. 21 -> 8)
// Password for uploading over WiFi: only from secrets.h, never stored in code
const char* otaPassword() {
#ifdef OTA_PASSWORD
  return OTA_PASSWORD;
#else
  return "";
#endif
}

bool isSleepHour(int h) {
  int s = opt.sleepHour, w = opt.wakeHour;
  if (s == w) return false;
  return (s > w) ? (h >= s || h < w) : (h >= s && h < w);
}

void defaultSettings(Settings& s) {
  memset(&s, 0, sizeof(s));
  s.magic = SETTINGS_MAGIC; s.version = 1;
  s.brightness = 80;
  s.sleepHour = DEFAULT_SLEEP_HOUR; s.wakeHour = DEFAULT_WAKE_HOUR;
  s.clock24 = 1;
}

void loadSettings() {
  defaultSettings(opt);
  setPrefs.begin("settings", false);
  Settings s;
  if (setPrefs.getBytesLength("cfg") == sizeof(Settings) &&
      setPrefs.getBytes("cfg", &s, sizeof(s)) == sizeof(s) &&
      s.magic == SETTINGS_MAGIC && s.version == 1) {
    opt = s;
    // keep every value in range, even if the saved data is odd
    opt.brightness = constrain(opt.brightness, (uint8_t)10, (uint8_t)100);
    if (opt.dimIdx >= N_DIM) opt.dimIdx = 0;
    if (opt.offIdx >= N_OFF) opt.offIdx = 0;
    if (opt.sleepHour > 23 || opt.wakeHour > 23 || opt.sleepHour == opt.wakeHour) {
      opt.sleepHour = DEFAULT_SLEEP_HOUR; opt.wakeHour = DEFAULT_WAKE_HOUR;
    }
    if (opt.cityIdx >= N_CITIES) opt.cityIdx = 0;
    opt.wifiSsid[sizeof(opt.wifiSsid) - 1] = 0;
    opt.wifiPass[sizeof(opt.wifiPass) - 1] = 0;
    Serial.println("[settings] loaded");
  } else {
    Serial.println("[settings] defaults");
  }
}

void saveSettings() {
  setPrefs.putBytes("cfg", &opt, sizeof(opt));
  Serial.println("[settings] saved");
}
