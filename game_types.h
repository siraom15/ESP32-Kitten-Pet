// Shared types for pet-game.
// Kept in a header so Arduino's auto-generated function prototypes
// (inserted at the top of the .ino) can see these types.
#pragma once
#include <stdint.h>

enum Stage : uint8_t { EGG, BABY, CHILD, TEEN, ADULT, DEAD, GONE };
enum AdultType : uint8_t { AD_GOOD, AD_NORMAL, AD_NAUGHTY };
enum CallReason : uint8_t { CALL_NONE, CALL_HUNGER, CALL_HAPPY, CALL_LIGHTS, CALL_FAKE };

// Result of a player action
enum ActResult { ACT_OK, ACT_REFUSE, ACT_NOT_NEEDED, ACT_BLOCKED };

// Game screen modes
enum Mode { M_MAIN, M_FEED, M_GAMESEL, M_FISH, M_MOUSE, M_PETTING, M_STATUS, M_MSG, M_EAT };

// Temporary message / animation kinds
enum MsgKind { MSG_TEXT, MSG_NO, MSG_MED, MSG_CLEAN, MSG_SCOLD, MSG_HAPPY };

// Feeding sequence: food drops into the bowl -> cat walks over -> eats -> happy/full
enum EatPhase { EAT_DROP, EAT_WALK, EAT_CHEW, EAT_DONE };

// One thing the cat wants to show in its thought bubble
struct Need {
  const char* icon;   // 8x8 icon from art.h
  bool alert;         // true = urgent (red bubble border)
};

// Top-level pages (page 1 = widget, page 2 = game, page 3 = settings)
enum Page { PAGE_GAME, PAGE_WIDGET, PAGE_SETTINGS };

// Screens inside the settings page
enum SetScreen { SS_HOME, SS_WIFI, SS_KEYBOARD, SS_DISPLAY, SS_PET, SS_CLOCK, SS_WEATHER, SS_INFO, SS_RESET };

// What the on-screen keyboard is typing
enum KbTarget { KB_SSID, KB_PASS };

// WiFi connect attempt started from the settings page
enum WifiTry { WT_IDLE, WT_CONNECTING, WT_OK, WT_FAIL };

// A weather city (Settings > Weather)
struct City { const char* name; float lat, lon; };

// User settings, saved in their own NVS namespace ("settings"), separate from the pet save
struct Settings {
  uint32_t magic;          // 'SET1'
  uint8_t  version;
  uint8_t  brightness;     // 10..100 %
  uint8_t  dimIdx;         // auto dim after ... (index into DIM_SEC)
  uint8_t  offIdx;         // auto screen off after ... (index into OFF_SEC)
  uint8_t  nightDim;       // 1 = during the cat's sleep hours, dim after 10 s
  uint8_t  sleepHour;      // cat falls asleep (0..23)
  uint8_t  wakeHour;       // cat wakes up (0..23)
  uint8_t  clock24;        // 1 = 24 h clock, 0 = 12 h
  uint8_t  cityIdx;        // index into CITIES
  char     wifiSsid[33];   // "" = use secrets.h
  char     wifiPass[65];
};

// Weather data shared between the weather task (core 0) and the UI (core 1)
struct WeatherData {
  bool     valid;          // true once at least one fetch succeeded
  float    temp, feels;    // deg C
  int      humidity;       // %
  int      code;           // WMO weather code
  int      rainPct;        // max precipitation probability today, %
  bool     isDay;
  float    tMax, tMin;     // today's max / min, deg C
  char     sunrise[6];     // "HH:MM"
  char     sunset[6];
  uint32_t fetchedAt;      // epoch of the last successful fetch
  uint8_t  city;           // CITIES index this data belongs to
  char     error[28];      // last error text ("" = ok)
};

// The pet, saved to flash (Preferences namespace "catpet", key "pet")
const uint32_t PET_MAGIC = 0x43415431;  // "CAT1"
const uint16_t PET_VERSION = 1;

struct Pet {
  uint32_t magic;
  uint16_t version;
  uint16_t generation;
  uint8_t  stage, adultType;
  uint8_t  hunger, happy;          // 0..4
  uint8_t  discipline;             // 0..100 (steps of 25)
  uint8_t  weight;                 // grams
  uint8_t  poops, careMistakes;
  uint8_t  sick, medNeeded, snackLoad;
  uint8_t  lightsOn, asleep, callReason;
  uint32_t ageSec;                 // seconds since hatching (while an egg: incubation time)
  uint32_t hungerAcc, happyAcc;
  uint32_t callAcc, callCooldown;
  uint32_t poopTimer, poopAge;
  uint32_t sickAcc, starveAcc;
  uint32_t snackDecayAcc, fakeCallAcc;
  uint32_t lastEpoch;              // real time at the last save (0 = unknown)
};
