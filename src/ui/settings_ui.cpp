// =====================================================================
//  settings_ui.cpp - page 3: settings
//  Drawn on the widget sprite (only one page is visible at a time).
// =====================================================================
#include <Arduino.h>
#include <WiFi.h>
#include "../core/config.h"
#include "settings_ui.h"
#include "../net/settings_store.h"
#include "display.h"
#include "../pet/pet.h"
#include "game_ui.h"
#include "../net/weather.h"
#include "../art/art.h"
#include "../art/widget_art.h"
#include "../core/util.h"

// ---------- settings page state ----------
SetScreen setScreen = SS_HOME;
uint32_t setLastDraw = 0;
bool setDirty = false;                    // redraw on the next loop
static const char* toastText = ""; static uint32_t toastUntil = 0;
static void toast(const char* t) { toastText = t; toastUntil = millis() + 2500; setDirty = true; }

// WiFi scan results
struct ScanItem { char ssid[33]; int rssi; bool open; };
static const int MAX_SCAN = 12, SCAN_ROWS = 3;
static ScanItem scanList[MAX_SCAN];
static int scanCount = 0, scanPage = 0;
static bool scanning = false, scanFailed = false;

// On-screen keyboard
static KbTarget kbTarget = KB_PASS;
static char kbText[65] = "";
static bool kbCaps = false, kbSym = false;
static int kbPressed = -1; static uint32_t kbPressedUntil = 0;
static char newSsid[33] = "";                    // network chosen / typed for the next connect

// Connect attempt
static WifiTry wifiTry = WT_IDLE;
static uint32_t wifiTryAt = 0;
static char trySsid[33] = "", tryPass[65] = "";

// The widget's weather art recolored for the settings palette (= game palette)
static const uint8_t W2G[16] = { 0xc, 0x1, 0x4, 0x9, 0x4, 0x9, 0x4, 0xd, 0xa, 0x7, 0xc, 0xc, 0x8, 0xe, 0x2, 0x1 };

// Keyboard layouts: 4 rows x 10 keys (' ' = no key)
static const char* KB_ROWS[3][4] = {
  { "1234567890", "qwertyuiop", "asdfghjkl@", "zxcvbnm.-_" },
  { "1234567890", "QWERTYUIOP", "ASDFGHJKL@", "ZXCVBNM.-_" },
  { "!@#$%^&*()", "~`+=[]{}\\|", ";:'\",.<>/?", "-_        " },
};
constexpr int KB_TOP = 74, KB_KEY_W = 32, KB_KEY_H = 34, KB_BOTTOM_Y = 210;

// ---------- small drawing helpers (settings page) ----------
static void sText(const char* s, int x, int y, int color, uint8_t datum = top_left,
           const lgfx::IFont* font = &fonts::AsciiFont8x16, int size = 1) {
  widget.setFont(font); widget.setTextSize(size);
  widget.setTextDatum(datum); widget.setTextColor(color);
  widget.drawString(s, x, y);
  widget.setTextSize(1);
}
static bool hit(int px, int py, int x, int y, int w, int h) { return px >= x && px < x + w && py >= y && py < y + h; }

static void sButton(int x, int y, int w, int h, const char* label, int bg = 4, int fg = 1) {
  widget.fillRoundRect(x, y, w, h, 6, bg);
  widget.drawRoundRect(x, y, w, h, 6, 7);
  sText(label, x + w / 2, y + h / 2, fg, middle_center);
}
static void sHeader(const char* title, bool back) {
  widget.fillRect(0, 0, 320, 36, 6);
  if (back) {
    widget.fillRoundRect(4, 4, 44, 28, 6, 0xf);
    sText("<", 26, 18, 4, middle_center, &fonts::Font8x8C64, 2);
  }
  sText(title, back ? 58 : 14, 10, 4, top_left, &fonts::Font8x8C64, 2);
}
// One settings row: white box with a label on the left
static void sRow(int y, const char* label) {
  widget.fillRoundRect(6, y, 308, 42, 8, 4);
  widget.drawRoundRect(6, y, 308, 42, 8, 7);
  sText(label, 16, y + 13, 1);
}
// [-] value [+]  (or [<] value [>]); buttons start at x = bx
static void sStepper(int y, const char* value, const char* minus, const char* plus, int bx = 166) {
  sButton(bx, y + 5, 40, 32, minus, 0xd);
  sButton(268, y + 5, 40, 32, plus, 0xd);
  sText(value, (bx + 40 + 268) / 2, y + 21, 1, middle_center);
}
static void sToggle(int y, bool on) {
  widget.fillRoundRect(250, y + 9, 56, 24, 12, on ? 0xe : 0x7);
  widget.fillCircle(on ? 293 : 263, y + 21, 9, 4);
}
static void sPageDots(int active, int color, int y) {        // 3 page dots, top right
  for (int i = 0; i < 3; ++i) {
    int x = 272 + i * 14;
    if (i == active) widget.fillRect(x, y, 8, 8, color);
    else             widget.drawRect(x, y, 8, 8, color);
  }
}
static void sSignalBars(int x, int y, int rssi, int color) {  // 4 bars, -50 dBm or better = full
  int bars = rssi >= -55 ? 4 : rssi >= -65 ? 3 : rssi >= -75 ? 2 : 1;
  for (int i = 0; i < 4; ++i) {
    int h = 4 + i * 4;
    if (i < bars) widget.fillRect(x + i * 5, y + 16 - h, 4, h, color);
    else          widget.drawRect(x + i * 5, y + 16 - h, 4, h, 0x7);
  }
}
// "21:00" or "9 PM", depending on the clock setting
static void fmtHour(char* out, size_t n, int h) {
  if (opt.clock24) snprintf(out, n, "%02d:00", h);
  else             snprintf(out, n, "%d %s", (h % 12) ? h % 12 : 12, h < 12 ? "AM" : "PM");
}

// ---------- screens ----------
// Tiles on the home screen. "Display" only exists when brightness control is built in.
static const SetScreen HOME_TILES[] = {
  SS_WIFI,
#if USE_BACKLIGHT_PWM
  SS_DISPLAY,
#endif
  SS_PET, SS_CLOCK, SS_WEATHER, SS_INFO
};
constexpr int N_TILES = sizeof(HOME_TILES) / sizeof(HOME_TILES[0]);

static void tileRect(int i, int& x, int& y) { x = 8 + (i % 3) * 104; y = 44 + (i / 3) * 98; }

static void drawSettingsHome() {
  sHeader("SETTINGS", false);
  sPageDots(2, 4, 14);
  bool online = WiFi.status() == WL_CONNECTED;
  for (int i = 0; i < N_TILES; ++i) {
    int x, y; tileRect(i, x, y);
    widget.fillRoundRect(x, y, 96, 90, 10, 4);
    widget.drawRoundRect(x, y, 96, 90, 10, 7);
    const char* label = "";
    char sub[24], a[10], b[10];
    switch (HOME_TILES[i]) {
      case SS_WIFI:
        artToSprite(widget, ART_I_WIFI, 8, 8, x + 32, y + 10, 4);
        label = "WiFi"; snprintf(sub, sizeof(sub), "%.14s", online ? WiFi.SSID().c_str() : "Offline"); break;
      case SS_DISPLAY:
        artToSprite(widget, ART_I_LIGHT, 8, 8, x + 32, y + 10, 4);
        label = "Display"; snprintf(sub, sizeof(sub), "Bright %d%%", opt.brightness); break;
      case SS_PET:
        artToSprite(widget, ART_BABY, 16, 16, x + 32, y + 8, 2);
        fmtHour(a, sizeof(a), opt.sleepHour); fmtHour(b, sizeof(b), opt.wakeHour);
        label = "Pet"; snprintf(sub, sizeof(sub), "%s-%s", a, b); break;
      case SS_CLOCK:
        artToSprite(widget, ART_I_CLOCK, 8, 8, x + 32, y + 10, 4);
        label = "Clock"; snprintf(sub, sizeof(sub), "%s", opt.clock24 ? "24 h" : "12 h"); break;
      case SS_WEATHER:
        artToSprite(widget, WART_PARTLY_DAY, 16, 16, x + 32, y + 10, 2, false, -1, -1, W2G);
        label = "Weather"; snprintf(sub, sizeof(sub), "%.14s", CITIES[opt.cityIdx].name); break;
      default:
        artToSprite(widget, ART_I_INFO, 8, 8, x + 32, y + 10, 4);
        label = "Info"; snprintf(sub, sizeof(sub), "%s", FW_VERSION); break;
    }
    sText(label, x + 48, y + 58, 1, middle_center);
    sText(sub, x + 48, y + 77, 6, middle_center, &fonts::Font0);
  }
}

static void drawSettingsDisplay() {
  sHeader("DISPLAY", true);
  char v[16];
  sRow(42, "Brightness");  snprintf(v, sizeof(v), "%d%%", opt.brightness); sStepper(42, v, "-", "+");
  sRow(88, "Auto dim");    sStepper(88, DIM_TXT[opt.dimIdx], "<", ">");
  sRow(134, "Screen off"); sStepper(134, OFF_TXT[opt.offIdx], "<", ">");
  sRow(180, "Night dim");  sToggle(180, opt.nightDim);
  sText("Brightness needs the display's LED wire on GPIO25", 160, 230, 6, middle_center, &fonts::Font0);
}

static void drawSettingsPet() {
  sHeader("PET", true);
  char v[12];
  sRow(42, "Sleep at"); fmtHour(v, sizeof(v), opt.sleepHour); sStepper(42, v, "-", "+");
  sRow(88, "Wake up");  fmtHour(v, sizeof(v), opt.wakeHour);  sStepper(88, v, "-", "+");
  sRow(134, pet.stage >= BABY && pet.stage <= ADULT ? (pet.asleep ? "Your cat is asleep" : "Your cat is awake")
                                                    : "No cat right now");
  widget.fillRoundRect(6, 180, 308, 42, 8, 8);
  sText("Reset pet...", 160, 201, 4, middle_center);
}

static void drawSettingsClock() {
  sHeader("CLOCK", true);
  sRow(42, "Format"); sStepper(42, opt.clock24 ? "24 h" : "12 h", "<", ">");
  char buf[16];
  if (timeValid()) {
    time_t t = time(nullptr); struct tm tmv; localtime_r(&t, &tmv);
    strftime(buf, sizeof(buf), opt.clock24 ? "%H:%M" : "%I:%M", &tmv);
    sText(buf, 160, 140, 1, middle_center, &fonts::Font8x8C64, 5);
    if (!opt.clock24) sText(tmv.tm_hour < 12 ? "AM" : "PM", 160, 182, 6, middle_center, &fonts::Font8x8C64, 2);
  } else {
    sText("Clock not synced (needs WiFi)", 160, 140, 6, middle_center);
  }
}

static void drawSettingsWeather() {
  sHeader("WEATHER", true);
  sRow(42, "City"); sStepper(42, CITIES[opt.cityIdx].name, "<", ">", 110);
  sButton(6, 92, 308, 40, "Refresh now");
  WeatherData w = weatherSnapshot();
  char buf[48];
  if (w.valid && w.city == opt.cityIdx) {
    time_t ft = (time_t)w.fetchedAt; struct tm ftm; localtime_r(&ft, &ftm);
    char t[12]; fmtClock(t, sizeof(t), ftm.tm_hour, ftm.tm_min);
    snprintf(buf, sizeof(buf), "Updated %s", t);                       sText(buf, 16, 148, 1);
    snprintf(buf, sizeof(buf), "%d C, %s", (int)lroundf(w.temp), weatherText(w.code)); sText(buf, 16, 172, 6);
  } else {
    sText(WiFi.status() == WL_CONNECTED ? "Loading..." : "No WiFi: weather can't update", 16, 148, 6);
  }
  sText("Weather from Open-Meteo, refreshed every 15 min", 160, 230, 6, middle_center, &fonts::Font0);
}

static void drawSettingsInfo() {
  sHeader("INFO", true);
  bool online = WiFi.status() == WL_CONNECTED;
  char v[48];
  uint32_t up = millis() / 1000;
  const char* lab[8] = { "WiFi", "IP", "Signal", "MAC", "Memory", "Uptime", "Clock", "Version" };
  char val[8][48];
  snprintf(val[0], 48, "%s", online ? WiFi.SSID().c_str() : "not connected");
  snprintf(val[1], 48, "%s", online ? WiFi.localIP().toString().c_str() : "-");
  if (online) snprintf(val[2], 48, "%d dBm", (int)WiFi.RSSI()); else snprintf(val[2], 48, "-");
  snprintf(val[3], 48, "%s", WiFi.macAddress().c_str());
  snprintf(val[4], 48, "%u KB free, max %u KB", (unsigned)(ESP.getFreeHeap() / 1024), (unsigned)(ESP.getMaxAllocHeap() / 1024));
  snprintf(val[5], 48, "%lud %02lu:%02lu:%02lu", (unsigned long)(up / 86400), (unsigned long)(up / 3600 % 24),
           (unsigned long)(up / 60 % 60), (unsigned long)(up % 60));
  snprintf(val[6], 48, "%s", timeValid() ? "synced (NTP)" : "not synced");
  snprintf(val[7], 48, "%s (boot: %s)", FW_VERSION, resetReasonText());
  for (int i = 0; i < 8; ++i) {
    sText(lab[i], 14, 44 + i * 23, 6);
    snprintf(v, sizeof(v), "%.27s", val[i]);
    sText(v, 92, 44 + i * 23, 1);
  }
}

static void drawSettingsWifi() {
  sHeader("WIFI", true);
  char buf[64];
  int st = WiFi.status();
  int col = 1;
  if (wifiTry == WT_CONNECTING)   { snprintf(buf, sizeof(buf), "Connecting to %.20s...", trySsid); col = 6; }
  else if (wifiTry == WT_FAIL)    { snprintf(buf, sizeof(buf), "Failed. Wrong password?");           col = 8; }
  else if (st == WL_CONNECTED)    { snprintf(buf, sizeof(buf), "Connected: %.18s %d dBm", WiFi.SSID().c_str(), (int)WiFi.RSSI()); col = 0xe; }
  else if (wifiSsid()[0])         { snprintf(buf, sizeof(buf), "Not connected (%.18s)", wifiSsid());  col = 8; }
  else                            { snprintf(buf, sizeof(buf), "No WiFi set");                       col = 8; }
  sText(buf, 10, 44, col);
  sButton(6, 66, 98, 32, scanning ? "..." : "Scan");
  sButton(108, 66, 98, 32, "Type name");
  sButton(212, 66, 48, 32, "^", 0xd);
  sButton(266, 66, 48, 32, "v", 0xd);
  if (scanning) { sText("Scanning...", 160, 160, 6, middle_center); return; }
  if (scanFailed) { sText("Scan failed. Tap Scan again.", 160, 160, 8, middle_center); return; }
  if (scanCount == 0) { sText("Tap Scan to find networks", 160, 160, 6, middle_center); return; }
  for (int r = 0; r < SCAN_ROWS; ++r) {
    int i = scanPage * SCAN_ROWS + r;
    if (i >= scanCount) break;
    int y = 104 + r * 44;
    widget.fillRoundRect(6, y, 308, 40, 8, 4);
    widget.drawRoundRect(6, y, 308, 40, 8, 7);
    snprintf(buf, sizeof(buf), "%.27s", scanList[i].ssid);
    sText(buf, 14, y + 12, 1);
    if (!scanList[i].open) artToSprite(widget, ART_I_LOCK, 8, 8, 262, y + 12, 2);
    sSignalBars(284, y + 12, scanList[i].rssi, 0xa);
  }
  int pages = (scanCount + SCAN_ROWS - 1) / SCAN_ROWS;
  snprintf(buf, sizeof(buf), "%d/%d", scanPage + 1, pages);
  sText(buf, 314, 236, 6, bottom_right, &fonts::Font0);
}

static void drawSettingsKeyboard() {
  sHeader(kbTarget == KB_SSID ? "WIFI NAME" : "PASSWORD", true);
  if (kbTarget == KB_PASS) {
    char t[40]; snprintf(t, sizeof(t), "%.20s", newSsid);
    sText(t, 316, 14, 0, top_right, &fonts::Font0);
  }
  // text field: shows the end of the text if it is long
  widget.fillRoundRect(4, 40, 312, 30, 6, 4);
  widget.drawRoundRect(4, 40, 312, 30, 6, 7);
  int len = strlen(kbText);
  const char* shown = kbText + max(0, len - 36);
  sText(shown, 12, 47, 1);
  if ((millis() / 500) & 1) widget.fillRect(12 + strlen(shown) * 8, 47, 2, 16, 1);   // blinking cursor
  int layout = kbSym ? 2 : (kbCaps ? 1 : 0);
  bool pressedOn = millis() < kbPressedUntil;
  for (int r = 0; r < 4; ++r) for (int c = 0; c < 10; ++c) {
    char ch = KB_ROWS[layout][r][c];
    if (ch == ' ') continue;
    int x = c * KB_KEY_W, y = KB_TOP + r * KB_KEY_H;
    int bg = (pressedOn && kbPressed == r * 10 + c) ? 0xd : 4;
    widget.fillRoundRect(x + 1, y + 1, KB_KEY_W - 2, KB_KEY_H - 3, 5, bg);
    widget.drawRoundRect(x + 1, y + 1, KB_KEY_W - 2, KB_KEY_H - 3, 5, 7);
    char s[2] = { ch, 0 };
    sText(s, x + KB_KEY_W / 2, y + KB_KEY_H / 2, 1, middle_center);
  }
  sButton(0, KB_BOTTOM_Y, 48, 28, "aA", kbCaps ? 9 : 0xd);
  sButton(48, KB_BOTTOM_Y, 48, 28, "#+=", kbSym ? 9 : 0xd);
  sButton(96, KB_BOTTOM_Y, 112, 28, "space");
  sButton(208, KB_BOTTOM_Y, 56, 28, "DEL", 0xd);
  sButton(264, KB_BOTTOM_Y, 56, 28, "OK", 0xe, 4);
}

static void drawSettingsReset() {
  sHeader("RESET PET", true);
  sText("Start over with a new egg?", 160, 70, 1, middle_center);
  sText("Age, stats and the adult form", 160, 104, 6, middle_center);
  sText("will be lost. This can't be undone.", 160, 124, 6, middle_center);
  sButton(16, 168, 136, 44, "Cancel");
  sButton(168, 168, 136, 44, "Reset", 8, 4);
}

void renderSettings() {
  for (int i = 0; i < 16; ++i) widget.setPaletteColor(i, PAL_RGB[i]);   // settings use the game palette
  widget.setPaletteColor(2, furColor());
  widget.setPaletteColor(3, lightFurColor());
  widget.setPaletteColor(0xc, 0x8EC9F0);
  widget.fillScreen(0);
  switch (setScreen) {
    case SS_HOME:     drawSettingsHome();     break;
    case SS_WIFI:     drawSettingsWifi();     break;
    case SS_KEYBOARD: drawSettingsKeyboard(); break;
    case SS_DISPLAY:  drawSettingsDisplay();  break;
    case SS_PET:      drawSettingsPet();      break;
    case SS_CLOCK:    drawSettingsClock();    break;
    case SS_WEATHER:  drawSettingsWeather();  break;
    case SS_INFO:     drawSettingsInfo();     break;
    case SS_RESET:    drawSettingsReset();    break;
  }
  if (millis() < toastUntil && toastText[0]) {           // short message at the bottom
    widget.setFont(&fonts::AsciiFont8x16);
    int w = widget.textWidth(toastText) + 20;
    widget.fillRoundRect(160 - w / 2, 196, w, 28, 8, 1);
    sText(toastText, 160, 210, 4, middle_center);
  }
  widget.pushSprite(0, 0);
  setLastDraw = millis();
  setDirty = false;
}

// ---------- WiFi scan + connect ----------
static void startScan() {
  WiFi.mode(WIFI_STA);
  WiFi.scanDelete();
  int16_t r = WiFi.scanNetworks(true);                  // async: the UI keeps running
  scanning = (r == WIFI_SCAN_RUNNING);
  scanFailed = !scanning;
  scanCount = 0; scanPage = 0;
  Serial.printf("[wifi] scan %s\n", scanning ? "started" : "failed to start");
}

static void collectScan(int n) {
  scanCount = 0;
  for (int i = 0; i < n; ++i) {
    String s = WiFi.SSID(i);
    if (s.length() == 0) continue;                       // hidden network
    int rssi = WiFi.RSSI(i);
    bool open = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
    int found = -1;
    for (int k = 0; k < scanCount; ++k) if (strcmp(scanList[k].ssid, s.c_str()) == 0) { found = k; break; }
    if (found >= 0) { if (rssi > scanList[found].rssi) scanList[found].rssi = rssi; continue; }   // same name: keep the strongest
    if (scanCount >= MAX_SCAN) continue;
    snprintf(scanList[scanCount].ssid, sizeof(scanList[0].ssid), "%s", s.c_str());
    scanList[scanCount].rssi = rssi; scanList[scanCount].open = open;
    scanCount++;
  }
  // strongest first
  for (int a = 0; a < scanCount; ++a) for (int b = a + 1; b < scanCount; ++b)
    if (scanList[b].rssi > scanList[a].rssi) { ScanItem t = scanList[a]; scanList[a] = scanList[b]; scanList[b] = t; }
}

static void startWifiTry(const char* ssid, const char* pass) {
  snprintf(trySsid, sizeof(trySsid), "%s", ssid);
  snprintf(tryPass, sizeof(tryPass), "%s", pass);
  wifiTry = WT_CONNECTING; wifiTryAt = millis();
  Serial.printf("[wifi] trying %s ...\n", trySsid);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.disconnect();
  WiFi.begin(trySsid, tryPass);
  configTime(TZ_OFFSET_SEC, 0, "pool.ntp.org", "time.google.com");
  setScreen = SS_WIFI; setDirty = true;
}

// Called every loop: finishes scans and connect attempts (works on any page)
void updateSettings(uint32_t now) {
  if (scanning) {
    int16_t n = WiFi.scanComplete();
    if (n != WIFI_SCAN_RUNNING) {
      scanning = false;
      if (n < 0) scanFailed = true; else collectScan(n);
      WiFi.scanDelete();
      Serial.printf("[wifi] scan done: %d networks\n", scanCount);
      setDirty = true;
    }
  }
  if (wifiTry == WT_CONNECTING) {
    uint32_t t = msSince(now, wifiTryAt);
    int st = WiFi.status();
    if (st == WL_CONNECTED && t > 1500) {                // (wait a moment so an old "connected" is not counted)
      snprintf(opt.wifiSsid, sizeof(opt.wifiSsid), "%s", trySsid);
      snprintf(opt.wifiPass, sizeof(opt.wifiPass), "%s", tryPass);
      saveSettings();                                    // only saved after it really worked
      wifiTry = WT_OK;
      weatherRefreshRequested = true;
      toast("Connected! Saved");
      Serial.printf("[wifi] connected to %s, saved\n", trySsid);
    } else if (t > 20000 || (t > 3000 && (st == WL_CONNECT_FAILED || st == WL_NO_SSID_AVAIL))) {
      wifiTry = WT_FAIL;
      Serial.printf("[wifi] could not connect to %s (status %d), going back\n", trySsid, st);
      WiFi.disconnect();
      if (wifiSsid()[0]) WiFi.begin(wifiSsid(), wifiPass());   // back to the network that worked before
      toast("Could not connect");
    }
  }
}

// ---------- taps ----------
static void stepHour(uint8_t& h, int d, uint8_t other) {
  h = (h + 24 + d) % 24;
  if (h == other) h = (h + 24 + d) % 24;                 // sleep and wake can't be the same hour
}

static void keyboardTap(int x, int y) {
  if (y >= KB_TOP && y < KB_BOTTOM_Y) {
    int r = (y - KB_TOP) / KB_KEY_H, c = x / KB_KEY_W;
    if (r < 0 || r > 3 || c < 0 || c > 9) return;
    int layout = kbSym ? 2 : (kbCaps ? 1 : 0);
    char ch = KB_ROWS[layout][r][c];
    if (ch == ' ') return;
    size_t maxLen = (kbTarget == KB_SSID) ? 32 : 63;
    size_t len = strlen(kbText);
    if (len < maxLen) { kbText[len] = ch; kbText[len + 1] = 0; }
    kbPressed = r * 10 + c; kbPressedUntil = millis() + 150;
    return;
  }
  if (y < KB_BOTTOM_Y) return;
  if (x < 48)       { kbCaps = !kbCaps; kbSym = false; }
  else if (x < 96)  { kbSym = !kbSym; }
  else if (x < 208) { size_t len = strlen(kbText); size_t maxLen = (kbTarget == KB_SSID) ? 32 : 63;
                      if (len < maxLen) { kbText[len] = ' '; kbText[len + 1] = 0; } }
  else if (x < 264) { size_t len = strlen(kbText); if (len) kbText[len - 1] = 0; }
  else {                                                 // OK
    if (kbTarget == KB_SSID) {
      if (!kbText[0]) { toast("Type the WiFi name"); return; }
      snprintf(newSsid, sizeof(newSsid), "%.32s", kbText);   // (keyboard allows max 32)
      kbTarget = KB_PASS; kbText[0] = 0;                 // next: the password
    } else {
      size_t len = strlen(kbText);
      if (len > 0 && len < 8) { toast("Password: 8+ characters"); return; }   // WPA2 minimum
      startWifiTry(newSsid, kbText);
      kbText[0] = 0;
    }
  }
}

void settingsTap(int x, int y) {
  // back button on every sub screen
  if (setScreen != SS_HOME && hit(x, y, 0, 0, 60, 36)) {
    setScreen = (setScreen == SS_KEYBOARD) ? SS_WIFI : (setScreen == SS_RESET) ? SS_PET : SS_HOME;
    renderSettings();
    return;
  }
  switch (setScreen) {
    case SS_HOME:
      for (int i = 0; i < N_TILES; ++i) {
        int tx, ty; tileRect(i, tx, ty);
        if (hit(x, y, tx, ty, 96, 90)) {
          setScreen = HOME_TILES[i];
          if (setScreen == SS_WIFI) { if (wifiTry != WT_CONNECTING) wifiTry = WT_IDLE; if (scanCount == 0 && !scanning) startScan(); }
        }
      }
      break;
    case SS_DISPLAY:
      if      (hit(x, y, 166, 47, 40, 32))  { opt.brightness = max(10, opt.brightness - 10); saveSettings(); }
      else if (hit(x, y, 268, 47, 40, 32))  { opt.brightness = min(100, opt.brightness + 10); saveSettings(); }
      else if (hit(x, y, 166, 93, 40, 32))  { opt.dimIdx = (opt.dimIdx + N_DIM - 1) % N_DIM; saveSettings(); }
      else if (hit(x, y, 268, 93, 40, 32))  { opt.dimIdx = (opt.dimIdx + 1) % N_DIM; saveSettings(); }
      else if (hit(x, y, 166, 139, 40, 32)) { opt.offIdx = (opt.offIdx + N_OFF - 1) % N_OFF; saveSettings(); }
      else if (hit(x, y, 268, 139, 40, 32)) { opt.offIdx = (opt.offIdx + 1) % N_OFF; saveSettings(); }
      else if (hit(x, y, 6, 180, 308, 42))  { opt.nightDim = !opt.nightDim; saveSettings(); }
      break;
    case SS_PET:
      if      (hit(x, y, 166, 47, 40, 32))  { stepHour(opt.sleepHour, -1, opt.wakeHour); saveSettings(); }
      else if (hit(x, y, 268, 47, 40, 32))  { stepHour(opt.sleepHour, +1, opt.wakeHour); saveSettings(); }
      else if (hit(x, y, 166, 93, 40, 32))  { stepHour(opt.wakeHour, -1, opt.sleepHour); saveSettings(); }
      else if (hit(x, y, 268, 93, 40, 32))  { stepHour(opt.wakeHour, +1, opt.sleepHour); saveSettings(); }
      else if (hit(x, y, 6, 180, 308, 42))  setScreen = SS_RESET;
      break;
    case SS_CLOCK:
      if (hit(x, y, 166, 47, 40, 32) || hit(x, y, 268, 47, 40, 32)) { opt.clock24 = !opt.clock24; saveSettings(); }
      break;
    case SS_WEATHER:
      if (hit(x, y, 110, 47, 40, 32) || hit(x, y, 268, 47, 40, 32)) {
        int d = (x < 200) ? -1 : 1;
        opt.cityIdx = (opt.cityIdx + N_CITIES + d) % N_CITIES;
        saveSettings();
        weatherRefreshRequested = true;                  // fetch the new city now
      } else if (hit(x, y, 6, 92, 308, 40)) {
        weatherRefreshRequested = true;
        toast("Refreshing...");
      }
      break;
    case SS_WIFI:
      if (hit(x, y, 6, 66, 98, 32))         { if (!scanning) startScan(); }
      else if (hit(x, y, 108, 66, 98, 32))  { kbTarget = KB_SSID; kbText[0] = 0; kbCaps = kbSym = false; setScreen = SS_KEYBOARD; }
      else if (hit(x, y, 212, 66, 48, 32))  { if (scanPage > 0) scanPage--; }
      else if (hit(x, y, 266, 66, 48, 32))  { if ((scanPage + 1) * SCAN_ROWS < scanCount) scanPage++; }
      else if (!scanning && y >= 104) {
        int r = (y - 104) / 44, i = scanPage * SCAN_ROWS + r;
        if (r < SCAN_ROWS && i < scanCount) {
          snprintf(newSsid, sizeof(newSsid), "%s", scanList[i].ssid);
          if (scanList[i].open) startWifiTry(newSsid, "");
          else { kbTarget = KB_PASS; kbText[0] = 0; kbCaps = kbSym = false; setScreen = SS_KEYBOARD; }
        }
      }
      break;
    case SS_KEYBOARD:
      keyboardTap(x, y);
      break;
    case SS_RESET:
      if (hit(x, y, 16, 168, 136, 44)) setScreen = SS_PET;
      else if (hit(x, y, 168, 168, 136, 44)) {
        Serial.println("[save] RESET from settings");
        resetPet(); mode = M_MAIN;
        setScreen = SS_PET;
        toast("New egg started");
      }
      break;
    default: break;
  }
  renderSettings();
}
