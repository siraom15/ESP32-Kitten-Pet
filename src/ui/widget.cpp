// =====================================================================
//  widget.cpp - page 1: date, time, weather, mini cat
// =====================================================================
#include <Arduino.h>
#include <WiFi.h>
#include "../core/config.h"
#include "widget.h"
#include "display.h"
#include "../net/weather.h"
#include "../pet/pet.h"
#include "game_ui.h"
#include "../art/art.h"
#include "../art/widget_art.h"
#include "../core/util.h"
#include "../net/settings_store.h"

uint32_t lastWidgetDraw = 0;

static const int STARS[][2] = { {30,70},{80,95},{140,20},{170,60},{205,35},{120,110},{60,128},{230,100},{190,120},{150,90},{100,50},{215,70} };

// Pixel text on the widget. size = whole-number scale, shadow < 0 = no shadow.
// Returns the text width in pixels.
static int wText(const char* s, int x, int y, const lgfx::IFont* font, int size, int color,
          int shadow = -1, uint8_t datum = top_left) {
  widget.setFont(font);
  widget.setTextSize(size);
  widget.setTextDatum(datum);
  if (shadow >= 0) {
    int o = max(1, size / 2);
    widget.setTextColor(shadow);
    widget.drawString(s, x + o, y + o);
  }
  widget.setTextColor(color);
  widget.drawString(s, x, y);
  int w = widget.textWidth(s);
  widget.setTextSize(1);
  return w;
}

void renderWidget() {
  WeatherData w = weatherSnapshot();
  if (w.city != opt.cityIdx) w.valid = false;          // city just changed: wait for the new data

  bool tv = timeValid();
  time_t now = time(nullptr);
  struct tm tmv; localtime_r(&now, &tmv);
  bool night = w.valid ? !w.isDay : (tv ? (tmv.tm_hour < 6 || tmv.tm_hour >= 18) : false);
  const uint32_t* pal = night ? WIDGET_NIGHT : WIDGET_DAY;
  for (int i = 0; i < 16; ++i) widget.setPaletteColor(i, pal[i]);
  widget.setPaletteColor(0xe, furColor());             // the mini cat keeps its real fur color

  // --- Background: sky bands, decoration, hills ---
  widget.fillRect(0, 0, 320, 80, 0x0);
  widget.fillRect(0, 80, 320, 60, 0xa);
  widget.fillRect(0, 140, 320, 100, 0xb);
  if (night) {
    for (auto& s : STARS) widget.fillRect(s[0], s[1], 2, 2, 0x4);
  } else {
    artToSprite(widget, WART_CLOUD, 16, 16, 268, 44, 2);
    artToSprite(widget, WART_CLOUD, 16, 16, 180, 4, 1);
  }
  widget.fillEllipse(50, 164, 90, 36, 0xd);
  widget.fillEllipse(235, 172, 125, 38, 0xd);

  // --- Header: city + date ---
  int shadow = night ? 0xf : 0x4;                      // text shadow: dark at night, white by day
  char buf[48];
  wText(CITIES[opt.cityIdx].name, 16, 10, &fonts::Font8x8C64, 1, 0x9);
  if (tv) { strftime(buf, sizeof(buf), "%a %d %b %Y", &tmv); upcase(buf); }
  else    snprintf(buf, sizeof(buf), "%s", wifiSsid()[0] ? "SYNCING TIME..." : "SET WIFI IN SETTINGS");
  wText(buf, 16, 24, &fonts::Font8x8C64, 2, 0x1, shadow);

  // --- Page dots: page 1 widget [active], page 2 game, page 3 settings ---
  widget.fillRect(272, 14, 8, 8, 0x1);
  widget.drawRect(286, 14, 8, 8, 0x9);
  widget.drawRect(300, 14, 8, 8, 0x9);

  // --- Big clock (8x8 pixel font at 5x = 40 px tall) ---
  if (tv) strftime(buf, sizeof(buf), opt.clock24 ? "%H:%M" : "%I:%M", &tmv); else strcpy(buf, "--:--");
  int clockW = wText(buf, 14, 52, &fonts::Font8x8C64, 5, 0x1, shadow);
  if (tv) {
    if (!opt.clock24) wText(tmv.tm_hour < 12 ? "AM" : "PM", 16 + clockW, 56, &fonts::Font8x8C64, 2, 0x9);
    strftime(buf, sizeof(buf), ":%S", &tmv); wText(buf, 16 + clockW, 76, &fonts::Font8x8C64, 2, 0x9);
  }

  // --- Mini cat (shows your pet's state while you look at the clock) ---
  int catXw = 254, catYw = 100;
  if (pet.stage == DEAD)      artToSprite(widget, ART_GRAVE, 16, 16, catXw, catYw, 3, false, -1, -1, GAME_TO_WIDGET);
  else if (pet.asleep)        artToSprite(widget, ART_SLEEP, 16, 16, catXw, catYw, 3, false, -1, -1, GAME_TO_WIDGET);
  else                        artToSprite(widget, catArt(), 16, 16, catXw, catYw, 3, false, -1, -1, GAME_TO_WIDGET);
  Need nb;
  if (currentBubble(nb)) {                             // same thought bubble as in the game room
    drawBubble(widget, 218, 100, nb.icon, nb.alert, false, 0x4, 0xf, 0xc, GAME_TO_WIDGET);
  } else if (pet.asleep) {
    wText("Z", 234, 104, &fonts::Font8x8C64, 2, 0x9);
  }

  // --- Weather card ---
  widget.fillRoundRect(10, 150, 300, 82, 12, 0x2);
  if (!w.valid) {
    wText("No weather data yet", 24, 164, &fonts::AsciiFont8x16, 1, 0x1);
    const char* why = !wifiSsid()[0] ? "Set WiFi in Settings (page 3)"
                    : WiFi.status() != WL_CONNECTED ? "Connecting to WiFi..."
                    : (w.error[0] ? w.error : "Loading...");
    wText(why, 24, 190, &fonts::AsciiFont8x16, 1, 0x9);
  } else {
    artToSprite(widget, weatherIcon(w.code, w.isDay), 16, 16, 22, 160, 3);   // 48x48 icon
    // temperature: 8x8 font at 4x, pixel degree ring, "C" at 2x
    snprintf(buf, sizeof(buf), "%d", (int)lroundf(w.temp));
    int tw = wText(buf, 80, 158, &fonts::Font8x8C64, 4, 0x1);
    widget.drawRect(80 + tw + 2, 158, 6, 6, 0x1);
    widget.drawRect(80 + tw + 3, 159, 4, 4, 0x1);
    wText("C", 80 + tw + 10, 158, &fonts::Font8x8C64, 2, 0x1);
    // condition + sun times
    wText(weatherText(w.code), 80, 196, &fonts::AsciiFont8x16, 1, 0x9);
    char sr[12], ss[12]; fmtHHMM(sr, sizeof(sr), w.sunrise); fmtHHMM(ss, sizeof(ss), w.sunset);
    snprintf(buf, sizeof(buf), "SUNRISE %s   SUNSET %s", sr, ss);
    wText(buf, 22, 218, &fonts::Font0, 1, 0x9);
    // right column (8x16 pixel font)
    snprintf(buf, sizeof(buf), "H %d  L %d", (int)lroundf(w.tMax), (int)lroundf(w.tMin));
    wText(buf, 204, 156, &fonts::AsciiFont8x16, 1, 0x1);
    snprintf(buf, sizeof(buf), "Rain  %d%%", w.rainPct);              wText(buf, 204, 172, &fonts::AsciiFont8x16, 1, 0x9);
    snprintf(buf, sizeof(buf), "Hum   %d%%", w.humidity);             wText(buf, 204, 188, &fonts::AsciiFont8x16, 1, 0x9);
    snprintf(buf, sizeof(buf), "Feels %d", (int)lroundf(w.feels));    wText(buf, 204, 204, &fonts::AsciiFont8x16, 1, 0x9);
    // last update time
    if (w.fetchedAt) {
      time_t ft = (time_t)w.fetchedAt; struct tm ftm; localtime_r(&ft, &ftm);
      char t[12]; fmtClock(t, sizeof(t), ftm.tm_hour, ftm.tm_min);
      snprintf(buf, sizeof(buf), "UPD %s", t);
      wText(buf, 300, 218, &fonts::Font0, 1, 0x9, -1, top_right);
    }
  }
  widget.pushSprite(0, 0);
}
