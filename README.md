# Pixel Cat

A Tamagotchi-style virtual pet (an original pixel-art cat) plus a desk clock /
weather widget, running on an ESP32 with a 2.8" touchscreen.

![Pixel Cat screens: widget, game, catch-fish mini game, settings](docs/images/hero.png)

- **Page 1 – Widget:** date, time (NTP), current weather (Open-Meteo), mini cat
  showing the pet's mood. Day and night themes. This is the boot screen.
- **Page 2 – Game:** raise the cat from an egg. Hunger, happiness, discipline,
  weight, age, poop, sickness, sleep, 3 adult forms, death / old age (leaves a
  new egg). Mini games: catch fish, pet the cat, whack-a-mouse.
- **Page 3 – Settings:** WiFi (scan + on-screen keyboard), brightness, auto dim,
  pet bedtime, 12/24 h clock, weather city, reset pet, device info.

Swipe left / right to change page. The pet is saved to flash (NVS), so it
survives power loss and catches up on the time it was off (up to 24 h).

## Screenshots

Rendered by a desktop simulator of the firmware (2× scale), not photos of the device.

| | |
|---|---|
| ![Widget, day](docs/images/widget-day.png) | ![Widget, night](docs/images/widget-night.png) |
| Widget page (day) | Widget page (night) |
| ![Game page](docs/images/game.png) | ![Feeding](docs/images/feeding.png) |
| Game page – thought bubble shows what the cat needs | Feeding – the cat walks to the bowl |
| ![Status](docs/images/status.png) | ![Sleeping](docs/images/sleep.png) |
| Status pages | Asleep with the lights off |
| ![Mini game menu](docs/images/minigame-menu.png) | ![Catch fish](docs/images/minigame-fish.png) |
| Mini game menu | Catch fish (avoid the bones) |
| ![Pet the cat](docs/images/minigame-pet.png) | ![Whack-a-mouse](docs/images/minigame-mouse.png) |
| Pet the cat (fill the purr meter) | Whack-a-mouse |
| ![Settings](docs/images/settings.png) | ![WiFi keyboard](docs/images/wifi-keyboard.png) |
| Settings page | On-screen keyboard for the WiFi password |
| ![Upload over WiFi](docs/images/ota-progress.png) | |
| Upload over WiFi in progress | |

## Hardware

| Part | Used here |
|---|---|
| Board | LOLIN32 (ESP32, no PSRAM) |
| Display | 2.8" 320×240 ST7789, SPI |
| Touch | XPT2046 (on the same SPI bus) |

Wiring (ESP32 GPIO):

| Signal | GPIO |
|---|---|
| SCK | 18 |
| MOSI | 23 |
| MISO | 19 |
| LCD DC | 16 |
| LCD CS | 17 |
| LCD RST | 4 |
| Touch CS | 21 |
| Backlight (LED) | 25, or 3V3 (see `USE_BACKLIGHT_PWM`) |

## Software

- Arduino IDE 2 with the **esp32** board package (tested with 3.3.12)
- Libraries (Library Manager): **LovyanGFX**, **ArduinoJson** (v7)
- `ArduinoOTA`, `WiFi`, `Preferences` come with the esp32 package

## Setup

1. Create `secrets.h` in this folder (it is in `.gitignore` – never commit it):

   ```cpp
   #pragma once
   #define WIFI_SSID     "your-wifi-name"
   #define WIFI_PASS     "your-wifi-password"
   #define OTA_PASSWORD  "choose-a-password"   // optional, enables upload over WiFi
   ```

   WiFi can also be set later from the Settings page.
2. Open `pet-game.ino`, select the board and port, then Upload.
   This board needs a jumper from GPIO0 to GND while uploading over USB.
3. Check the size line after compiling. Upload over WiFi needs a partition
   scheme with two app slots (`Maximum is 1310720 bytes` = default 4 MB scheme
   with OTA). A "Huge APP" scheme has no room for OTA.

## Upload over WiFi (OTA)

Needs `OTA_PASSWORD` in `secrets.h` and one normal USB upload first.
After that, no cable or jumper is needed:

1. Board and PC on the same WiFi. The Serial log shows
   `[ota] ready: pixel-cat (<ip>), port 3232`.
2. Tools → Port → **pixel-cat at &lt;ip&gt;** (network port).
3. Upload, then enter the OTA password when the IDE asks.

The game is saved before flashing and the screen shows a progress bar.
A wrong password does nothing; a failed upload restarts into the old program.
Serial Monitor does not work over a network port. Windows Firewall may ask
to allow the upload tool.

## Build options

Options live in `src/core/config.h`.

| Option | Meaning |
|---|---|
| `FW_VERSION` | Version text shown in Settings → Info and the boot log |
| `USE_BACKLIGHT_PWM` | `0` = backlight pin held HIGH (no dimming, Display tile hidden); `1` = PWM dimming on GPIO25 |
| `SPI_WRITE_HZ` | Display SPI clock |
| `TIME_SCALE` | Speeds up game time for testing (`1` = real time) |
| `OTA_HOSTNAME` | Network name for upload over WiFi (`pixel-cat`) |
| Mini game constants | Game length, win scores, frame rate |

All tunable numbers live in `src/core/config.h`.

## Files

```
pet-game/
├── pet-game.ino          setup() and loop() only
├── secrets.h             your WiFi / OTA passwords (not in git)
├── README.md
├── LICENSE
├── docs/images/          screenshots for this README
└── src/
    ├── core/   config.h, game_types.h, util.*
    ├── pet/    pet.*, minigames.*
    ├── ui/     display.*, game_ui.*, widget.*, settings_ui.*, input.*, backlight.*
    ├── net/    pet_net.*, weather.*, settings_store.*
    └── art/    art.h, widget_art.h
```

| File | Role |
|---|---|
| `src/core/config.h` | Constants and build options |
| `src/core/game_types.h` | Enums and structs (Pet, Settings, WeatherData, ...) |
| `src/core/util.*` | Elapsed-time helper (`msSince`), clock text, reset reason |
| `src/pet/pet.*` | Pet rules, actions, save / load, offline catch-up |
| `src/pet/minigames.*` | Mini games (Game icon) |
| `src/ui/display.*` | LovyanGFX setup, sprites, palettes, art drawing helpers |
| `src/ui/game_ui.*` | Game page (page 2) |
| `src/ui/widget.*` | Widget page (page 1) |
| `src/ui/settings_ui.*` | Settings page (page 3) |
| `src/ui/input.*` | Touch: taps, swipes, long press, live touch for games |
| `src/ui/backlight.*` | Backlight on / dim / off |
| `src/net/pet_net.*` | WiFi, clock (NTP), upload over WiFi (OTA) |
| `src/net/weather.*` | Open-Meteo fetch (background task on core 0) |
| `src/net/settings_store.*` | Settings in NVS, WiFi credentials, OTA password |
| `src/art/art.h`, `src/art/widget_art.h` | Pixel art (generated) |

Arduino compiles the sketch root and everything under `src/` (other folders
such as `docs/` are ignored). Includes use paths relative to the including
file, e.g. `#include "../core/config.h"`. Arduino IDE tabs show only the files
in the sketch root; open files under `src/` with File > Open or another editor.

## Notes

- **Do not name a sketch file like a core header** (ignoring case), e.g.
  `network.h`, `wifi.h`, `update.h`. On Windows the sketch folder is searched
  first, so it hides the core header and the WiFi library fails to compile.
  That is why the network code is in `pet_net.*`. (Files under `src/` are
  safer, because only the sketch root is searched, but keep the rule anyway.)
- After renaming, moving or deleting a sketch file, the old copy can stay in the IDE
  build cache (`%LOCALAPPDATA%\arduino\sketches\...`) and cause
  "multiple definition" link errors. Delete that cache folder to fix it.
- Timers: always compare elapsed time with `msSince(now, since)`.
- Weather uses HTTPS without certificate checking (public data only).
- The WiFi password saved from the Settings page is stored unencrypted in NVS.
- Code comments are in English.

## Reset the pet

Settings → Pet → Reset pet, or hold the Call icon for 5 s on the game page.

## License

MIT – see [LICENSE](LICENSE). Copyright (c) 2026 siraom15.

Third-party code used by this sketch keeps its own license:
[LovyanGFX](https://github.com/lovyan03/LovyanGFX) (FreeBSD),
[ArduinoJson](https://github.com/bblanchon/ArduinoJson) (MIT),
[arduino-esp32](https://github.com/espressif/arduino-esp32) (LGPL-2.1).
None of their source is copied into this repository.
