/***************************************************************
  Project: Bacterial Beats
    - Input 1 only, shown like the old code ("Volts:" + value)
    - WiFi required, OSC out (/data/<chipID>/v1) + OSC LEDs
    - No SD logging (button does nothing)
***************************************************************/

#pragma once

static constexpr const char* PROJECT_NAME   = "Bacterial Beats";
static constexpr const char* PROJECT_LINE1  = "Bacterial";   // startup screen, 2 lines
static constexpr const char* PROJECT_LINE2  = "Beats";
static constexpr const char* FIRMWARE_VERSION = "0.01";
static constexpr uint8_t     NUM_INPUTS     = 1;
// Same gain as the old BacterialBeats firmware (+/-1.024 V, 0.031 mV/bit)
static constexpr adsGain_t   ADS_GAIN       = GAIN_FOUR;
static constexpr bool        USE_WIFI       = true;    // required: "No WiFi" until connected
static constexpr bool        USE_SD_LOGGING = false;
static constexpr bool        USE_OSC_LEDS   = true;
