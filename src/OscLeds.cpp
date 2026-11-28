#include "OscLeds.h"

// Same timing/brightness as old PurpleBacteriaSensor
#define NEOGLOW_ACTIVITY_MS      (250)    // /led flash duration
#define NEOGLOW_PULSE_PERIOD_MS  (2000)   // /on pulse period
#define NEOGLOW_PULSE_MIN        (24)
#define NEOGLOW_PULSE_MAX        (72)

static OscLeds* g_leds = nullptr;

// --- OSC handlers (same logic as old PB_onLed / PB_onOn / PB_onOff) ---
static void onLed(OSCMessage&, int) {
  if (!g_leds) return;
  g_leds->flashActivityStart();
  g_leds->applyFullBrightBase();
}

static void onOn(OSCMessage& m, int) {
  if (!g_leds) return;
  LedColor c = LED_STATE_1;
  if (m.size() >= 1 && m.isInt(0)) {
    int v = m.getInt(0);
    switch (v) {
      case LED_OFF: case LED_STATE_1: case LED_STATE_2: case LED_STATE_3: case LED_STATE_4:
        c = static_cast<LedColor>(v); break;
      default:
        c = LED_STATE_1; break;
    }
  }
  g_leds->setBaseFromLedColor(c);
  g_leds->steadyOnEnable();
}

static void onOff(OSCMessage&, int) {
  if (!g_leds) return;
  g_leds->steadyOnDisable(true);
}

// ------------------------------------------------------------

void OscLeds::begin(int dataPin, int numPixels, uint16_t chipID) {
  g_leds  = this;
  neoGlow = new NeoGlow(dataPin, numPixels);
  neoGlow->setColor(0, 0, 0);          // start OFF
  steadyOn = false;
  setBaseFromLedColor(LED_STATE_1);    // default base color
  activityTimer.setTimer(NEOGLOW_ACTIVITY_MS);

  snprintf(ledPattern, sizeof(ledPattern), "/%hu/led", chipID);
  snprintf(onPattern,  sizeof(onPattern),  "/%hu/on",  chipID);
  snprintf(offPattern, sizeof(offPattern), "/%hu/off", chipID);
}

void OscLeds::dispatch(OSCMessage& msg) {
  msg.route(ledPattern, onLed);
  msg.route(onPattern,  onOn);
  msg.route(offPattern, onOff);
}

void OscLeds::setColor(uint8_t r, uint8_t g, uint8_t b) {
  if (neoGlow) neoGlow->setColor(r, g, b);
}

void OscLeds::update() {
  if (neoGlow) neoGlow->update();

  // /led flash
  if (activityFlashActive) {
    if (activityTimer.isExpired()) {
      activityFlashActive = false;
    } else if (neoGlow) {
      neoGlow->setColor(baseR, baseG, baseB);
    }
  }

  // /on pulse: triangle wave between PULSE_MIN and PULSE_MAX
  if (!activityFlashActive && steadyOn) {
    uint32_t t = (millis() - pulseEpochMs) % NEOGLOW_PULSE_PERIOD_MS;
    float phase = (float)t / (float)NEOGLOW_PULSE_PERIOD_MS;
    float tri = phase < 0.5f ? (phase * 2.0f) : (2.0f - phase * 2.0f);
    uint8_t b = (uint8_t)(NEOGLOW_PULSE_MIN + tri * (NEOGLOW_PULSE_MAX - NEOGLOW_PULSE_MIN));
    applyScaledColor(baseR, baseG, baseB, b);
  }
}

void OscLeds::applyScaledColor(uint8_t r, uint8_t g, uint8_t b, uint8_t brightness) {
  uint16_t R = (r * brightness) / 255;
  uint16_t G = (g * brightness) / 255;
  uint16_t B = (b * brightness) / 255;
  if (neoGlow) neoGlow->setColor(R, G, B);
}

void OscLeds::steadyOnEnable() {
  steadyOn = true;
  pulseEpochMs = millis();
}

void OscLeds::steadyOnDisable(bool forceImmediateOff) {
  steadyOn = false;
  activityFlashActive = false;
  if (forceImmediateOff && neoGlow) {
    neoGlow->setColor(0, 0, 0);
  }
}

void OscLeds::setBaseFromLedColor(LedColor c) {
  switch (c) {
    case LED_STATE_1: baseR = 0;   baseG = 0; baseB = 128; break;   // deep blue
    case LED_STATE_2: baseR = 75;  baseG = 0; baseB = 160; break;   // dark blue
    case LED_STATE_3: baseR = 149; baseG = 0; baseB = 160; break;   // bluish-purple
    case LED_STATE_4: baseR = 128; baseG = 0; baseB = 0;   break;   // red-ish magenta
    case LED_OFF:
    default:          baseR = 0;   baseG = 0; baseB = 0;   break;
  }
}

void OscLeds::flashActivityStart() {
  activityFlashActive = true;
  activityTimer.setTimer(NEOGLOW_ACTIVITY_MS);
}

void OscLeds::applyFullBrightBase() {
  if (neoGlow) neoGlow->setColor(baseR, baseG, baseB);
}
