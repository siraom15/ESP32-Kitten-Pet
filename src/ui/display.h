// =====================================================================
//  display.h - the screen: LovyanGFX setup, sprites, palettes, pixel-art drawing
// =====================================================================
#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "../core/config.h"

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789  _panel;
  lgfx::Bus_SPI       _bus;
  lgfx::Touch_XPT2046 _touch;
  lgfx::Light_PWM     _light;
 public:
  LGFX() {
    { auto cfg = _bus.config();
      cfg.spi_host = SPI3_HOST;  cfg.spi_mode = 0;
      cfg.freq_write = SPI_WRITE_HZ; cfg.freq_read = 16000000;
      cfg.spi_3wire = false;     cfg.use_lock = true;
      cfg.dma_channel = SPI_DMA_CH_AUTO;
      cfg.pin_sclk = PIN_SCK; cfg.pin_mosi = PIN_MOSI; cfg.pin_miso = PIN_MISO; cfg.pin_dc = PIN_DC;
      _bus.config(cfg); _panel.setBus(&_bus); }
    { auto cfg = _panel.config();
      cfg.pin_cs = PIN_CS; cfg.pin_rst = PIN_RST; cfg.pin_busy = -1;
      cfg.panel_width = 240; cfg.panel_height = 320;
      cfg.offset_x = 0; cfg.offset_y = 0; cfg.offset_rotation = 0;   // display: do not change
      cfg.dummy_read_pixel = 8; cfg.dummy_read_bits = 1;
      cfg.readable = false; cfg.invert = false; cfg.rgb_order = false;
      cfg.dlen_16bit = false; cfg.bus_shared = true;
      _panel.config(cfg); }
    { auto cfg = _touch.config();
      cfg.spi_host = SPI3_HOST; cfg.freq = 1000000;
      cfg.pin_sclk = PIN_SCK; cfg.pin_mosi = PIN_MOSI; cfg.pin_miso = PIN_MISO;
      cfg.pin_cs = PIN_TCS; cfg.pin_int = -1; cfg.bus_shared = true;
      cfg.offset_rotation = 0;                                       // touch: 0 because we use calibration
      _touch.config(cfg); _panel.setTouch(&_touch); }
#if USE_BACKLIGHT_PWM
    { auto cfg = _light.config();                                     // backlight PWM (brightness)
      cfg.pin_bl = PIN_BL; cfg.invert = false; cfg.freq = 44100; cfg.pwm_channel = 7;
      _light.config(cfg); _panel.setLight(&_light); }
#endif
    setPanel(&_panel);
  }
};

extern LGFX lcd;
extern LGFX_Sprite room;     // game room 320x160, 4-bit palette (16 colors), 25.6 KB
extern LGFX_Sprite widget;   // widget + settings pages 320x240, 4-bit palette, 38.4 KB

// Palettes (see display.cpp for the colors)
extern uint32_t PAL_RGB[16];          // game palette, index = character in art.h
extern uint16_t PAL565[16];           // the same colors as RGB565 (icon bars drawn straight to the LCD)
extern uint32_t WIDGET_DAY[16];
extern uint32_t WIDGET_NIGHT[16];
extern const uint8_t GAME_TO_WIDGET[16];

void initDisplay();     // panel + rotation + touch calibration
void initSprites();     // RGB565 palette, both sprites (halts with a message if memory is short)

// Pixel art ('.' = transparent, hex digit = palette index)
int  hexVal(char c);
void artToSprite(LGFX_Sprite& spr, const char* art, int w, int h, int x, int y, int s,
                 bool flip = false, int from = -1, int to = -1, const uint8_t* remap = nullptr);
void artToLcd(const char* art, int w, int h, int x, int y, int s, int from = -1, int to = -1);
void artCols(LGFX_Sprite& spr, const char* art, int w, int h, int x, int y, int s, int c0, int c1);
void drawBubble(LGFX_Sprite& spr, int x, int y, const char* icon, bool alert, bool tailLeft,
                int white, int ink, int red, const uint8_t* remap = nullptr);
