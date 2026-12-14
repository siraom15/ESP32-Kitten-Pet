// =====================================================================
//  pet_net.cpp - WiFi + clock (NTP)
// =====================================================================
#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoOTA.h>
#include "../core/config.h"
#include "pet_net.h"
#include "settings_store.h"
#include "../core/util.h"
#include "../ui/display.h"
#include "../pet/pet.h"
#include "weather.h"

void startWiFi() {
  WiFi.mode(WIFI_STA);                           // (also needed for scanning in Settings)
  if (!wifiSsid()[0]) { Serial.println("[wifi] not set (Settings > WiFi): no clock, no weather, no sleep schedule"); return; }
  Serial.printf("[wifi] connecting to %s ...\n", wifiSsid());
  WiFi.setAutoReconnect(true);                   // stays connected for weather updates
  WiFi.begin(wifiSsid(), wifiPass());
  configTime(TZ_OFFSET_SEC, 0, "pool.ntp.org", "time.google.com");   // SNTP keeps the clock synced
  uint32_t t0 = millis();
  while (!timeValid() && millis() - t0 < 15000) delay(200);
  Serial.println(timeValid() ? "[time] synced" : "[time] not synced yet (will keep trying)");
  logNetworkState();
}

// Log WiFi / clock state changes so connection problems are visible in Serial Monitor
static const char* wifiStatusName(int st) {
  switch (st) {
    case WL_IDLE_STATUS:     return "idle";
    case WL_NO_SSID_AVAIL:   return "SSID not found (name wrong, or not 2.4 GHz?)";
    case WL_CONNECTED:       return "connected";
    case WL_CONNECT_FAILED:  return "connect failed (password wrong?)";
    case WL_CONNECTION_LOST: return "connection lost";
    case WL_DISCONNECTED:    return "disconnected / trying";
    default:                 return "other";
  }
}
void logNetworkState() {
  static int lastStatus = -1;
  static bool lastTimeValid = false;
  if (!wifiSsid()[0]) return;
  int st = WiFi.status();
  if (st != lastStatus) {
    lastStatus = st;
    if (st == WL_CONNECTED)
      Serial.printf("[wifi] connected, IP %s, RSSI %d dBm\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
    else
      Serial.printf("[wifi] status %d: %s\n", st, wifiStatusName(st));
  }
  bool tv = timeValid();
  if (tv && !lastTimeValid) {
    time_t t = time(nullptr); struct tm tmv; localtime_r(&t, &tmv);
    char buf[32]; strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tmv);
    Serial.printf("[time] synced: %s\n", buf);
  }
  lastTimeValid = tv;
}

// =====================================================================
//  Upload over WiFi (OTA)
// =====================================================================
static bool otaReady = false;      // ArduinoOTA.begin() done
static bool otaRunning = false;    // an upload has started (flash is being written)
static int  otaLastPct = -1;

// Full-screen progress (drawn straight to the LCD: nothing else runs during the upload)
static void drawOtaScreen(const char* line1, const char* line2, int pct, uint16_t barColor) {
  lcd.fillScreen(TFT_BLACK);
  lcd.setFont(&fonts::AsciiFont8x16); lcd.setTextSize(1);
  lcd.setTextDatum(middle_center); lcd.setTextColor(TFT_WHITE, TFT_BLACK);
  lcd.drawString(line1, 160, 92);
  lcd.drawString(line2, 160, 156);
  lcd.drawRect(40, 112, 240, 24, TFT_WHITE);
  if (pct > 0) lcd.fillRect(42, 114, 236 * pct / 100, 20, barColor);
}

static void startOTA() {
  ArduinoOTA.setHostname(OTA_HOSTNAME);
  ArduinoOTA.setPassword(otaPassword());
  ArduinoOTA.onStart([]() {
    otaRunning = true; otaLastPct = -1;
    Serial.println("[ota] upload started");
    savePet("ota");                                   // keep the game progress across the restart
    if (weatherTaskHandle) vTaskSuspend(weatherTaskHandle);   // no HTTPS while flashing
    drawOtaScreen("Updating over WiFi...", "Don't unplug the power", 0, TFT_GREEN);
  });
  ArduinoOTA.onProgress([](unsigned int done, unsigned int total) {
    int pct = total ? (int)((uint64_t)done * 100 / total) : 0;
    if (pct == otaLastPct) return;                    // redraw only when the percent changes
    otaLastPct = pct;
    lcd.fillRect(42, 114, 236 * pct / 100, 20, TFT_GREEN);
    char buf[8]; snprintf(buf, sizeof(buf), "%d%%", pct);
    lcd.fillRect(130, 172, 60, 16, TFT_BLACK);
    lcd.setTextDatum(middle_center); lcd.drawString(buf, 160, 180);
    if (pct % 10 == 0) Serial.printf("[ota] %d%%\n", pct);
  });
  ArduinoOTA.onEnd([]() {
    Serial.println("[ota] done, restarting");
    drawOtaScreen("Update done!", "Restarting...", 100, TFT_GREEN);
  });
  ArduinoOTA.onError([](ota_error_t e) {
    const char* why = e == OTA_AUTH_ERROR ? "wrong password" : e == OTA_BEGIN_ERROR ? "begin failed (partition?)"
                    : e == OTA_CONNECT_ERROR ? "connect failed" : e == OTA_RECEIVE_ERROR ? "receive failed"
                    : e == OTA_END_ERROR ? "end failed" : "unknown";
    Serial.printf("[ota] error: %s\n", why);
    if (!otaRunning) return;                          // e.g. wrong password: nothing was written, keep playing
    drawOtaScreen("Update failed", why, 0, TFT_RED);  // half-written upload: restart into the old program
    delay(3000);
    ESP.restart();
  });
  ArduinoOTA.begin();
  otaReady = true;
  Serial.printf("[ota] ready: %s (%s), port 3232\n", OTA_HOSTNAME, WiFi.localIP().toString().c_str());
}

void handleOTA() {
  if (!otaReady) {
    if (WiFi.status() != WL_CONNECTED) return;        // start once WiFi is up
    static bool warned = false;
    if (!otaPassword()[0]) {
      if (!warned) { Serial.println("[ota] off: add  #define OTA_PASSWORD \"...\"  to secrets.h"); warned = true; }
      return;
    }
    startOTA();
  }
  ArduinoOTA.handle();
}
