// =====================================================================
//  pet.h - the pet: rules (Tamagotchi-style), actions, save/load, looks
// =====================================================================
#pragma once
#include "../core/game_types.h"

extern Pet  pet;
extern bool dirty;              // something changed that is not saved yet

// Rules
void newEgg(bool keepGeneration);
void simStep(uint32_t dt, bool tValid, int hour);   // advance dt seconds
void catchUpOffline();                              // time passed while powered off (max 24 h)

// Player actions
bool      canInteract();
ActResult actMeal();
ActResult actSnack();
ActResult actMedicine();
ActResult actClean();
ActResult actScold();
void      actLight();
void      applyGameResult(bool won);   // fish / mouse game: win = happy +1, weight -1
void      actPetting();                // pet the cat: happy +1 (no weight change)

// What the cat wants (most urgent first, max 8). Used for the thought bubbles.
int petNeeds(Need* out);

// Save / load (Preferences namespace "catpet")
void initPetSave();             // open flash storage and load the save (or start a new egg)
void savePet(const char* why);
void resetPet();                // erase the save and start a new egg

// Looks
uint32_t    furColor();
uint32_t    lightFurColor();
const char* catArt();
int         catScale();
