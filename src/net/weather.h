// =====================================================================
//  weather.h - today's weather from Open-Meteo (fetched on core 0)
// =====================================================================
#pragma once
#include <Arduino.h>
#include "../core/game_types.h"

extern volatile bool     weatherRefreshRequested;   // set true to fetch now
extern volatile uint32_t weatherVersion;            // bumps after every fetch attempt
extern TaskHandle_t      weatherTaskHandle;         // kept so the stack use can be logged

void        startWeatherTask();        // runs on core 0 (the Arduino loop runs on core 1)
WeatherData weatherSnapshot();         // thread-safe copy of the latest data
const char* weatherText(int code);
const char* weatherIcon(int code, bool isDay);
