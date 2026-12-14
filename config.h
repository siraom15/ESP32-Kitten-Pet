// =====================================================================
//  config.h - every tunable number in one place (pins, game rules, timings)
// =====================================================================
#pragma once
#include <stdint.h>
#include "game_types.h"

// ------------------------- Build options -------------------------
// USE_BACKLIGHT_PWM 1 = brightness / auto dim / screen off (PWM on GPIO25), Settings shows "Display"
//                   0 = no PWM: GPIO25 is held HIGH, always full brightness, "Display" is hidden.
//                       (13 Dec 2026: with PWM on, the screen went white after a while; with 0 it is fine.)
#define USE_BACKLIGHT_PWM 0
// SPI write clock to the display (40 MHz works; 20000000 is the slower, safer value to try)
#define SPI_WRITE_HZ 40000000

// ------------------------- Game settings -------------------------
// TIME_SCALE: 1 = real time | 60 = 1 real second = 1 game minute (for testing)
#define TIME_SCALE 1

const uint32_t HEART_DROP_SEC   = 30UL * 60;      // lose 1 heart every 30 min
const uint32_t CALL_TIMEOUT_SEC = 15UL * 60;      // unanswered call -> care mistake
const uint32_t CALL_REPEAT_SEC  = 60UL * 60;      // same need may call again after 1 h
const uint32_t POOP_DELAY_SEC   = 60UL * 60;      // poop ~1 h after eating (+-15 min)
const uint32_t POOP_SICK_SEC    = 2UL * 3600;     // poop left 2 h -> sick
const uint8_t  SNACK_SICK_LOAD  = 5;              // snack load 5 -> sick (drops 1 per hour)
const uint32_t SICK_DEATH_SEC   = 6UL * 3600;     // sick 6 h (awake) -> death
const uint32_t STARVE_DEATH_SEC = 12UL * 3600;    // hunger 0 for 12 h -> death
const uint32_t EGG_SEC          = 5UL * 60;       // egg hatches after 5 min
const uint32_t BABY_END_SEC     = 60UL * 60;      // baby for 1 h
const uint32_t CHILD_END_SEC    = 24UL * 3600;    // child until age 1 (1 day)
const uint32_t TEEN_END_SEC     = 72UL * 3600;    // teen until age 3
const uint32_t DEPART_AGE_DAYS  = 15;             // departs at age 15 and leaves an egg
const uint8_t  DEFAULT_SLEEP_HOUR = 21;           // default bedtime 21:00 (changeable in Settings > Pet)
const uint8_t  DEFAULT_WAKE_HOUR  = 8;            // default wake-up 08:00
const uint8_t  MAX_POOP         = 4;
const uint32_t OFFLINE_CAP_SEC  = 24UL * 3600;    // offline catch-up is capped at 24 h
const uint32_t SAVE_EVERY_MS    = 5UL * 60 * 1000;
const long     TZ_OFFSET_SEC    = 7L * 3600;      // Thailand, UTC+7

// ------------------------- Widget settings -------------------------
// Weather cities (Settings > Weather). Approximate city-centre coordinates.
inline constexpr City CITIES[] = {
  { "BANGKOK",    13.7563f, 100.5018f },
  { "CHIANG MAI", 18.7883f,  98.9853f },
  { "PHUKET",      7.8804f,  98.3923f },
  { "KHON KAEN",  16.4419f, 102.8360f },
  { "HAT YAI",     7.0086f, 100.4747f },
  { "PATTAYA",    12.9236f, 100.8825f },
  { "KORAT",      14.9799f, 102.0978f },
};
constexpr int N_CITIES = sizeof(CITIES) / sizeof(CITIES[0]);
const uint32_t WEATHER_EVERY_MS = 15UL * 60 * 1000;   // refresh weather every 15 min
const uint32_t WEATHER_RETRY_MS = 60UL * 1000;        // retry after 1 min on failure

// ------------------------- Display settings -------------------------
inline constexpr uint32_t    DIM_SEC[] = { 0, 30, 60, 300, 600 };            // auto dim after (0 = never)
inline constexpr const char* DIM_TXT[] = { "Never", "30 s", "1 min", "5 min", "10 min" };
inline constexpr uint32_t    OFF_SEC[] = { 0, 60, 300, 600, 1800 };          // screen off after (0 = never)
inline constexpr const char* OFF_TXT[] = { "Never", "1 min", "5 min", "10 min", "30 min" };
constexpr int  N_DIM = 5, N_OFF = 5;
const uint8_t  DIM_LEVEL_PCT = 10;          // brightness while dimmed
const uint32_t NIGHT_DIM_SEC = 10;          // night dim: dim after 10 s without touch
inline constexpr const char* FW_VERSION = "v10.1";

// ------------------------- Upload over WiFi (OTA) -------------------------
// Turned on only when secrets.h has:   #define OTA_PASSWORD "your-password"
// Arduino IDE: Tools > Port > "pixel-cat at 192.168.x.x" (network port), then Upload.
inline constexpr const char* OTA_HOSTNAME = "pixel-cat";

// ------------------------- Touch gestures -------------------------
const int SWIPE_MIN_PX  = 60;    // horizontal move needed for a swipe
const int TAP_MAX_MOVE  = 25;    // more movement than this (and not a swipe) is ignored
const uint32_t RELEASE_MS = 60;  // no touch for this long = finger lifted

// ------------------------- Hardware -------------------------
constexpr int PIN_SCK = 18, PIN_MOSI = 23, PIN_MISO = 19;
constexpr int PIN_DC = 16, PIN_CS = 17, PIN_RST = 4, PIN_TCS = 21;
constexpr int PIN_BL = 25;   // backlight: display LED pin (move the wire from 3V3 to here for brightness control)

// ------------------------- Screen layout -------------------------
constexpr int BAR_H = 40;                  // icon bars on the game page (top + bottom)
constexpr int ROOM_Y = 40, ROOM_W = 320, ROOM_H = 160;   // game room between the bars
constexpr int FLOOR_Y = 140;               // where the cat's feet stand (room coordinates)
constexpr int WALL_BOTTOM = 114;           // wall ends here, wood floor below

// ------------------------- Mini games (Game icon) -------------------------
const uint32_t MINIGAME_MS       = 30UL * 1000;   // catch fish + whack-a-mouse last 30 s
const int      FISH_WIN          = 12;            // catch 12 fish to win
const int      MOUSE_WIN         = 10;            // bonk 10 mice to win
const uint32_t PET_TIME_MS       = 20UL * 1000;   // pet the cat: time to fill the purr meter
const float    PET_GOAL_PX       = 1200;          // finger travel on the cat that fills the meter
const uint32_t MINIGAME_FRAME_MS = 33;            // ~30 fps while playing (the room normally draws every 100 ms)
