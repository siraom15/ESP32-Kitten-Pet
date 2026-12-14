// =====================================================================
//  minigames.cpp - the Game icon: catch fish, pet the cat, whack-a-mouse
//
//  Catch fish : drag the cat left/right, catch fish, avoid fish bones (3 lives).
//               Win = FISH_WIN fish in MINIGAME_MS.
//  Pet the cat: rub the cat until the purr meter is full -> happy +1 (no weight change).
//  Whack-a-mouse: mice pop out of 3 holes, tap them. Win = MOUSE_WIN hits in MINIGAME_MS.
//  Fish / mouse win = the old game reward (happy +1, weight -1), see applyGameResult().
//  Both speed up as the time runs out.
// =====================================================================
#include <Arduino.h>
#include "../core/config.h"
#include "minigames.h"
#include "../ui/game_ui.h"
#include "../ui/display.h"
#include "pet.h"
#include "../art/art.h"
#include "../core/util.h"

// ---------- shared state ----------
static uint32_t gameStart = 0, lastUpdate = 0, menuOpenedAt = 0;
static bool     touchDown = false;
static int      touchX = 0, touchY = 0;
static char     resultText[32];

bool miniGameActive() { return mode == M_FISH || mode == M_MOUSE || mode == M_PETTING; }

// 0.0 at the start -> 1.0 at the end (the games speed up)
static float progress(uint32_t now) { return min(1.0f, msSince(now, gameStart) / (float)MINIGAME_MS); }

static void finishGame(bool won) {
  touchDown = false;
  applyGameResult(won);
  showMsg(won ? MSG_HAPPY : MSG_TEXT, resultText, 2500);
}

// Time bar (top right): how much of the game is left
static void drawTimeBar(uint32_t elapsed, uint32_t total) {
  int w = 112 - (int)(112UL * min(elapsed, total) / total);
  room.fillRoundRect(200, 8, 116, 14, 4, 4);
  room.drawRoundRect(200, 8, 116, 14, 4, 1);
  if (w > 0) room.fillRect(202, 10, w, 10, w > 30 ? 0xe : 8);
}
// Score box (top left): icon + number
static void drawScore(const char* icon, int score) {
  room.fillRoundRect(4, 4, 76, 26, 6, 4);
  room.drawRoundRect(4, 4, 76, 26, 6, 1);
  artToSprite(room, icon, 8, 8, 10, 9, 2);
  char buf[8]; snprintf(buf, sizeof(buf), "x %d", score);
  roomText(buf, 32, 17, 1, middle_left);
}

// =====================================================================
//  Menu
// =====================================================================
static const char* const MENU_TITLE[3] = { "FISH", "PET", "MOUSE" };

void openGameMenu() { mode = M_GAMESEL; menuOpenedAt = millis(); }

static void startFish(uint32_t now);
static void startPet(uint32_t now);
static void startMouse(uint32_t now);

void gameMenuTap(int x, int y) {
  uint32_t now = millis();
  int i = constrain(x / 104, 0, 2);
  Serial.printf("[game] %s\n", MENU_TITLE[i]);
  if (i == 0) startFish(now); else if (i == 1) startPet(now); else startMouse(now);
}

static void drawMenu() {
  room.fillScreen(0);
  const char* icons[3] = { ART_I_FEED, ART_I_HEART, ART_I_MOUSE };
  for (int i = 0; i < 3; ++i) {
    int x = 6 + i * 104;
    room.fillRoundRect(x, 8, 100, 144, 10, 4);
    room.drawRoundRect(x, 8, 100, 144, 10, 1);
    artToSprite(room, icons[i], 8, 8, x + 26, 32, 6);
    roomTitle(MENU_TITLE[i], x + 50, 124);
  }
}

// =====================================================================
//  Catch fish
// =====================================================================
constexpr int FISH_CAT_S = 3;                  // catcher cat: 16 x 3 = 48 px
constexpr int ITEM_S = 3;                      // falling items: 8 x 3 = 24 px
constexpr int MAX_DROPS = 8;
struct Drop { float y; int16_t x; bool bone, live; };
static Drop  drops[MAX_DROPS];
static int   fishScore = 0, fishLives = 3;
static float catPos = 0;                       // left edge of the catcher cat
static int   catFacing = -1;
static uint32_t nextDrop = 0;

static void startFish(uint32_t now) {
  mode = M_FISH; gameStart = lastUpdate = now; nextDrop = now + 600;
  fishScore = 0; fishLives = 3;
  catPos = (ROOM_W - 16 * FISH_CAT_S) / 2;
  for (auto& d : drops) d.live = false;
}

static void updateFish(uint32_t now, float dt) {
  float p = progress(now);
  if (touchDown) {                             // the cat follows the finger (smoothed: touch is noisy)
    float target = touchX - 8 * FISH_CAT_S;
    float step = (target - catPos) * 0.5f;
    if (step > 1) catFacing = 1; else if (step < -1) catFacing = -1;
    catPos += step;
  }
  catPos = constrain(catPos, 0.0f, (float)(ROOM_W - 16 * FISH_CAT_S));

  if ((int32_t)(now - nextDrop) >= 0) {        // new fish or bone, faster later
    nextDrop = now + (uint32_t)(900 - 450 * p);
    for (auto& d : drops) if (!d.live) {
      d.live = true; d.bone = random(100) < 30;
      d.x = random(ROOM_W - 8 * ITEM_S); d.y = -8 * ITEM_S;
      break;
    }
  }
  float speed = 50 + 70 * p;                   // pixels per second
  int mouth = FLOOR_Y - 16 * FISH_CAT_S + 10;  // catch line (around the cat's head)
  for (auto& d : drops) {
    if (!d.live) continue;
    d.y += speed * dt;
    int cx = d.x + 4 * ITEM_S;
    bool overCat = cx > catPos + 6 && cx < catPos + 16 * FISH_CAT_S - 6;
    if (overCat && d.y + 8 * ITEM_S >= mouth && d.y < mouth + 12) {
      d.live = false;
      if (d.bone) fishLives--; else fishScore++;
    } else if (d.y > ROOM_H) {
      d.live = false;                          // missed (no penalty)
    }
  }
}

static void drawFish() {
  drawHouse(true);
  for (auto& d : drops)
    if (d.live) artToSprite(room, d.bone ? ART_I_BONE : ART_I_FEED, 8, 8, d.x, (int)d.y, ITEM_S);
  artToSprite(room, catArt(), 16, 16, (int)catPos, FLOOR_Y - 16 * FISH_CAT_S, FISH_CAT_S, catFacing > 0);
  drawScore(ART_I_FEED, fishScore);
  for (int i = 0; i < 3; ++i)                  // lives
    artToSprite(room, ART_I_HEART, 8, 8, 90 + i * 20, 9, 2, false, i < fishLives ? -1 : 8, i < fishLives ? -1 : 13);
  drawTimeBar(msSince(millis(), gameStart), MINIGAME_MS);
}

// =====================================================================
//  Pet the cat
// =====================================================================
constexpr int MAX_HEARTS = 6;
struct FloatHeart { int16_t x, y; uint32_t t; bool live; };
static FloatHeart hearts[MAX_HEARTS];
static float petMeter = 0, heartAcc = 0;
static int   lastRubX = 0, lastRubY = 0;
static bool  rubbing = false;

static void startPet(uint32_t now) {
  mode = M_PETTING; gameStart = lastUpdate = now;
  petMeter = heartAcc = 0; rubbing = false;
  for (auto& h : hearts) h.live = false;
}

static void petCatRect(int& x, int& y, int& w, int& h) {
  int s = catScale();
  w = 16 * s; h = 16 * s; x = (ROOM_W - w) / 2; y = FLOOR_Y - h;
}

static void rub(int x, int y, bool first) {
  int cx, cy, cw, ch; petCatRect(cx, cy, cw, ch);
  bool onCat = x >= cx && x < cx + cw && y >= cy && y < cy + ch;
  if (!onCat || first || !rubbing) { rubbing = onCat; lastRubX = x; lastRubY = y; return; }
  int d = min(abs(x - lastRubX) + abs(y - lastRubY), 40);   // ignore touch jumps
  lastRubX = x; lastRubY = y;
  petMeter += d; heartAcc += d;
  if (heartAcc >= 150) {                       // a little heart where the finger is
    heartAcc = 0;
    for (auto& h : hearts) if (!h.live) { h.live = true; h.x = x - 8; h.y = y - 16; h.t = millis(); break; }
  }
}

static void updatePet(uint32_t now) {
  for (auto& h : hearts) if (h.live && msSince(now, h.t) > 1000) h.live = false;
  if (petMeter >= PET_GOAL_PX) {
    touchDown = false; rubbing = false;
    actPetting();
    showMsg(MSG_HAPPY, "Purr~ Happy!", 2500);
  } else if (msSince(now, gameStart) > PET_TIME_MS) {
    touchDown = false; rubbing = false;
    showMsg(MSG_TEXT, "Maybe later...", 1500);
  }
}

static void drawPet() {
  drawHouse(true);
  int cx, cy, cw, ch; petCatRect(cx, cy, cw, ch);
  int bob = (rubbing && ((millis() / 150) & 1)) ? 2 : 0;    // happy wiggle while rubbed
  artToSprite(room, catArt(), 16, 16, cx, cy + bob, catScale());
  uint32_t now = millis();
  for (auto& h : hearts)
    if (h.live) artToSprite(room, ART_I_HEART, 8, 8, h.x, h.y - (int)(msSince(now, h.t) / 25), 2);
  int w = (int)(196 * min(petMeter, PET_GOAL_PX) / PET_GOAL_PX);   // purr meter
  room.fillRoundRect(60, 6, 200, 16, 5, 4);
  room.drawRoundRect(60, 6, 200, 16, 5, 1);
  if (w > 0) room.fillRect(62, 8, w, 12, 5);
  roomBanner(rubbing ? "purr..." : "Rub the cat!", ROOM_H - 24);
}

// =====================================================================
//  Whack-a-mouse
// =====================================================================
constexpr int HOLES = 3;
constexpr int HOLE_X[HOLES] = { 64, 160, 256 };
constexpr int HOLE_Y = 128;
constexpr int MOUSE_S = 5;                     // 8 x 5 = 40 px
enum HoleState : uint8_t { H_EMPTY, H_UP, H_BONKED };
struct Hole { HoleState state; uint32_t t; };
static Hole     holes[HOLES];
static int      mouseHits = 0;
static uint32_t nextMouse = 0, pawUntil = 0;
static int      pawX = 0, pawY = 0;

static void startMouse(uint32_t now) {
  mode = M_MOUSE; gameStart = lastUpdate = now; nextMouse = now + 700;
  mouseHits = 0; pawUntil = 0;
  for (auto& h : holes) h.state = H_EMPTY;
}

static void whack(int x, int y, uint32_t now) {
  pawX = x; pawY = y; pawUntil = now + 200;
  for (auto& h : holes) {
    int i = &h - holes;
    if (h.state == H_UP && abs(x - HOLE_X[i]) < 36 && y > HOLE_Y - 52 && y < HOLE_Y + 14) {
      h.state = H_BONKED; h.t = now; mouseHits++;
      break;
    }
  }
}

static void updateMouse(uint32_t now) {
  float p = progress(now);
  uint32_t upMs = (uint32_t)(1100 - 500 * p), gapMs = (uint32_t)(400 - 200 * p);
  for (auto& h : holes) {
    if (h.state == H_UP && msSince(now, h.t) > upMs) h.state = H_EMPTY;       // got away
    if (h.state == H_BONKED && msSince(now, h.t) > 300) h.state = H_EMPTY;
  }
  if ((int32_t)(now - nextMouse) >= 0) {
    int start = random(HOLES);
    for (int k = 0; k < HOLES; ++k) {
      Hole& h = holes[(start + k) % HOLES];
      if (h.state == H_EMPTY) { h.state = H_UP; h.t = now; break; }
    }
    nextMouse = now + gapMs + (uint32_t)(upMs * 0.6f);   // later on, two mice can be up at once
  }
}

static void drawMouse() {
  drawHouse(true);
  uint32_t now = millis();
  for (int i = 0; i < HOLES; ++i) {
    room.fillEllipse(HOLE_X[i], HOLE_Y, 32, 10, 1);          // the hole
    room.drawEllipse(HOLE_X[i], HOLE_Y, 32, 10, 6);
    if (holes[i].state == H_EMPTY) continue;
    float rise = holes[i].state == H_UP ? min(1.0f, msSince(now, holes[i].t) / 120.0f) : 1.0f;
    int my = HOLE_Y - (int)(36 * rise);
    room.setClipRect(0, 0, ROOM_W, HOLE_Y + 2);              // only the part above the hole shows
    artToSprite(room, ART_I_MOUSE, 8, 8, HOLE_X[i] - 4 * MOUSE_S, my, MOUSE_S);
    room.clearClipRect();
    if (holes[i].state == H_BONKED) artToSprite(room, ART_I_STAR, 8, 8, HOLE_X[i] - 12, my - 20, 3);
  }
  if (now < pawUntil) artToSprite(room, ART_I_PAW, 8, 8, pawX - 12, pawY - 12, 3);
  drawScore(ART_I_MOUSE, mouseHits);
  drawTimeBar(msSince(now, gameStart), MINIGAME_MS);
}

// =====================================================================
//  Shared entry points
// =====================================================================
void miniGameTouch(int x, int y, bool first, uint32_t now) {
  touchX = x; touchY = y;
  if (!miniGameActive()) return;
  touchDown = true;
  if (mode == M_MOUSE && first) whack(x, y, now);
  if (mode == M_PETTING) rub(x, y, first);
}

void miniGameRelease() { touchDown = false; rubbing = false; }

void updateMiniGame(uint32_t now) {
  if (mode == M_GAMESEL) { if (msSince(now, menuOpenedAt) > 8000) mode = M_MAIN; return; }
  if (!miniGameActive()) { lastUpdate = now; return; }
  if (!canInteract()) { mode = M_MAIN; touchDown = false; return; }   // fell asleep / died meanwhile
  float dt = min(msSince(now, lastUpdate), (uint32_t)100) / 1000.0f;
  lastUpdate = now;
  switch (mode) {
    case M_FISH:
      updateFish(now, dt);
      if (fishLives <= 0 || msSince(now, gameStart) >= MINIGAME_MS) {
        bool won = fishScore >= FISH_WIN;
        snprintf(resultText, sizeof(resultText), "%d fish! %s", fishScore, won ? "Win!" : "Try again");
        Serial.printf("[game] fish %d, lives %d -> %s\n", fishScore, fishLives, won ? "win" : "lose");
        finishGame(won);
      }
      break;
    case M_MOUSE:
      updateMouse(now);
      if (msSince(now, gameStart) >= MINIGAME_MS) {
        bool won = mouseHits >= MOUSE_WIN;
        snprintf(resultText, sizeof(resultText), "%d hits! %s", mouseHits, won ? "Win!" : "Try again");
        Serial.printf("[game] mouse %d -> %s\n", mouseHits, won ? "win" : "lose");
        finishGame(won);
      }
      break;
    case M_PETTING:
      updatePet(now);
      break;
    default: break;
  }
}

void drawMiniGame() {
  switch (mode) {
    case M_GAMESEL: drawMenu();  break;
    case M_FISH:    drawFish();  break;
    case M_PETTING: drawPet();   break;
    case M_MOUSE:   drawMouse(); break;
    default: break;
  }
}
