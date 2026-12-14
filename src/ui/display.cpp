// =====================================================================
//  display.cpp - screen setup and pixel-art drawing
// =====================================================================
#include <Arduino.h>
#include "display.h"

LGFX lcd;
LGFX_Sprite room(&lcd);
LGFX_Sprite widget(&lcd);

// Touch calibration for this display (13 Dec 2026)
static uint16_t calData[8] = { 3834, 219, 3776, 3797, 338, 228, 303, 3786 };

// ------------------------- Game palette (16 colors) -------------------------
// Index = character in art.h. Slots 2/3 (fur) change with age and adult type.
uint32_t PAL_RGB[16] = {
  0xF2E3C2, // 0 wall (cream) / menu background
  0x2B2118, // 1 outline
  0xF2A65A, // 2 fur
  0xFFE0B2, // 3 light fur
  0xFFFFFF, // 4 white
  0xE86A8A, // 5 pink
  0x7A5634, // 6 brown (poop)
  0x969BA5, // 7 gray
  0xD9534F, // 8 red
  0xFFDC3C, // 9 yellow
  0x4A90D9, // a blue
  0x000000, // b black (lights off)
  0x8EC9F0, // c window sky (set for day / night every frame)
  0xD2D2D2, // d light gray
  0x3C8C50, // e dark green
  0xC98B55  // f wood floor (the ghost is drawn with f -> d)
};
uint16_t PAL565[16];   // same colors as RGB565, for drawing straight to the LCD (icon bars)

// ------------------------- Widget palettes (day / night) -------------------------
// Same index meaning in both themes, so one drawing routine serves both.
uint32_t WIDGET_DAY[16] = {
  0x8EC9F0, // 0 sky (top)
  0x1E2A3A, // 1 main text
  0xF4F8FC, // 2 card
  0xFF8A3D, // 3 accent / sun rays
  0xFFFFFF, // 4 white
  0xFFD23F, // 5 sun / moon
  0xE8EEF5, // 6 cloud
  0xB8C4D2, // 7 cloud shade
  0x3A7BD5, // 8 rain
  0x5B6B80, // 9 secondary text
  0xA9D6F5, // a sky (middle)
  0xC6E6FA, // b sky (bottom)
  0xE05A5A, // c red
  0x7CC47F, // d hills
  0xF2A65A, // e cat fur
  0x2B2118  // f outline
};
uint32_t WIDGET_NIGHT[16] = {
  0x0E1730, // 0 sky (top)
  0xF2F4FF, // 1 main text
  0x1B2747, // 2 card
  0xFFB347, // 3 accent
  0xFFFFFF, // 4 white / stars
  0xF6E7A8, // 5 moon
  0x5A6A8C, // 6 cloud
  0x3E4C6B, // 7 cloud shade
  0x5AA0FF, // 8 rain
  0x9AA6C4, // 9 secondary text
  0x142046, // a sky (middle)
  0x1C2B5A, // b sky (bottom)
  0xFF6B6B, // c red
  0x1F3B33, // d hills
  0xF2A65A, // e cat fur
  0x0A0C14  // f outline
};
// Map game-palette indices to widget-palette indices (for drawing the cat on the widget)
const uint8_t GAME_TO_WIDGET[16] = { 0x2, 0xf, 0xe, 0x4, 0x4, 0xc, 0x7, 0x9, 0xc, 0x5, 0x8, 0xf, 0x7, 0x6, 0xd, 0x6 };

void initDisplay() {
  lcd.init();
  lcd.setRotation(1);
  lcd.setTouchCalibrate(calData);
}

void initSprites() {
  for (int i = 0; i < 16; ++i) {
    uint32_t c = PAL_RGB[i];
    PAL565[i] = lcd.color565((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF);
  }

  room.setColorDepth(lgfx::palette_4bit);
  widget.setColorDepth(lgfx::palette_4bit);
  if (!room.createSprite(ROOM_W, ROOM_H) || !widget.createSprite(320, 240)) {
    Serial.println("[error] sprite allocation failed");
    lcd.drawString("Sprite alloc failed", 160, 120);
    while (true) delay(1000);
  }
  for (int i = 0; i < 16; ++i) room.setPaletteColor(i, PAL_RGB[i]);
  room.setFont(&fonts::AsciiFont8x16);
  Serial.printf("[mem] sprites ok, free heap = %u, largest block = %u\n",
                (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMaxAllocHeap());
}

// =====================================================================
//  PIXEL ART HELPERS
// =====================================================================
int hexVal(char c) { return (c >= 'a') ? c - 'a' + 10 : c - '0'; }

// Draw into a palette sprite: color = palette index. Optional remap table (16 entries).
void artToSprite(LGFX_Sprite& spr, const char* art, int w, int h, int x, int y, int s,
                 bool flip, int from, int to, const uint8_t* remap) {
  for (int r = 0; r < h; ++r) for (int c = 0; c < w; ++c) {
    char ch = art[r * w + c];
    if (ch == '.') continue;
    int idx = hexVal(ch);
    if (idx == from) idx = to;
    if (remap) idx = remap[idx];
    int cc = flip ? (w - 1 - c) : c;
    spr.fillRect(x + cc * s, y + r * s, s, s, idx);
  }
}
// Draw straight to the LCD (icon bars): color = RGB565
void artToLcd(const char* art, int w, int h, int x, int y, int s, int from, int to) {
  for (int r = 0; r < h; ++r) for (int c = 0; c < w; ++c) {
    char ch = art[r * w + c];
    if (ch == '.') continue;
    int idx = hexVal(ch);
    if (idx == from) idx = to;
    lcd.fillRect(x + c * s, y + r * s, s, s, PAL565[idx]);
  }
}
// Draw only columns c0..c1-1 of a piece of art (used for "bitten" food)
void artCols(LGFX_Sprite& spr, const char* art, int w, int h, int x, int y, int s, int c0, int c1) {
  for (int r = 0; r < h; ++r) for (int c = max(0, c0); c < min(w, c1); ++c) {
    char ch = art[r * w + c];
    if (ch == '.') continue;
    spr.fillRect(x + c * s, y + r * s, s, s, hexVal(ch));
  }
}

// Thought bubble: 32x30 box + tail, with an 8x8 icon at 3x inside (big enough to read at a glance).
// Works on any palette sprite: pass the palette indices for white / ink / red (+ optional icon remap).
void drawBubble(LGFX_Sprite& spr, int x, int y, const char* icon, bool alert, bool tailLeft,
                int white, int ink, int red, const uint8_t* remap) {
  int edge = alert ? red : ink;
  spr.fillRoundRect(x, y, 32, 30, 7, white);
  spr.drawRoundRect(x, y, 32, 30, 7, edge);
  if (alert) spr.drawRoundRect(x + 1, y + 1, 30, 28, 6, edge);   // urgent = thick red border
  if (tailLeft) {          // tail points down-left (cat is below-left)
    spr.fillTriangle(x + 6, y + 27, x + 15, y + 27, x + 6, y + 36, white);
    spr.drawLine(x + 6, y + 28, x + 6, y + 36, edge);
    spr.drawLine(x + 6, y + 36, x + 15, y + 27, edge);
  } else {                 // tail points down-right
    spr.fillTriangle(x + 16, y + 27, x + 25, y + 27, x + 25, y + 36, white);
    spr.drawLine(x + 25, y + 28, x + 25, y + 36, edge);
    spr.drawLine(x + 25, y + 36, x + 16, y + 27, edge);
  }
  artToSprite(spr, icon, 8, 8, x + 4, y + 3, 3, false, -1, -1, remap);
}
