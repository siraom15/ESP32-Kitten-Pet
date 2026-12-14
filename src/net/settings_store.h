// =====================================================================
//  settings_store.h - user settings saved in flash (namespace "settings")
// =====================================================================
#pragma once
#include "../core/game_types.h"

extern Settings opt;            // loaded in setup(), changed on the settings page

void defaultSettings(Settings& s);
void loadSettings();
void saveSettings();

// WiFi to use: the one saved in Settings, otherwise secrets.h
const char* wifiSsid();
const char* wifiPass();
const char* otaPassword();     // OTA_PASSWORD from secrets.h, "" = upload over WiFi is off

bool isSleepHour(int h);        // cat bedtime from Settings (works across midnight)
