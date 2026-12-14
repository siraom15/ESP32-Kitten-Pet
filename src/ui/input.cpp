// =====================================================================
//  input.cpp - touch: taps, swipes between pages, long press
// =====================================================================
#include <Arduino.h>
#include "../core/config.h"
#include "input.h"
#include "display.h"
#include "game_ui.h"
#include "widget.h"
#include "settings_ui.h"
#include "../net/weather.h"
#include "backlight.h"
#include "../pet/pet.h"
#include "../pet/minigames.h"

Page page = PAGE_WIDGET;            // boot on page 1 (widget)

// Page order left -> right: widget, game, settings
static int pageIndex(Page p) { return p == PAGE_WIDGET ? 0 : p == PAGE_GAME ? 1 : 2; }
static Page pageAt(int i)    { return i <= 0 ? PAGE_WIDGET : i == 1 ? PAGE_GAME : PAGE_SETTINGS; }

void showPage(Page p) {
  if (p == page) return;
  page = p;
  Serial.printf("[page] %s\n", p == PAGE_GAME ? "game" : p == PAGE_WIDGET ? "widget" : "settings");
  if (page == PAGE_GAME)        { drawBars(); renderGame(); }
  else if (page == PAGE_WIDGET) { renderWidget(); lastWidgetDraw = millis(); }
  else                          { setScreen = SS_HOME; renderSettings(); }
}

static void onTap(int x, int y) {
  if (page == PAGE_SETTINGS) { settingsTap(x, y); return; }
  if (page == PAGE_WIDGET) {                     // tap on widget = refresh weather now
    weatherRefreshRequested = true;
    return;
  }
  gameTap(x, y);
}

// Touch state: taps and swipes are decided when the finger lifts
static bool penDown = false, resetDone = false;
static bool swallowTouch = false;
static bool liveTouch = false;      // this touch goes straight to a mini game (no tap / swipe)          // this touch only woke the screen: don't act on it
static uint32_t lastSeenMs = 0, pressStart = 0;
static int pressX = 0, pressY = 0, curX = 0, curY = 0;

static void onRelease() {
  int dx = curX - pressX, dy = curY - pressY;
  if (abs(dx) >= SWIPE_MIN_PX && abs(dx) > abs(dy)) {
    if (page == PAGE_SETTINGS && setScreen != SS_HOME) return;   // inside a settings screen: use the < button
    // finger moved left -> next page, right -> previous page
    showPage(pageAt(constrain(pageIndex(page) + (dx < 0 ? 1 : -1), 0, 2)));
    return;
  }
  if (abs(dx) > TAP_MAX_MOVE || abs(dy) > TAP_MAX_MOVE) return;   // a drag, not a tap
  onTap(pressX, pressY);
}

void pollTouch(uint32_t now) {
  // ----- Touch -----
  int32_t x, y;
  bool touching = lcd.getTouch(&x, &y);
  if (touching) {
    lastSeenMs = now;
    if (!penDown) {
      penDown = true; resetDone = false; pressStart = now; pressX = curX = x; pressY = curY = y;
      swallowTouch = screenIdle(now);       // screen was dimmed/off: this touch just wakes it up
      if (swallowTouch) { lastWidgetDraw = 0; setDirty = true; Serial.println("[screen] wake"); }
      // a touch on the room while a mini game runs is live input (drag / rub / whack)
      liveTouch = !swallowTouch && page == PAGE_GAME && miniGameActive() && y >= ROOM_Y && y < ROOM_Y + ROOM_H;
      if (liveTouch) miniGameTouch(x, y - ROOM_Y, true, now);
    } else {
      curX = x; curY = y;
      if (liveTouch) miniGameTouch(x, y - ROOM_Y, false, now);
    }
    lastTouchMs = now;
    // hold the bottom-right Call icon 5 s on the game page = reset save
    if (!resetDone && !swallowTouch && page == PAGE_GAME && pressX >= 240 && pressY >= 240 - BAR_H &&
        abs(curX - pressX) < TAP_MAX_MOVE && now - pressStart > 5000) {
      Serial.println("[save] RESET by long press");
      resetPet(); mode = M_MAIN;
      resetDone = true;                     // do not reset again while still holding
    }
  } else if (penDown && now - lastSeenMs > RELEASE_MS) {
    penDown = false;
    if (liveTouch) miniGameRelease();
    else if (!resetDone && !swallowTouch) onRelease();
    swallowTouch = false; liveTouch = false;
  }
}
