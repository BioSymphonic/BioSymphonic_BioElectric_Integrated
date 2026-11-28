/***************************************************************
  Config: picks the project settings for this build.

  Each PlatformIO environment defines one PROJECT_* flag
  (see platformio.ini). Everything that differs between
  projects lives in include/projects/<project>.h.
***************************************************************/

#pragma once
#include <Adafruit_ADS1X15.h>

#if defined(PROJECT_DATA_LOGGER)
  #include "projects/DataLogger.h"
#elif defined(PROJECT_BACTERIAL_BEATS)
  #include "projects/BacterialBeats.h"
#elif defined(PROJECT_FOUR_SENSORS)
  #include "projects/FourSensors.h"
#else
  #error "No project selected: build with a PlatformIO env (e.g. pio run -e data_logger)"
#endif

static_assert(NUM_INPUTS >= 1 && NUM_INPUTS <= 4, "NUM_INPUTS must be 1-4");
static_assert(USE_WIFI || !USE_OSC_LEDS, "OSC LEDs need WiFi");
