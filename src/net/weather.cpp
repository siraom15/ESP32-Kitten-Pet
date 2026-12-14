// =====================================================================
//  weather.cpp - today's weather from Open-Meteo
// =====================================================================
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <time.h>
#include "../core/config.h"
#include "weather.h"
#include "../art/widget_art.h"
#include "settings_store.h"

static WeatherData weather;                            // only touch inside weatherMux
static portMUX_TYPE weatherMux = portMUX_INITIALIZER_UNLOCKED;
volatile bool weatherRefreshRequested = true;
volatile uint32_t weatherVersion = 0;                  // bumps after every fetch attempt
static uint32_t lastWeatherFetchMs = 0;
TaskHandle_t weatherTaskHandle = nullptr;

WeatherData weatherSnapshot() {
  WeatherData w;
  portENTER_CRITICAL(&weatherMux); w = weather; portEXIT_CRITICAL(&weatherMux);
  return w;
}

const char* weatherText(int code) {
  if (code == 0) return "Clear sky";
  if (code == 1) return "Mainly clear";
  if (code == 2) return "Partly cloudy";
  if (code == 3) return "Overcast";
  if (code == 45 || code == 48) return "Fog";
  if (code >= 51 && code <= 57) return "Drizzle";
  if (code >= 61 && code <= 67) return "Rain";
  if (code >= 71 && code <= 77) return "Snow";
  if (code >= 80 && code <= 82) return "Rain showers";
  if (code == 85 || code == 86) return "Snow showers";
  if (code >= 95) return "Thunderstorm";
  return "Unknown";
}
const char* weatherIcon(int code, bool isDay) {
  if (code == 0 || code == 1) return isDay ? WART_SUN : WART_MOON;
  if (code == 2) return isDay ? WART_PARTLY_DAY : WART_PARTLY_NIGHT;
  if (code == 45 || code == 48) return WART_FOG;
  if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) return WART_RAIN;
  if (code >= 95) return WART_STORM;
  return WART_CLOUD;
}

// Runs on core 0 so slow HTTPS calls never freeze the touch screen.
static bool fetchWeather(WeatherData& w) {
  WiFiClientSecure client;
  client.setInsecure();   // skips certificate checks: acceptable for public weather data only
  HTTPClient http;
  http.setTimeout(8000);
  uint8_t city = opt.cityIdx;                           // city chosen in Settings > Weather
  char url[400];
  snprintf(url, sizeof(url),
    "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
    "&current=temperature_2m,relative_humidity_2m,apparent_temperature,is_day,weather_code"
    "&daily=temperature_2m_max,temperature_2m_min,precipitation_probability_max,sunrise,sunset"
    "&timezone=Asia%%2FBangkok&forecast_days=1", CITIES[city].lat, CITIES[city].lon);
  if (!http.begin(client, url)) { strncpy(w.error, "http begin failed", sizeof(w.error)); return false; }
  int status = http.GET();
  if (status != 200) {
    snprintf(w.error, sizeof(w.error), "HTTP %d", status);
    http.end();
    return false;
  }
  String body = http.getString();
  http.end();

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, body);
  if (err) { snprintf(w.error, sizeof(w.error), "JSON %s", err.c_str()); return false; }

  JsonObject cur = doc["current"];
  JsonObject day = doc["daily"];
  w.temp     = cur["temperature_2m"] | 0.0f;
  w.feels    = cur["apparent_temperature"] | 0.0f;
  w.humidity = cur["relative_humidity_2m"] | 0;
  w.code     = cur["weather_code"] | -1;
  w.isDay    = (cur["is_day"] | 1) == 1;
  w.tMax     = day["temperature_2m_max"][0] | 0.0f;
  w.tMin     = day["temperature_2m_min"][0] | 0.0f;
  w.rainPct  = day["precipitation_probability_max"][0] | 0;
  const char* sr = day["sunrise"][0] | "";             // "2026-12-13T06:38"
  const char* ss = day["sunset"][0] | "";
  strncpy(w.sunrise, strlen(sr) >= 16 ? sr + 11 : "--:--", 5); w.sunrise[5] = 0;
  strncpy(w.sunset,  strlen(ss) >= 16 ? ss + 11 : "--:--", 5); w.sunset[5]  = 0;
  w.fetchedAt = (uint32_t)time(nullptr);
  w.city = city;
  w.error[0] = 0;
  w.valid = true;
  return true;
}

static void weatherTask(void*) {
  for (;;) {
    uint32_t now = millis();
    bool due = weatherRefreshRequested || lastWeatherFetchMs == 0 || now - lastWeatherFetchMs > WEATHER_EVERY_MS;
    if (due && WiFi.status() == WL_CONNECTED) {
      weatherRefreshRequested = false;
      WeatherData w = weatherSnapshot();   // keep old values on failure
      bool ok = fetchWeather(w);
      portENTER_CRITICAL(&weatherMux); weather = w; portEXIT_CRITICAL(&weatherMux);
      weatherVersion++;
      // on failure, retry in WEATHER_RETRY_MS instead of waiting the full interval
      lastWeatherFetchMs = ok ? millis() : millis() - WEATHER_EVERY_MS + WEATHER_RETRY_MS;
      Serial.printf("[weather] %s  free heap %u\n", ok ? "updated" : w.error, (unsigned)ESP.getFreeHeap());
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}

void startWeatherTask() {
  xTaskCreatePinnedToCore(weatherTask, "weather", 12288, nullptr, 1, &weatherTaskHandle, 0);
}
