// =====================================================================
//  pet.cpp - game rules, actions, save/load
// =====================================================================
#include <Arduino.h>
#include <Preferences.h>
#include "../core/config.h"
#include "pet.h"
#include "../art/art.h"
#include "../core/util.h"
#include "../net/settings_store.h"
#include "../ui/display.h"

Pet  pet;
bool dirty = false;
static Preferences prefs;

static uint8_t minWeight() {
  switch (pet.stage) { case BABY: return 5; case CHILD: return 10; case TEEN: return 20; default: return 30; }
}

void newEgg(bool keepGeneration) {
  uint16_t gen = keepGeneration ? pet.generation + 1 : 1;
  memset(&pet, 0, sizeof(pet));
  pet.magic = PET_MAGIC; pet.version = PET_VERSION;
  pet.generation = gen;
  pet.stage = EGG; pet.lightsOn = 1;
  dirty = true;
}

static void getSick() {
  if (pet.sick) return;
  pet.sick = 1;
  pet.medNeeded = 1 + random(3);   // needs 1-3 doses
  pet.sickAcc = 0;
  dirty = true;
}

static void schedulePoop() {
  if (pet.poopTimer == 0) pet.poopTimer = POOP_DELAY_SEC - 900 + random(1801);
}

static void decideAdultType() {
  if (pet.careMistakes <= 2 && pet.discipline >= 75)      pet.adultType = AD_GOOD;
  else if (pet.careMistakes >= 6 || pet.discipline <= 25) pet.adultType = AD_NAUGHTY;
  else                                                     pet.adultType = AD_NORMAL;
}

static void checkGrowth() {
  uint8_t before = pet.stage;
  if (pet.stage == BABY  && pet.ageSec >= BABY_END_SEC)  pet.stage = CHILD;
  else if (pet.stage == CHILD && pet.ageSec >= CHILD_END_SEC) pet.stage = TEEN;
  else if (pet.stage == TEEN  && pet.ageSec >= TEEN_END_SEC) { decideAdultType(); pet.stage = ADULT; }
  else if (pet.stage == ADULT && pet.ageSec >= DEPART_AGE_DAYS * 86400UL && !pet.sick) pet.stage = GONE;
  if (pet.stage != before) {
    if (pet.weight < minWeight()) pet.weight = minWeight();
    Serial.printf("[grow] stage %u -> %u\n", before, pet.stage);
    dirty = true;
  }
}

static void updateCall(uint32_t dt) {
  if (pet.callCooldown > dt) pet.callCooldown -= dt; else pet.callCooldown = 0;

  // What does the cat need right now?
  uint8_t need = CALL_NONE;
  if (pet.asleep && pet.lightsOn)            need = CALL_LIGHTS;
  else if (!pet.asleep && pet.hunger == 0)   need = CALL_HUNGER;
  else if (!pet.asleep && pet.happy == 0)    need = CALL_HAPPY;

  if (pet.callReason == CALL_NONE) {
    if (need != CALL_NONE && pet.callCooldown == 0) { pet.callReason = need; pet.callAcc = 0; dirty = true; }
    return;
  }
  // A call is active: has it been solved?
  bool solved = false;
  switch (pet.callReason) {
    case CALL_HUNGER: solved = pet.hunger > 0 || pet.asleep; break;
    case CALL_HAPPY:  solved = pet.happy > 0 || pet.asleep;  break;
    case CALL_LIGHTS: solved = !pet.lightsOn || !pet.asleep; break;
    case CALL_FAKE:   solved = false; break;                 // only scolding solves it
  }
  if (solved) { pet.callReason = CALL_NONE; pet.callAcc = 0; dirty = true; return; }
  pet.callAcc += dt;
  if (pet.callAcc >= CALL_TIMEOUT_SEC) {
    if (pet.callReason != CALL_FAKE) {
      pet.careMistakes++;
      Serial.printf("[care] mistake! total = %u\n", pet.careMistakes);
    }
    pet.callCooldown = (pet.callReason == CALL_FAKE) ? 0 : CALL_REPEAT_SEC;
    pet.callReason = CALL_NONE; pet.callAcc = 0; dirty = true;
  }
}

// Advance the simulation by dt seconds (every second, or 60 s chunks during offline catch-up)
void simStep(uint32_t dt, bool tValid, int hour) {
  if (pet.stage == DEAD || pet.stage == GONE) return;

  if (pet.stage == EGG) {
    pet.ageSec += dt;
    if (pet.ageSec >= EGG_SEC) {           // hatch!
      pet.stage = BABY; pet.ageSec = 0;
      pet.hunger = 0; pet.happy = 0; pet.weight = 5;
      Serial.println("[grow] hatched!");
      dirty = true;
    }
    return;
  }
  pet.ageSec += dt;

  // Sleep / wake by real clock time (needs time from WiFi)
  bool sleepTime = tValid && isSleepHour(hour);
  if (sleepTime && !pet.asleep) { pet.asleep = 1; dirty = true; }
  if (!sleepTime && pet.asleep) { pet.asleep = 0; pet.lightsOn = 1; dirty = true; }

  if (!pet.asleep) {
    pet.hungerAcc += dt;
    while (pet.hungerAcc >= HEART_DROP_SEC) { pet.hungerAcc -= HEART_DROP_SEC; if (pet.hunger) { pet.hunger--; dirty = true; } }
    pet.happyAcc += dt;
    while (pet.happyAcc >= HEART_DROP_SEC) { pet.happyAcc -= HEART_DROP_SEC; if (pet.happy) { pet.happy--; dirty = true; } }

    if (pet.poopTimer) {
      if (pet.poopTimer <= dt) { pet.poopTimer = 0; if (pet.poops < MAX_POOP) pet.poops++; dirty = true; }
      else pet.poopTimer -= dt;
    }
    // Fake calls (discipline test): child and teen only, 25% chance per hour
    pet.fakeCallAcc += dt;
    while (pet.fakeCallAcc >= 3600) {
      pet.fakeCallAcc -= 3600;
      if ((pet.stage == CHILD || pet.stage == TEEN) && pet.callReason == CALL_NONE &&
          pet.hunger > 0 && pet.happy > 0 && !pet.sick && random(100) < 25) {
        pet.callReason = CALL_FAKE; pet.callAcc = 0; dirty = true;
      }
    }
  }

  if (pet.poops) { pet.poopAge += dt; if (pet.poopAge >= POOP_SICK_SEC) getSick(); }
  else pet.poopAge = 0;

  pet.snackDecayAcc += dt;
  while (pet.snackDecayAcc >= 3600) { pet.snackDecayAcc -= 3600; if (pet.snackLoad) pet.snackLoad--; }

  if (pet.hunger == 0 && !pet.asleep) pet.starveAcc += dt; else pet.starveAcc = 0;
  if (pet.sick && !pet.asleep) pet.sickAcc += dt;   // sickness timer pauses while asleep (medicine is blocked then)
  else if (!pet.sick) pet.sickAcc = 0;
  if (pet.sickAcc >= SICK_DEATH_SEC || pet.starveAcc >= STARVE_DEATH_SEC) {
    pet.stage = DEAD; pet.callReason = CALL_NONE;
    Serial.println("[life] the cat died");
    dirty = true;
    return;
  }

  updateCall(dt);
  checkGrowth();
}

// ------------------------- Player actions -------------------------
bool canInteract() { return pet.stage >= BABY && pet.stage <= ADULT && !pet.asleep; }

ActResult actMeal() {
  if (!canInteract()) return ACT_BLOCKED;
  if (pet.sick || pet.hunger >= 4) return ACT_REFUSE;
  pet.hunger++; if (pet.weight < 99) pet.weight++;
  schedulePoop(); dirty = true; return ACT_OK;
}
ActResult actSnack() {
  if (!canInteract()) return ACT_BLOCKED;
  if (pet.sick) return ACT_REFUSE;
  if (pet.happy < 4) pet.happy++;
  pet.weight = min(99, pet.weight + 2);
  pet.snackLoad++;
  if (pet.snackLoad >= SNACK_SICK_LOAD) getSick();
  schedulePoop(); dirty = true; return ACT_OK;
}
ActResult actMedicine() {
  if (!canInteract()) return ACT_BLOCKED;
  if (!pet.sick) return ACT_NOT_NEEDED;
  if (pet.medNeeded) pet.medNeeded--;
  if (pet.medNeeded == 0) { pet.sick = 0; pet.sickAcc = 0; pet.snackLoad = 0; }
  dirty = true; return ACT_OK;
}
ActResult actClean() {
  if (pet.stage < BABY || pet.stage > ADULT) return ACT_BLOCKED;
  if (pet.poops == 0) return ACT_NOT_NEEDED;
  pet.poops = 0; pet.poopAge = 0; dirty = true; return ACT_OK;
}
ActResult actScold() {
  if (!canInteract()) return ACT_BLOCKED;
  if (pet.callReason == CALL_FAKE) {
    pet.discipline = min(100, pet.discipline + 25);
    pet.callReason = CALL_NONE; pet.callAcc = 0;
  } else if (pet.happy) {
    pet.happy--;                     // scolded for no reason = sad
  }
  dirty = true; return ACT_OK;
}
void actLight() {
  if (pet.stage == DEAD || pet.stage == GONE) return;
  pet.lightsOn = !pet.lightsOn; dirty = true;
}
void applyGameResult(bool won) {
  if (won) {
    if (pet.happy < 4) pet.happy++;
    if (pet.weight > minWeight()) pet.weight--;
  }
  dirty = true;
}
void actPetting() {
  if (pet.happy < 4) pet.happy++;
  dirty = true;
}

// ------------------------- Save / load -------------------------
void savePet(const char* why) {
  pet.lastEpoch = timeValid() ? (uint32_t)time(nullptr) : 0;
  size_t n = prefs.putBytes("pet", &pet, sizeof(pet));
  dirty = false;
  Serial.printf("[save] %s (%u bytes)\n", why, (unsigned)n);
}

static bool loadPet() {
  if (prefs.getBytesLength("pet") != sizeof(Pet)) return false;
  Pet tmp;
  if (prefs.getBytes("pet", &tmp, sizeof(tmp)) != sizeof(tmp)) return false;
  if (tmp.magic != PET_MAGIC || tmp.version != PET_VERSION) return false;
  pet = tmp;
  return true;
}

void initPetSave() {
  prefs.begin("catpet", false);
  if (loadPet()) Serial.printf("[save] loaded: stage %u, gen %u\n", pet.stage, pet.generation);
  else { Serial.println("[save] no save, new egg"); newEgg(false); }
}

void resetPet() {
  prefs.clear(); newEgg(false); savePet("reset");
}

// Count the time that passed while powered off (capped at 24 h)
void catchUpOffline() {
  if (!timeValid() || pet.lastEpoch == 0) return;
  uint32_t now = (uint32_t)time(nullptr);
  if (now <= pet.lastEpoch) return;
  uint32_t gap = min(now - pet.lastEpoch, OFFLINE_CAP_SEC);
  Serial.printf("[time] offline for %lu s, catching up...\n", (unsigned long)gap);
  lcd.setTextColor(TFT_WHITE, TFT_BLACK); lcd.setTextDatum(middle_center);
  lcd.drawString("Catching up...", 160, 120);
  for (uint32_t t = 0; t < gap; t += 60) {
    uint32_t step = min((uint32_t)60, gap - t);
    simStep(step, true, hourOf((time_t)(now - gap + t)));
  }
}

// ---------- what does the cat want to say? ----------
// Fills out[] (max 8) with everything that is wrong right now, most urgent first.
int petNeeds(Need* out) {
  int n = 0;
  if (pet.stage < BABY || pet.stage > ADULT) return 0;
  if (pet.asleep) {
    if (pet.lightsOn) out[n++] = { ART_I_LIGHT, true };      // "turn the light off, please"
    return n;
  }
  if (pet.sick)                     out[n++] = { ART_I_SKULL, true };
  if (pet.hunger == 0)              out[n++] = { ART_I_FEED, true };     // starving
  else if (pet.hunger == 1)         out[n++] = { ART_I_FEED, false };    // getting hungry
  if (pet.happy == 0)               out[n++] = { ART_I_SAD, true };
  else if (pet.happy == 1)          out[n++] = { ART_I_SAD, false };
  if (pet.poops)                    out[n++] = { ART_I_POOP, pet.poops >= 2 };
  if (pet.callReason == CALL_FAKE)  out[n++] = { ART_I_EXCL, true };     // just wants attention
  return n;
}

// Fur colors by age / adult type (palette lesson: change 2 slots, the whole cat changes)
uint32_t furColor() {
  if (pet.stage == BABY) return 0xF7C48E;
  if (pet.stage == ADULT && pet.adultType == AD_NORMAL)  return 0x9AA0AA;
  if (pet.stage == ADULT && pet.adultType == AD_NAUGHTY) return 0x4A4A55;
  return 0xF2A65A;
}
uint32_t lightFurColor() {
  if (pet.stage == BABY) return 0xFFF0DC;
  if (pet.stage == ADULT && pet.adultType == AD_NORMAL)  return 0xDDE0E6;
  if (pet.stage == ADULT && pet.adultType == AD_NAUGHTY) return 0xB8B8C0;
  return 0xFFE0B2;
}

const char* catArt() {
  switch (pet.stage) {
    case BABY:  return ART_BABY;
    case CHILD: return ART_CHILD;
    case TEEN:  return ART_TEEN;
    case ADULT: return pet.adultType == AD_GOOD ? ART_ADULT_GOOD : pet.adultType == AD_NORMAL ? ART_ADULT_NORMAL : ART_ADULT_NAUGHTY;
    case DEAD:  return ART_GHOST;
    default:    return ART_EGG;
  }
}
int catScale() {
  switch (pet.stage) { case BABY: return 5; case CHILD: return 6; case TEEN: return 7; default: return 8; }
}
