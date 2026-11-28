/***************************************************************
  Project: DataLogger (default)
    - Inputs 1-4, one line each on the display
    - No WiFi, no OSC: never tries to connect, just shows values
    - Button starts/stops SD logging
***************************************************************/

#pragma once

static constexpr const char* PROJECT_NAME     = "DataLogger";
static constexpr const char* PROJECT_LINE1    = "Data";      // startup screen, 2 lines
static constexpr const char* PROJECT_LINE2    = "Logger";
static constexpr const char* FIRMWARE_VERSION = "0.01";
static constexpr uint8_t     NUM_INPUTS       = 4;
// +/-0.512 V, 0.016 mV/bit; ADC input ~100 MOhm so the shunts set the load
static constexpr adsGain_t   ADS_GAIN         = GAIN_EIGHT;
static constexpr bool        USE_WIFI         = false;   // also turns off OSC
static constexpr bool        USE_SD_LOGGING   = true;
static constexpr bool        USE_OSC_LEDS     = false;
