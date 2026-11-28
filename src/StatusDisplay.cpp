#include "StatusDisplay.h"
#include <Wire.h>
#include <Fonts/FreeSans9pt7b.h>

static const uint8_t SCREEN_W = 128;
static const uint8_t SCREEN_H = 64;

// -1 = no reset pin (the board doesn't wire one).
// Library default clocks (400 kHz during a frame, 100 kHz after), the same
// as the standalone OLED test that updated correctly.
StatusDisplay::StatusDisplay()
  : oled(SCREEN_W, SCREEN_H, &Wire, -1), ok(false), addr(0x3C) {}

bool StatusDisplay::probe(uint8_t i2cAddr) {
  Wire.beginTransmission(i2cAddr);
  return Wire.endTransmission() == 0;
}

bool StatusDisplay::begin(uint8_t i2cAddr) {
  addr = i2cAddr;
  // The library's begin() only allocates the buffer; it never checks that the
  // display answers, so probe the address first.
  // periphBegin = false: we already called Wire.begin() with our pins
  ok = probe(i2cAddr) && oled.begin(SSD1306_SWITCHCAPVCC, i2cAddr, true, false);
  if (ok) {
    oled.clearDisplay();
    oled.setTextColor(SSD1306_WHITE);
    oled.display();
  }
  return ok;
}

bool StatusDisplay::check() {
  if (probe(addr)) {
    if (!ok) begin(addr);      // display (re)appeared: re-initialize it
  } else {
    ok = false;
  }
  return ok;
}

void StatusDisplay::showSplash(const char* line1, const char* line2, const char* version) {
  if (!ok) return;
  // 3 lines, size 2, left-aligned like the main screen
  oled.clearDisplay();
  oled.setTextSize(2);
  oled.setCursor(0, 0);
  oled.print(line1);
  oled.setCursor(0, 16);
  oled.print(line2);
  oled.setCursor(0, 32);
  oled.print("v");
  oled.print(version);
  oled.display();
}

void StatusDisplay::showMain(bool adsOK, const float* inputsMv, uint8_t count, bool logging) {
  if (!ok) return;
  char line[16];

  oled.clearDisplay();

  if (logging) {
    oled.setTextSize(1);
    oled.setCursor(SCREEN_W - 3 * 6, 0);
    oled.print("REC");
  }

  oled.setTextSize(2);                    // 16 px rows: 4 lines fill the 64 px screen
  if (adsOK && count == 1) {
    // Single input: same layout as the old BacterialBeats display ("Volts:\n%.6f")
    oled.setCursor(0, 0);
    oled.print("Volts:");
    snprintf(line, sizeof(line), "%.6f", inputsMv[0] / 1000.0f);
    oled.setCursor(0, 16);
    oled.print(line);
  } else if (!adsOK) {
    oled.setCursor(0, 24);
    oled.print("Bad ADC");
  } else {
    // Volts with 6 decimals, like the old BacterialBeats display ("-0.011817" = 108 px)
    for (uint8_t i = 0; i < count && i < 4; i++) {
      snprintf(line, sizeof(line), "%.6f", inputsMv[i] / 1000.0f);
      oled.setCursor(0, i * 16);
      oled.print(line);
    }
  }

  oled.display();
}

void StatusDisplay::showMessage(const char* text, uint8_t maxSize) {
  if (!ok) return;
  // Largest text size up to maxSize (4 = 24 x 32 px per char) that fits the width
  uint8_t len  = strlen(text);
  uint8_t size = constrain(maxSize, 1, 4);
  while (size > 1 && len * 6 * size > SCREEN_W) size--;
  int16_t w = len * 6 * size;
  int16_t h = 8 * size;

  oled.clearDisplay();
  oled.setTextSize(size);
  oled.setCursor((SCREEN_W - w) / 2, (SCREEN_H - h) / 2);
  oled.print(text);
  oled.display();
}

void StatusDisplay::showSmallMessage(const char* text) {
  if (!ok) return;
  int16_t x1, y1;
  uint16_t w, h;

  oled.clearDisplay();
  oled.setFont(&FreeSans9pt7b);
  oled.setTextSize(1);
  oled.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
  // FreeFonts draw from the baseline, so offset by the bounds' top (y1 < 0)
  oled.setCursor((SCREEN_W - w) / 2 - x1, (SCREEN_H - h) / 2 - y1);
  oled.print(text);
  oled.setFont();          // back to the built-in font for everything else
  oled.display();
}
