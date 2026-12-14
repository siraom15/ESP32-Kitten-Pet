// =====================================================================
//  Pixel Cat - a Tamagotchi-style pet game + desk widget   (v10)
//  Board:   LOLIN32 (ESP32-WROOM-32)
//  Display: 2.8" ST7789 320x240 (landscape)   Touch: XPT2046
//  Library: LovyanGFX, ArduinoJson 7 (install "ArduinoJson" by Benoit Blanchon)
//  Board package: esp32 by Espressif 3.3.x
//  Wiring: images/full-wiring-ch2.png
//
//  Files (Arduino compiles the sketch root + everything under src/):
//    pet-game.ino          setup() + loop(): starts everything and runs the main loop
//    secrets.h             WiFi name/password (optional: WiFi can also be set in Settings)
//                          + OTA_PASSWORD to allow uploading over WiFi. Not in git.
//    src/core/
//      config.h            all tunable numbers: pins, game rules, timings, build options
//      game_types.h        shared enums / structs (Pet, Settings, WeatherData, ...)
//      util.h/.cpp         small helpers (time, text)
//    src/pet/
//      pet.h/.cpp          game rules, player actions, save/load, the cat's looks
//      minigames.h/.cpp    Game icon: catch fish, pet the cat, whack-a-mouse
//    src/ui/
//      display.h/.cpp      screen + touch setup, sprites, palettes, pixel-art drawing
//      game_ui.h/.cpp      page 2: room, icon bars, feeding animation
//      widget.h/.cpp       page 1: date, time, weather, mini cat
//      settings_ui.h/.cpp  page 3: settings screens + on-screen keyboard
//      input.h/.cpp        touch: taps, swipes, long press
//      backlight.h/.cpp    brightness, auto dim, auto off
//    src/net/
//      pet_net.h/.cpp      WiFi + clock (NTP) + upload over WiFi (OTA)
//                          (not "network.h": on Windows it would hide the
//                          core's Network.h, because file names ignore case)
//      weather.h/.cpp      Open-Meteo weather (background task on core 0)
//      settings_store.h/.cpp  settings saved in flash, WiFi + OTA passwords
//    src/art/
//      art.h, widget_art.h pixel art
//
//  Includes use paths relative to the including file (e.g. "../core/config.h").
//  Arduino IDE tabs show only the files in the sketch root; open files under
//  src/ with File > Open or another editor.
//
//  Pages (like phone home screens), swipe LEFT = next page, swipe RIGHT = back:
//    page 1 = widget (date, time, weather)  <- shown at boot
//    page 2 = pet game
//    page 3 = settings
//
//  Game rules (agreed in chapter 0):
//    Hunger / Happy: 4 hearts each, lose 1 heart every 30 min, paused while asleep
//    Top icons: Feed, Light, Game, Medicine   Bottom icons: Clean, Status, Scold, Call (indicator)
//    Game icon: catch fish (12 fish = win), pet the cat, whack-a-mouse (10 hits = win), 30 s each
//    Ignoring a call for 15 min = 1 care mistake
//    Poop ~1 h after eating; poop left 2 h = sick; snack load 5 = sick
//    Sick 6 h (awake) untreated or starving 12 h = death (grave + ghost)
//    Egg -> Baby -> Child -> Teen -> Adult (good / normal / naughty) -> departs at age 15, leaves an egg
//    1 real day = 1 year in game. Auto-saves to flash (survives power loss).
//
//  Reset save: on the game page, hold the bottom-right "Call" icon for 5 seconds.
// =====================================================================

#include "src/core/config.h"
#include "src/ui/display.h"
#include "src/pet/pet.h"
#include "src/ui/game_ui.h"
#include "src/pet/minigames.h"
#include "src/ui/widget.h"
#include "src/ui/settings_ui.h"
#include "src/net/settings_store.h"
#include "src/net/weather.h"
#include "src/net/pet_net.h"
#include "src/ui/input.h"
#include "src/ui/backlight.h"
#include "src/core/util.h"

static uint32_t lastTick = 0, lastSave = 0, lastRender = 0;
static uint32_t drawnWeatherVersion = 0;

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.printf("\n[boot] Pixel Cat %s, last reset: %s\n", FW_VERSION, resetReasonText());
  Serial.printf("[boot] backlight PWM %s, SPI write %lu Hz\n",
                USE_BACKLIGHT_PWM ? "ON" : "OFF (GPIO25 held HIGH)", (unsigned long)SPI_WRITE_HZ);
  delay(300);
  loadSettings();                   // before anything that uses them (bedtime, WiFi, brightness)
  initDisplay();
  initBacklight();
  lcd.setFont(&fonts::Font2);
  lcd.fillScreen(TFT_BLACK);
  initSprites();
  initPetSave();

  lcd.setTextColor(TFT_WHITE, TFT_BLACK); lcd.setTextDatum(middle_center);
  lcd.drawString("Connecting...", 160, 120);
  startWiFi();
  catchUpOffline();
  savePet("boot");
  startWeatherTask();

  lcd.fillScreen(TFT_BLACK);
  renderWidget();                   // boot on page 1 (widget)
  lastWidgetDraw = millis();
  lastTick = lastSave = millis();   // game time starts counting now
  lastTouchMs = millis();           // auto dim / off counts from boot
}

// Once a minute: uptime, memory, weather task stack (to spot crashes, leaks, power problems)
static void logHealth(uint32_t now) {
  static uint32_t lastAlive = 0;
  if (msSince(now, lastAlive) < 60000) return;
  lastAlive = now;
  Serial.printf("[alive] up %lu min, heap %u (max block %u), weather stack free %u, backlight %d, page %d\n",
                (unsigned long)(now / 60000), (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap(),
                weatherTaskHandle ? (unsigned)uxTaskGetStackHighWaterMark(weatherTaskHandle) : 0u, blNow, (int)page);
}

static void drawPage(uint32_t now) {
  if (blNow == 0) return;                                                    // screen off: skip drawing
  if (page == PAGE_GAME) {
    uint32_t frameMs = miniGameActive() ? MINIGAME_FRAME_MS : 100;           // games ~30 fps, room ~10 fps
    if (now - lastRender >= frameMs) { lastRender = now; renderGame(); }
  } else if (page == PAGE_WIDGET) {
    if (now - lastWidgetDraw >= 1000 || drawnWeatherVersion != weatherVersion) {
      lastWidgetDraw = now; drawnWeatherVersion = weatherVersion;
      renderWidget();                                                        // once per second
    }
  } else {
    if (setDirty || msSince(now, setLastDraw) >= 500) renderSettings();      // 2 fps (status, cursor)
  }
}

void loop() {
  handleOTA();      // upload over WiFi (does nothing until WiFi is up and OTA_PASSWORD is set)
  uint32_t now = millis();
  pollTouch(now);
  now = millis();   // touch handling may have drawn to the LCD (takes real time): read the clock again

  // Game time: every second (runs on every page)
  if (now - lastTick >= 1000) {
    lastTick += 1000;
    logNetworkState();
    bool tv = timeValid();
    simStep(1 * TIME_SCALE, tv, tv ? hourOf(time(nullptr)) : 12);
  }

  updateGameAnimation(now);
  updateEating(now);
  updateMiniGame(now);
  updateSettings(now);
  updateBacklight(now);
  logHealth(now);
  updateGameModes(now);
  drawPage(now);

  // Save: after a change (10 s debounce) or every 5 min
  if ((dirty && now - lastSave > 10000) || now - lastSave > SAVE_EVERY_MS) {
    lastSave = now; savePet(dirty ? "changed" : "periodic");
  }
}
