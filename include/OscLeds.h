/***************************************************************
  OscLeds

  NeoPixel behavior + incoming OSC routes, ported from the old
  BacterialBeats PurpleBacteriaSensor (v0.30):

    /<chipID>/led        short full-bright flash of the base color
    /<chipID>/on [int]   steady pulse; optional int picks the base color
                         (0 = off, 1..4 = LED_STATE_1..4, default 1)
    /<chipID>/off        stop and turn the LEDs off

  Uses the same NeoGlow class as the old code.
***************************************************************/

#pragma once
#include <Arduino.h>
#include <OSCMessage.h>
#include "NeoGlow.h"

// Same LED states as the old PurpleBacteriaSensor
enum LedColor : int {
  LED_OFF     = 0,
  LED_STATE_1 = 1,  // deep blue (default)
  LED_STATE_2 = 2,  // dark blue
  LED_STATE_3 = 3,  // bluish-purple
  LED_STATE_4 = 4   // red-ish magenta
};

class OscLeds {
  public:
    void begin(int dataPin, int numPixels, uint16_t chipID);
    void update();                    // call every loop
    void dispatch(OSCMessage& msg);   // route /<chipID>/led, /on, /off
    void setColor(uint8_t r, uint8_t g, uint8_t b);   // direct (e.g. startup red)

    // Route handlers (public so the static OSC callbacks can reach them)
    void steadyOnEnable();
    void steadyOnDisable(bool forceImmediateOff = true);
    void setBaseFromLedColor(LedColor c);
    void flashActivityStart();
    void applyFullBrightBase();

  private:
    NeoGlow* neoGlow = nullptr;
    char ledPattern[32];
    char onPattern[32];
    char offPattern[32];

    bool     steadyOn = false;
    uint8_t  baseR = 0, baseG = 0, baseB = 128;
    uint32_t pulseEpochMs = 0;
    bool     activityFlashActive = false;
    MSTimer  activityTimer;

    void applyScaledColor(uint8_t r, uint8_t g, uint8_t b, uint8_t brightness);
};
