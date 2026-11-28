/***************************************************************
  StatusDisplay

  128x64 SSD1306 OLED on I2C. Non-blocking: no splash pause,
  no halt on failure. If the display isn't found, every draw
  call is a no-op so the rest of the firmware keeps running.
***************************************************************/

#pragma once
#include <Arduino.h>
#include <Adafruit_SSD1306.h>

class StatusDisplay {
  public:
    StatusDisplay();

    // Call after Wire.begin(). Returns false if no display answered.
    bool begin(uint8_t i2cAddr);
    bool isOK() const { return ok; }

    // Re-probe the bus (call about once a second). Re-initializes the display
    // if it starts answering again, e.g. after reseating it. Returns isOK().
    bool check();

    // Main screen: one input per line in volts, 6 decimals (up to 4 lines, Input 1 on top),
    // plus "REC" in the corner while logging
    void showMain(bool adsOK, const float* inputsMv, uint8_t count, bool logging);

    // Centered text, as large as fits the width (capped at maxSize 1-4),
    // e.g. "ON" or "No SD Card"
    void showMessage(const char* text, uint8_t maxSize = 4);

    // Startup screen: two name lines (size 2) and "v<version>" below
    void showSplash(const char* line1, const char* line2, const char* version);

    // Centered status text in FreeSans 9pt (~12 px tall), e.g. "No WiFi"
    void showSmallMessage(const char* text);

  private:
    Adafruit_SSD1306 oled;
    bool ok;
    uint8_t addr;
    static bool probe(uint8_t i2cAddr);
};
