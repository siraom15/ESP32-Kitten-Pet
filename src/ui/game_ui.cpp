// =====================================================================
//  game_ui.cpp - page 2: the pet's room
// =====================================================================
#include <Arduino.h>
#include "../core/config.h"
#include "game_ui.h"
#include "display.h"
#include "../pet/pet.h"
#include "../art/art.h"
#include "../art/widget_art.h"
#include "../core/util.h"
#include "../pet/minigames.h"

constexpr int BED_X = 4, BED_W = 88;         // cat bed (left side of the floor)
constexpr int BOWL_X = 102, BOWL_W = 24;     // food bowl
Mode mode = M_MAIN;

static const char* TOP_ICONS[4] = { ART_I_FEED, ART_I_LIGHT, ART_I_GAME, ART_I_MED };
static const char* BOT_ICONS[4] = { ART_I_CLEAN, ART_I_STATUS, ART_I_SCOLD, ART_I_CALL };
static int pressedIcon = -1;              // 0-3 top, 4-7 bottom (highlight when tapped)
static uint32_t pressedUntil = 0;
static uint8_t drawnCall = 255;           // call state the bars were last drawn with

// The widget's cloud art, recolored for the game palette (6 -> white, 7/f -> light gray)
static const uint8_t CLOUD_IN_ROOM[16] = { 0x0, 0x1, 0x2, 0x3, 0x4, 0x5, 0x4, 0xd, 0x8, 0x9, 0xa, 0xb, 0xc, 0xd, 0xe, 0xd };

void drawBars() {
  for (int i = 0; i < 8; ++i) {
    int x = (i % 4) * 80, y = (i < 4) ? 0 : 240 - BAR_H;
    uint16_t bg = lcd.color565(247, 244, 234);
    if (i == pressedIcon) bg = lcd.color565(214, 209, 196);
    if (i == 7 && pet.callReason != CALL_NONE) bg = lcd.color565(240, 160, 150);
    lcd.fillRect(x, y, 80, BAR_H, bg);
    lcd.drawFastVLine(x + 79, y, BAR_H, lcd.color565(214, 209, 196));
    const char* ic = (i < 4) ? TOP_ICONS[i] : BOT_ICONS[i - 4];
    if (i == 7 && pet.callReason == CALL_NONE) artToLcd(ic, 8, 8, x + 28, y + 8, 3, 9, 13);   // call light off = gray
    else artToLcd(ic, 8, 8, x + 28, y + 8, 3);
  }
  drawnCall = pet.callReason;
}

// ----- Main scene state -----
// catDir: +1 = moving/facing right, -1 = left. The art faces left (tail on the right),
// so the sprite is mirrored when the cat faces right.
static int catX = 150; static int catDir = -1; static uint8_t animFrame = 0; static uint32_t nextAnim = 0;
// ----- Temporary messages / animations -----
static MsgKind msgKind = MSG_TEXT; static const char* msgText = ""; static uint32_t msgStart = 0, msgDur = 0;
void showMsg(MsgKind k, const char* text, uint32_t ms) { mode = M_MSG; msgKind = k; msgText = text; msgStart = millis(); msgDur = ms; }
// ----- Feed menu -----
static uint32_t feedOpenedAt = 0;
// ----- Eating sequence -----
static const uint32_t EAT_DROP_MS = 600, EAT_CHEW_MS = 2400, EAT_DONE_MS = 1600, EAT_WALK_MAX_MS = 5000;
static EatPhase eatPhase = EAT_DROP; static uint32_t eatPhaseAt = 0, nextEatStep = 0; static bool eatSnack = false; static int eatTargetX = 0;
static uint32_t fullUntil = 0;            // show the "full" bubble until this time
// ----- Status pages -----
static int statusPage = 0;

static void setFurColors() {
  room.setPaletteColor(2, furColor());
  room.setPaletteColor(3, lightFurColor());
}

// ---------- small drawing helpers ----------
static void drawHearts(int n, int x, int y) {
  for (int i = 0; i < 4; ++i)
    artToSprite(room, ART_I_HEART, 8, 8, x + i * 36, y, 4, false, (i < n) ? -1 : 8, (i < n) ? -1 : 13);
}

// Body text: 8x16 pixel font
void roomText(const char* s, int x, int y, int color, uint8_t datum) {
  room.setFont(&fonts::AsciiFont8x16); room.setTextSize(1);
  room.setTextDatum(datum); room.setTextColor(color); room.drawString(s, x, y);
}
// Titles: chunky 8x8 font at 2x (upper case only, this font has no lower case)
void roomTitle(const char* s, int x, int y, int color) {
  room.setFont(&fonts::Font8x8C64); room.setTextSize(2);
  room.setTextDatum(middle_center); room.setTextColor(color); room.drawString(s, x, y);
  room.setTextSize(1);
}
// Text in a white rounded box at the top of the room (readable on any background)
void roomBanner(const char* s, int y) {
  room.setFont(&fonts::AsciiFont8x16); room.setTextSize(1);
  int w = room.textWidth(s) + 16;
  room.fillRoundRect(160 - w / 2, y, w, 22, 6, 4);
  room.drawRoundRect(160 - w / 2, y, w, 22, 6, 1);
  roomText(s, 160, y + 11, 1);
}

// The one bubble to show now (cycles through all needs every 2 s). Returns false = nothing to show.
bool currentBubble(Need& b) {
  Need list[8];
  if (millis() < fullUntil && !pet.asleep && pet.hunger >= 4) { b = { ART_I_FULL, false }; return true; }
  int n = petNeeds(list);
  if (n > 0) { b = list[(millis() / 2000) % n]; return true; }
  // all good: hum a little tune now and then
  if (!pet.asleep && pet.stage >= BABY && pet.stage <= ADULT && pet.hunger >= 3 && pet.happy >= 3 &&
      (millis() / 1000) % 10 < 2) { b = { ART_I_NOTE, false }; return true; }
  return false;
}

// ---------- the house ----------
static void drawWindow(bool night) {
  room.fillRect(196, 12, 81, 65, 4);                 // white frame
  room.fillRect(200, 16, 73, 57, 0xc);               // sky (palette slot c = day or night blue)
  if (night) {
    room.fillCircle(255, 29, 7, 9);                  // crescent moon
    room.fillCircle(259, 26, 7, 0xc);
    const int st[][2] = { {210,24},{226,40},{214,58},{240,30},{262,58},{250,48} };
    for (auto& p : st) room.fillRect(p[0], p[1], 2, 2, 4);
  } else {
    artToSprite(room, WART_CLOUD, 16, 16, 204, 26, 2, false, -1, -1, CLOUD_IN_ROOM);
  }
  room.fillRect(235, 16, 3, 57, 4);                  // window bars
  room.fillRect(200, 43, 73, 3, 4);
  room.fillRect(192, 76, 89, 5, 6);                  // sill
}

static void drawBedBack() {
  room.fillRoundRect(BED_X, FLOOR_Y - 18, BED_W, 20, 8, 8);
  room.fillRoundRect(BED_X + 6, FLOOR_Y - 20, BED_W - 12, 10, 5, 4);   // cushion
}
static void drawBedFront() {
  room.fillRoundRect(BED_X, FLOOR_Y - 8, BED_W, 10, 5, 8);
  room.drawFastHLine(BED_X + 6, FLOOR_Y - 7, BED_W - 12, 5);           // pink highlight
}

// food: nullptr = empty bowl. bitesLeft 0..4, eatFromRight = which side the cat bites from
static void drawBowl(const char* food, int foodY, int bitesLeft, bool eatFromRight) {
  room.fillRoundRect(BOWL_X + 2, FLOOR_Y - 10, BOWL_W - 4, 6, 2, 0x1);  // dark inside of the bowl
  if (food && bitesLeft > 0) {
    int cut = (4 - bitesLeft) * 2;                    // 2 columns per bite
    if (eatFromRight) artCols(room, food, 8, 8, BOWL_X + 4, foodY, 2, 0, 8 - cut);
    else              artCols(room, food, 8, 8, BOWL_X + 4, foodY, 2, cut, 8);
  }
  room.fillRoundRect(BOWL_X, FLOOR_Y - 7, BOWL_W, 9, 3, 0xa);            // bowl front
  room.drawFastHLine(BOWL_X + 1, FLOOR_Y - 7, BOWL_W - 2, 4);            // rim
}

void drawHouse(bool lightsOn) {
  bool night = isNightNow();
  room.setPaletteColor(0xc, night ? 0x1B2550 : 0x8EC9F0);
  if (!lightsOn) {                                   // dark room, only the window glows
    room.fillScreen(0xb);
    drawWindow(night);
    return;
  }
  room.fillScreen(0);                                // cream wall
  for (int x = 10; x < ROOM_W; x += 20) room.fillRect(x, 0, 3, WALL_BOTTOM - 4, 4);   // wallpaper stripes
  room.fillRect(0, WALL_BOTTOM - 4, ROOM_W, 4, 6);  // baseboard
  room.fillRect(0, WALL_BOTTOM, ROOM_W, ROOM_H - WALL_BOTTOM, 0xf);   // wood floor
  for (int row = 0; row < 3; ++row) {                // planks, joints staggered per row
    int y0 = WALL_BOTTOM + row * 16;
    if (row) room.drawFastHLine(0, y0, ROOM_W, 6);
    for (int x = (row & 1) ? 20 : 0; x < ROOM_W; x += 40) room.drawFastVLine(x, y0, 16, 6);
  }
  drawWindow(night);
  room.fillRect(128, 22, 39, 31, 6);                 // picture frame with a fish
  room.fillRect(131, 25, 33, 25, 0xd);
  artToSprite(room, ART_I_FEED, 8, 8, 135, 29, 2);
  artToSprite(room, ART_PLANT, 16, 16, 284, WALL_BOTTOM - 32, 2);
}

static void drawPoops() {
  for (int i = 0; i < pet.poops; ++i) artToSprite(room, ART_I_POOP, 8, 8, 296 - i * 28, FLOOR_Y - 22, 3);
}

// Right edge the cat may walk to (poops take space on the right)
static int catMaxX() {
  int w = 16 * catScale();
  return max(0, ROOM_W - w - (pet.poops ? pet.poops * 28 + 4 : 0));
}

// Sleeping cat lies in the bed (smaller scale so it fits)
static void drawSleepingCat() {
  int ss = min(catScale(), 5);
  drawBedBack();
  artToSprite(room, ART_SLEEP, 16, 16, BED_X + (BED_W - 16 * ss) / 2 + ss, FLOOR_Y - 6 - 15 * ss, ss);
  drawBedFront();
  int zy = FLOOR_Y - 16 * ss - 4 - (animFrame % 4) * 3;              // floating Zzz (left of the bubble)
  artToSprite(room, ART_I_ZZZ, 8, 8, BED_X + 8, zy, 2, false, 1, pet.lightsOn ? 1 : 4);
}

// Bubble above the cat's head (right side, or left side when near the right wall)
static void drawCatBubble(const Need& b, int catLeft, int bob) {
  int s = catScale(), w = 16 * s, top = FLOOR_Y - 16 * s;
  int bx = catLeft + w - 8, by = max(2, top - 34) + bob;
  bool tailLeft = true;
  if (bx + 32 > ROOM_W - 2) { bx = catLeft - 24; tailLeft = false; }
  drawBubble(room, bx, by, b.icon, b.alert, tailLeft, 4, 1, 8);
}

// Draws the pet for the main scene / message scene. withBubble = show its needs.
static void drawPetInRoom(bool withBubble) {
  if (pet.stage == EGG) {
    int wob = (animFrame & 1) ? 6 : 0;
    artToSprite(room, ART_EGG, 16, 16, 112 + wob - 3, FLOOR_Y - 96, 6);
    return;
  }
  if (pet.stage == DEAD) {
    artToSprite(room, ART_GRAVE, 16, 16, 64, FLOOR_Y - 96, 6);
    artToSprite(room, ART_GHOST, 16, 16, 180, 8 + ((animFrame & 1) ? 6 : 0), 5, false, 0xf, 0xd);
    return;
  }
  if (pet.stage == GONE) {
    artToSprite(room, ART_EGG, 16, 16, 136, FLOOR_Y - 64, 4);
    return;
  }
  Need b;
  bool hasBubble = withBubble && currentBubble(b);
  if (pet.asleep) {
    drawSleepingCat();
    if (hasBubble) drawBubble(room, BED_X + BED_W - 6, 52, b.icon, b.alert, true, 4, 1, 8);   // below the status panel
    return;
  }
  int s = catScale();
  int bob = (animFrame & 1) ? 2 : 0;
  artToSprite(room, catArt(), 16, 16, catX, FLOOR_Y - 16 * s + bob, s, catDir > 0);
  if (hasBubble) drawCatBubble(b, catX, bob);
}

// Always-visible status panel (top-left): food hearts and happy hearts
static void drawHud() {
  if (pet.stage < BABY || pet.stage > ADULT) return;
  room.fillRoundRect(4, 4, 96, 42, 6, 4);
  room.drawRoundRect(4, 4, 96, 42, 6, 1);
  artToSprite(room, ART_I_FEED, 8, 8, 9, 8, 2);           // row 1: food
  artToSprite(room, ART_I_FULL, 8, 8, 9, 26, 2);          // row 2: happy (smiley)
  for (int i = 0; i < 4; ++i) {                           // empty heart = red -> light gray
    bool f = i < pet.hunger, h = i < pet.happy;
    artToSprite(room, ART_I_HEART, 8, 8, 30 + i * 17, 8, 2, false, f ? -1 : 8, f ? -1 : 13);
    artToSprite(room, ART_I_HEART, 8, 8, 30 + i * 17, 26, 2, false, h ? -1 : 8, h ? -1 : 13);
  }
}

// "m:ss" until the egg hatches
static const char* hatchText() {
  static char buf[32];
  uint32_t left = (pet.ageSec < EGG_SEC) ? EGG_SEC - pet.ageSec : 0;
  snprintf(buf, sizeof(buf), "Hatching in %lu:%02lu", (unsigned long)(left / 60), (unsigned long)(left % 60));
  return buf;
}

// ---------- scenes ----------
static void drawRoomMain() {
  drawHouse(pet.lightsOn);
  if (pet.lightsOn && pet.stage >= BABY && pet.stage <= ADULT) drawBowl(nullptr, 0, 0, false);
  if (pet.stage >= BABY && pet.stage <= ADULT) drawPoops();
  if (catX > catMaxX()) catX = catMaxX();
  drawPetInRoom(true);
  if (pet.stage == EGG)  roomBanner(hatchText());
  drawHud();
  if (pet.stage == DEAD) roomBanner("Tap to start a new egg", 132);
  if (pet.stage == GONE) { roomBanner("Your cat left on a journey"); roomBanner("and left you an egg. Tap!", 32); }
}

static void drawRoomFeed() {
  room.fillScreen(0);
  room.fillRoundRect(8, 8, 148, 144, 10, 4);    room.drawRoundRect(8, 8, 148, 144, 10, 1);
  room.fillRoundRect(164, 8, 148, 144, 10, 4);  room.drawRoundRect(164, 8, 148, 144, 10, 1);
  artToSprite(room, ART_I_FEED, 8, 8, 54, 34, 7);
  artToSprite(room, ART_I_SNACK, 8, 8, 210, 34, 7);
  roomTitle("MEAL", 82, 124); roomTitle("SNACK", 238, 124);
}

static void drawRoomEat() {
  uint32_t t = msSince(millis(), eatPhaseAt);
  const char* food = eatSnack ? ART_I_SNACK : ART_I_FEED;
  int s = catScale(), w = 16 * s, top = FLOOR_Y - 16 * s;
  bool fromRight = catX + w / 2 > BOWL_X + BOWL_W / 2;
  drawHouse(true);
  drawPoops();
  int foodRest = FLOOR_Y - 18;                       // food resting in the bowl
  switch (eatPhase) {
    case EAT_DROP: drawBowl(food, -16 + (int)(t * (foodRest + 16) / EAT_DROP_MS), 4, fromRight); break;
    case EAT_WALK: drawBowl(food, foodRest, 4, fromRight); break;
    case EAT_CHEW: drawBowl(food, foodRest, 4 - (int)min((uint32_t)3, t / (EAT_CHEW_MS / 4)), fromRight); break;
    case EAT_DONE: drawBowl(nullptr, 0, 0, fromRight); break;
  }
  int bob = 0;
  if (eatPhase == EAT_WALK) bob = ((t / 120) & 1) ? 2 : 0;           // little steps
  if (eatPhase == EAT_CHEW) bob = ((t / 250) & 1) ? 4 : 0;           // head down = eating
  artToSprite(room, catArt(), 16, 16, catX, top + bob, s, catDir > 0);
  if (eatPhase == EAT_CHEW) {                        // crumbs + "nom"
    int cx = fromRight ? BOWL_X + BOWL_W - 4 : BOWL_X + 2;
    if ((t / 250) & 1) { room.fillRect(cx, FLOOR_Y - 22, 2, 2, eatSnack ? 5 : 9); room.fillRect(cx + 6, FLOOR_Y - 28, 2, 2, eatSnack ? 5 : 9); }
  }
  if (eatPhase == EAT_DONE) {                        // heart floats up from the head
    int hy = max(0, top - 8) - (int)(t / 40);
    if (hy > -16) artToSprite(room, ART_I_HEART, 8, 8, catX + w / 2 - 8, hy, 2);
    // "full" only when the hunger hearts really are full; otherwise just a happy heart
    bool full = !eatSnack && pet.hunger >= 4;
    drawCatBubble({ full ? ART_I_FULL : ART_I_HEART, false }, catX, 0);
    roomBanner(eatSnack ? "Sweet!" : full ? "Yum! I'm full" : "Yum!", ROOM_H - 24);
  }
  drawHud();
}

static void drawRoomStatus() {
  room.fillScreen(0);
  room.fillRoundRect(8, 8, 304, 144, 10, 4);
  room.drawRoundRect(8, 8, 304, 144, 10, 1);
  char buf[40];
  switch (statusPage) {
    case 0: {
      roomTitle("PROFILE", 160, 30);
      uint32_t days = pet.ageSec / 86400UL;
      snprintf(buf, sizeof(buf), "Age         %lu yr", (unsigned long)(pet.stage == EGG ? 0 : days)); roomText(buf, 160, 62);
      snprintf(buf, sizeof(buf), "Weight      %u g", pet.weight);   roomText(buf, 160, 84);
      snprintf(buf, sizeof(buf), "Generation  %u", pet.generation); roomText(buf, 160, 106);
      break; }
    case 1: roomTitle("HUNGER", 160, 30); drawHearts(pet.hunger, 90, 60); break;
    case 2: roomTitle("HAPPY", 160, 30);  drawHearts(pet.happy, 90, 60);  break;
    case 3:
      roomTitle("DISCIPLINE", 160, 30);
      room.drawRect(60, 60, 200, 30, 1);
      room.fillRect(62, 62, 196 * pet.discipline / 100, 26, 0xa);
      break;
  }
  roomText("tap = next", 160, 136, 7);
}

static void drawRoomMsg() {
  uint32_t t = msSince(millis(), msgStart);
  drawHouse(pet.lightsOn);
  if (pet.lightsOn && pet.stage >= BABY && pet.stage <= ADULT) drawBowl(nullptr, 0, 0, false);
  if (msgKind != MSG_CLEAN) drawPoops();             // (clean: poops are already gone)
  drawPetInRoom(false);
  int s = catScale(), w = 16 * s, top = FLOOR_Y - 16 * s;
  bool awake = pet.stage >= BABY && pet.stage <= ADULT && !pet.asleep;
  switch (msgKind) {
    case MSG_MED:   if (awake) drawCatBubble({ ART_I_MED, false }, catX, 0); break;
    case MSG_SCOLD: if (awake) drawCatBubble({ ART_I_SCOLD, true }, catX, 0); break;
    case MSG_NO:    if (awake) drawCatBubble({ ART_I_NO, true }, catX, 0); break;
    case MSG_HAPPY: if (awake) { int hy = max(0, top - 8) - (int)(t / 40); if (hy > -16) artToSprite(room, ART_I_HEART, 8, 8, catX + w / 2 - 8, hy, 2); } break;
    case MSG_CLEAN: {                                // broom sweeps from right to left
      int bx = ROOM_W - (int)(t * (ROOM_W + 48) / max((uint32_t)1, msgDur));
      artToSprite(room, ART_I_CLEAN, 8, 8, bx, FLOOR_Y - 30, 4);
      if ((t / 150) & 1) { room.fillRect(bx + 36, FLOOR_Y - 6, 3, 3, 4); room.fillRect(bx + 44, FLOOR_Y - 14, 2, 2, 9); }
      break; }
    default: break;
  }
  drawHud();
  // with the status panel on screen, messages go to the bottom like subtitles (never over the cat's face)
  if (msgText[0]) roomBanner(msgText, pet.stage >= BABY && pet.stage <= ADULT ? ROOM_H - 24 : 6);
}

void renderGame() {
  setFurColors();
  switch (mode) {
    case M_MAIN:   drawRoomMain();   break;
    case M_FEED:   drawRoomFeed();   break;
    case M_GAMESEL: case M_FISH: case M_MOUSE: case M_PETTING: drawMiniGame(); break;
    case M_STATUS: drawRoomStatus(); break;
    case M_MSG:    drawRoomMsg();    break;
    case M_EAT:    drawRoomEat();    break;
  }
  room.pushSprite(0, ROOM_Y);   // push the whole room at once = no flicker
  if (pet.callReason != drawnCall || (pressedIcon >= 0 && millis() > pressedUntil)) {
    if (millis() > pressedUntil) pressedIcon = -1;
    drawBars();
  }
}

// ---------- eating sequence logic (called from loop) ----------
static void startEating(bool snack) {
  mode = M_EAT; eatSnack = snack; eatPhase = EAT_DROP; eatPhaseAt = millis();
  catX = constrain(catX, 0, catMaxX());
}
// Where the cat stands to eat: always on the right side of the bowl, so even a
// big adult cat never hides the bowl behind its body
static int bowlTargetX() {
  return BOWL_X + BOWL_W - catScale() - 8;    // body overlaps only the bowl's right 8 px
}
void updateEating(uint32_t now) {
  if (mode != M_EAT) return;
  if (!canInteract()) { mode = M_MAIN; return; }     // fell asleep / died meanwhile
  uint32_t t = msSince(now, eatPhaseAt);
  switch (eatPhase) {
    case EAT_DROP:
      if (t >= EAT_DROP_MS) { eatTargetX = bowlTargetX(); eatPhase = EAT_WALK; eatPhaseAt = now; nextEatStep = now; }
      break;
    case EAT_WALK:
      if (now >= nextEatStep) {                      // ~100 px per second
        nextEatStep = now + 40;
        int d = eatTargetX - catX;
        if (abs(d) <= 4) catX = eatTargetX; else { catX += (d > 0) ? 4 : -4; catDir = (d > 0) ? 1 : -1; }
      }
      if (catX == eatTargetX || t > EAT_WALK_MAX_MS) {
        catX = eatTargetX;
        catDir = (catX + 8 * catScale() > BOWL_X + BOWL_W / 2) ? -1 : 1;   // face the bowl
        eatPhase = EAT_CHEW; eatPhaseAt = now;
      }
      break;
    case EAT_CHEW:
      if (t >= EAT_CHEW_MS) {
        eatPhase = EAT_DONE; eatPhaseAt = now;
        if (!eatSnack && pet.hunger >= 4) fullUntil = now + EAT_DONE_MS + 3000;   // keep "full" only if really full
      }
      break;
    case EAT_DONE:
      if (t >= EAT_DONE_MS) mode = M_MAIN;
      break;
  }
}

// =====================================================================
//  INPUT (game page)
// =====================================================================
static void resultMsg(ActResult r, MsgKind okKind, const char* okText) {
  if (r == ACT_OK)              showMsg(okKind, okText, 2000);
  else if (r == ACT_REFUSE)     showMsg(MSG_NO, "No thanks...", 1500);
  else if (r == ACT_NOT_NEEDED) showMsg(MSG_TEXT, "Not needed", 1200);
  else if (pet.stage == EGG)    showMsg(MSG_TEXT, "Still an egg! Wait to hatch", 1800);
  else if (pet.asleep)          showMsg(MSG_TEXT, "Zzz... sleeping", 1500);
  else                          showMsg(MSG_TEXT, "Not now", 1200);
}

static void onIcon(int i) {
  static const char* NAMES[8] = { "feed", "light", "game", "medicine", "clean", "status", "scold", "call" };
  Serial.printf("[tap] icon %s (stage %u, asleep %u)\n", NAMES[i & 7], pet.stage, pet.asleep);
  pressedIcon = i; pressedUntil = millis() + 200; drawBars();
  if (pet.stage == DEAD || pet.stage == GONE) return;
  switch (i) {
    case 0: if (canInteract()) { mode = M_FEED; feedOpenedAt = millis(); } else resultMsg(ACT_BLOCKED, MSG_TEXT, ""); break;
    case 1: actLight(); mode = M_MAIN; break;
    case 2: if (!canInteract()) resultMsg(ACT_BLOCKED, MSG_TEXT, "");
            else if (pet.sick) resultMsg(ACT_REFUSE, MSG_TEXT, "");
            else openGameMenu();
            break;
    case 3: { ActResult r = actMedicine();                   // act first, then read the result
              resultMsg(r, MSG_MED, pet.sick ? "Medicine!" : "All better!"); break; }
    case 4: resultMsg(actClean(), MSG_CLEAN, "Clean!"); break;
    case 5: mode = M_STATUS; statusPage = 0; break;
    case 6: { bool fake = pet.callReason == CALL_FAKE;      // check before scolding clears the call
              ActResult r = actScold();
              resultMsg(r, MSG_SCOLD, fake ? "Good lesson!" : "Why...?"); break; }
    case 7: break;   // indicator only (hold 5 s = reset save)
  }
}

static void onRoomTap(int x, int y) {
  switch (mode) {
    case M_MAIN:
      if (pet.stage == DEAD || pet.stage == GONE) { newEgg(pet.stage == GONE); savePet("new egg"); }
      break;
    case M_FEED: {
      bool snack = x >= 160;
      bool wasSick = pet.sick;
      ActResult r = snack ? actSnack() : actMeal();      // stats change now, the animation follows
      Serial.printf("[feed] %s -> %s, hunger %u/4\n", snack ? "snack" : "meal",
                    r == ACT_OK ? "eating" : r == ACT_REFUSE ? "refused" : "blocked", pet.hunger);
      if (r == ACT_OK) startEating(snack);
      else if (r == ACT_REFUSE) showMsg(MSG_NO, wasSick ? "I feel sick..." : "I'm full!", 1600);
      else resultMsg(r, MSG_TEXT, "");
      break; }
    case M_GAMESEL:
      gameMenuTap(x, y);
      break;
    case M_STATUS:
      if (++statusPage > 3) mode = M_MAIN;
      break;
    default: break;
  }
}

// A tap on the game page: top bar, bottom bar or the room
void gameTap(int x, int y) {
  if (y < BAR_H)              onIcon(x / 80);
  else if (y >= 240 - BAR_H)  onIcon(4 + x / 80);
  else                        onRoomTap(x, y - ROOM_Y);
}

// Animation frames + the cat walking around (every 500 ms)
void updateGameAnimation(uint32_t now) {
  if (now >= nextAnim) {
    nextAnim = now + 500;
    animFrame++;
    if (mode == M_MAIN && pet.stage >= BABY && pet.stage <= ADULT && !pet.asleep) {
      if (random(10) < 2) catDir = -catDir;
      catX += catDir * 8;
      int maxX = catMaxX();
      if (catX < 0) { catX = 0; catDir = 1; }
      if (catX > maxX) { catX = maxX; catDir = -1; }
    }
  }
}

// End temporary modes (feed menu, messages)
void updateGameModes(uint32_t now) {
  if (mode == M_MSG && msSince(now, msgStart) > msgDur) mode = M_MAIN;
  if (mode == M_FEED && msSince(now, feedOpenedAt) > 8000) mode = M_MAIN;
}
