/***************************************************************
  BioSymphonic BioElectric Sensor (board v0.4, XIAO ESP32C3)

  One codebase, several projects. Each PlatformIO env picks a project
  (include/Config.h -> include/projects/*.h), which sets the number of
  inputs, ADC gain, SD logging and OSC LEDs.

    data_logger     : Inputs 1-4, SD logging, no WiFi/OSC (default)
    bacterial_beats : Input 1 only, "Volts:" display, WiFi + OSC + LEDs, no SD logging
    four_sensors    : Inputs 1-4, WiFi + OSC + LEDs, SD logging

  At startup the screen shows the project name (2 lines) and firmware
  version for 2 s. Each project has its own version (in its header).

  Common to all projects:
  - SSD1306 OLED shows the inputs in volts (6 decimals)
  - NeoPixels (NeoGlow, 24 px like the old code) light red for 1 s at startup;
    with USE_OSC_LEDS they then follow incoming OSC /<chipID>/led, /on [int], /off
  - Power LED (D3) on at 50%
  - Projects with USE_WIFI: WiFi is required. Until it joins the network in
    include/wifiCredentials.h (git-ignored), the screen shows "No WiFi"
    and nothing else runs. A drop must last 5 s before it falls back to
    "No WiFi" (the signal here is weak and blips are common).
  - OSC, same as the old BacterialBeats code: every 50 ms, multicast to
    239.0.0.1:9090 one float per input, in volts:
      /data/<chipID>/v1 ... /data/<chipID>/v<NUM_INPUTS>
    chipID = hashMacAddress(ESP.getEfuseMac()) from ChipUtils.

  With SD logging (data_logger, four_sensors), the button (D1) starts / stops logging:
      press -> "ON", overwrite /data.csv, then every 50 ms append
               time,input1,...   (time = ms since logging started, mV)
      press again -> "OFF", file closed
      no SD card (or a board without the SD breakout) -> "No SD Card" for 2 s
    The SD card is checked once at boot; insert a card, then reset.

  Everything is timer-driven (MSTimer): no delay() calls. Serial output
  goes through logf(), which never blocks.
***************************************************************/

#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <Adafruit_ADS1X15.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <OSCMessage.h>
#include <OSCBundle.h>
#include <ChipUtils.h>       // hashMacAddress(), shared with the old DataSensor code
#include "MSTimer.h"
#include "Pins.h"
#include "Config.h"          // project settings: NUM_INPUTS, ADS_GAIN, USE_SD_LOGGING, ...
#include "StatusDisplay.h"
#include "OscLeds.h"
#include <esp_system.h>      // esp_reset_reason()

#if __has_include("wifiCredentials.h")
#include "wifiCredentials.h"
#else
#error "Missing include/wifiCredentials.h: copy include/wifiCredentials.example.h and fill it in"
#endif


// ---- Timing (ms) ----
static const unsigned long SAMPLE_INTERVAL_MS  = 50;    // ADC read + log row
static const unsigned long DISPLAY_INTERVAL_MS = 250;   // OLED refresh, ~25 ms per frame on I2C
static const unsigned long STARTUP_PIXEL_MS    = 1000;
static const unsigned long SPLASH_MS           = 2000;  // project name + version at startup
static const unsigned long MESSAGE_MS          = 1000;  // "ON" / "OFF"
static const unsigned long NO_SD_MESSAGE_MS    = 2000;  // "No SD Card"
static const unsigned long DEBOUNCE_MS         = 30;
static const unsigned long ADC_CONVERSION_MS   = 9;     // one conversion at 128 SPS = 7.8 ms
static const unsigned long WIFI_CHECK_MS       = 500;
static const unsigned long WIFI_RETRY_MS       = 30000; // nudge WiFi.reconnect() while not connected
static const unsigned long WIFI_LOST_GRACE_MS  = 5000;  // drop must last this long before "No WiFi"
static const unsigned long OSC_INTERVAL_MS     = 50;    // same as old _oscBroadcastTimer

// ---- OSC (matches old DataSensor) ----
#define NETWORK_MULTICAST_ADDRESS IPAddress(239, 0, 0, 1)
#define NETWORK_RECEIVE_PORT      9090
static const uint32_t      SAMPLES_PER_SECOND  = 1000 / SAMPLE_INTERVAL_MS;  // flush + Serial summary rate

// ---- ADC ----
// Gain and input count come from the project header (include/projects/*.h).
// Notes: at +/-0.512 V and +/-0.256 V the ADS1115's input impedance is
// ~100 MOhm, so the shunts set the load; at wider ranges it's a few MOhm.
// Single-ended inputs can't read below 0 V.
// Inputs are read in turn (board label -> ADC channel), ~9 ms each.
static const uint16_t INPUT_MUX[4] = {
  ADS1X15_REG_CONFIG_MUX_SINGLE_0,   // Input 1 = J1 = A0
  ADS1X15_REG_CONFIG_MUX_SINGLE_1,   // Input 2 = J5 = A1
  ADS1X15_REG_CONFIG_MUX_SINGLE_2,   // Input 3 = J4 = A2
  ADS1X15_REG_CONFIG_MUX_SINGLE_3,   // Input 4 = J3 = A3
};

// ---- Other settings ----
static const char*    LOG_PATH         = "/data.csv";
static const uint32_t SD_SPI_HZ        = 4000000;
static const uint32_t I2C_HZ           = 100000;   // OLED frames switch to 400 kHz themselves
static const uint8_t  PIXEL_BRIGHTNESS = 80;            // 0-255, red channel at startup
static const int      NUM_PIXELS       = 24;            // same as old NeoGlow(15, 24)
static const uint8_t  POWER_LED_LEVEL  = 128;           // 0-255 PWM, 128 = 50% of full on

// ---- Hardware ----
Adafruit_ADS1115  ads;
OscLeds           leds;
StatusDisplay     display;
File              logFile;
WiFiUDP           Udp;

// ---- State ----
bool     adsOK       = false;
bool     sdAvailable = false;   // card mounted at boot
bool     logging     = false;
bool     wifiUp      = false;   // the rest of the firmware only runs while true
uint16_t chipID      = 0;       // hashed MAC, used in OSC addresses
char     oscAddress[NUM_INPUTS][32];   // "/data/<chipID>/v1" ...
float    inputMv[NUM_INPUTS];   // latest reading per input, NAN if unknown
uint8_t  adcInput    = 0;       // input currently being converted
bool     adcBusy     = false;
uint32_t rowCount    = 0;
unsigned long logStartMs = 0;

MSTimer sampleTimer;
MSTimer displayTimer;
MSTimer pixelTimer;
MSTimer messageTimer;
MSTimer debounceTimer;
MSTimer adcTimer;
MSTimer wifiCheckTimer;
MSTimer wifiRetryTimer;
MSTimer wifiLostTimer;
bool    wifiDropping = false;
MSTimer oscTimer;
MSTimer splashTimer;
bool    splashOn = false;

bool        pixelOn        = false;
const char* message        = nullptr;   // non-null while a message is on screen
bool        buttonState    = false;     // debounced
bool        buttonLastRaw  = false;

// ------------------------------------------------------------

// Serial output that never blocks: if the USB buffer can't take the whole
// line (board plugged into a computer with no serial monitor open), the
// line is dropped instead of stalling the loop.
static void logf(const char* fmt, ...) {
  char buf[256];
  va_list ap;
  va_start(ap, fmt);
  int n = vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  if (n <= 0) return;
  if (n >= (int)sizeof(buf)) n = sizeof(buf) - 1;
  if (Serial.availableForWrite() <= n) return;
  Serial.write((const uint8_t*)buf, n);
}

// Advance a periodic timer by one interval so the cadence doesn't drift,
// but if we've fallen more than one interval behind (after a stall),
// restart from now instead of firing a burst of catch-up ticks.
static void advanceTimer(MSTimer& timer, unsigned long interval) {
  timer.startTime += interval;
  if (millis() - timer.startTime > interval) {
    timer.startTime = millis();
  }
}

// ---- Loop timing diagnostics (printed once a second) ----
static unsigned long maxLoopMs = 0, maxAdcMs = 0, maxOscMs = 0, maxDispMs = 0, maxWifiMs = 0, maxSampleMs = 0;

static void drawScreen() {
  // Probe the OLED each frame (cheap); report changes and re-init it if it comes back
  static int8_t lastOled = -1;
  static MSTimer probeTimer;
  static bool probed = false;
  if (!probed || probeTimer.isExpired()) {
    display.check();
    probeTimer.setTimer(1000);
    probed = true;
  }
  bool oledOK = display.isOK();
  if (oledOK != lastOled) {
    logf("OLED: %s at 0x%02X\n", oledOK ? "OK" : "NOT answering", OLED_ADDR);
    lastOled = oledOK;
  }
  if (!oledOK) return;

  // Log which screen is up whenever it changes
  const char* screen;
  if (splashOn) {
    screen = "splash";
    display.showSplash(PROJECT_LINE1, PROJECT_LINE2, FIRMWARE_VERSION);
  } else if (!wifiUp) {
    screen = "No WiFi";
    display.showSmallMessage("No WiFi");
  } else if (message) {
    screen = message;
    display.showMessage(message);
  } else {
    screen = "values";
    display.showMain(adsOK, inputMv, NUM_INPUTS, logging);
  }
  static const char* lastScreen = nullptr;
  if (screen != lastScreen) {
    logf("Screen: %s\n", screen);
    lastScreen = screen;
  }
}

// Startup screen: ends after SPLASH_MS, then the normal screen takes over
static void updateSplash() {
  if (splashOn && splashTimer.isExpired()) {
    splashOn = false;
    drawScreen();
    displayTimer.setTimer(DISPLAY_INTERVAL_MS);
  }
}

static void showMessage(const char* text, unsigned long ms) {
  message = text;
  messageTimer.setTimer(ms);
  drawScreen();
}

static bool startADC() {
  if (!ads.begin(ADS1115_ADDR, &Wire)) {
    logf("ADS1115 not found at 0x48\n");
    return false;
  }
  ads.setGain(ADS_GAIN);
  ads.setDataRate(RATE_ADS1115_128SPS);
  adcBusy  = false;
  adcInput = 0;
  return true;
}

// Round-robin single-shot conversions across the inputs, without blocking:
// start one, come back after ~9 ms, read it, start the next.
static void updateADC() {
  if (!adsOK) {
    return;
  }
  if (!adcBusy) {
    ads.startADCReading(INPUT_MUX[adcInput], /*continuous=*/false);
    adcBusy = true;
    adcTimer.setTimer(ADC_CONVERSION_MS);
    return;
  }
  if (!adcTimer.isExpired() || !ads.conversionComplete()) {
    return;
  }
  inputMv[adcInput] = ads.computeVolts(ads.getLastConversionResults()) * 1000.0f;
  adcBusy  = false;
  adcInput = (adcInput + 1) % NUM_INPUTS;
}

// Called once at boot. Boards without the SD breakout simply fail here.
static bool mountSD() {
  SPI.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);
  if (!SD.begin(PIN_SD_CS, SPI, SD_SPI_HZ) || SD.cardType() == CARD_NONE) {
    logf("No SD card (or no SD breakout on this board)\n");
    return false;
  }
  logf("SD: %llu MB card mounted\n", SD.cardSize() / (1024ULL * 1024ULL));
  return true;
}

static void startLogging() {
  // FILE_WRITE is "w" on ESP32: truncates any existing data.csv
  logFile = SD.open(LOG_PATH, FILE_WRITE);
  if (!logFile) {
    logf("Could not open /data.csv for writing\n");
    sdAvailable = false;
    showMessage("No SD Card", NO_SD_MESSAGE_MS);
    return;
  }
  logFile.print("time");
  for (uint8_t i = 0; i < NUM_INPUTS; i++) logFile.printf(",input%u", i + 1);
  logFile.println();
  logFile.flush();

  logging    = true;
  rowCount   = 0;
  logStartMs = millis();
  logf("Logging to %s every %lu ms\n", LOG_PATH, SAMPLE_INTERVAL_MS);
  showMessage("ON", MESSAGE_MS);
}

static void closeLog() {
  logFile.flush();
  logFile.close();
  logging = false;
  logf("Logging stopped, %lu rows\n", (unsigned long)rowCount);
}

static void stopLogging() {
  closeLog();
  showMessage("OFF", MESSAGE_MS);
}

// ------------------------------------------------------------

static void updatePixel() {
  if (pixelOn && pixelTimer.isExpired()) {
    leds.setColor(0, 0, 0);
    pixelOn = false;
  }
  if (USE_OSC_LEDS) leds.update();
}

static void onButtonPressed() {
  if (!USE_SD_LOGGING) {
    return;   // no button function in this project yet
  }
  if (!sdAvailable) {
    // Don't restart the message on repeat presses: it shows for
    // exactly 2 s, then the main screen comes back
    if (message == nullptr) {
      showMessage("No SD Card", NO_SD_MESSAGE_MS);
    }
  } else if (logging) {
    stopLogging();
  } else {
    startLogging();
  }
}

static void updateButton() {
  bool raw = digitalRead(PIN_BUTTON) == HIGH;
  if (raw != buttonLastRaw) {
    buttonLastRaw = raw;
    debounceTimer.setTimer(DEBOUNCE_MS);   // restart settle window on every bounce
    return;
  }
  if (raw == buttonState || !debounceTimer.isExpired()) {
    return;
  }
  buttonState = raw;
  if (buttonState) {
    onButtonPressed();
  }
}

static void writeLogRow() {
  unsigned long t = millis() - logStartMs;
  char row[16 + NUM_INPUTS * 12];
  int  len = snprintf(row, sizeof(row), "%lu", t);
  for (uint8_t i = 0; i < NUM_INPUTS; i++) {
    len += snprintf(row + len, sizeof(row) - len, ",%.3f", inputMv[i]);
  }
  len += snprintf(row + len, sizeof(row) - len, "\n");
  if (logFile.write((const uint8_t*)row, len) == 0) {
    logf("SD write failed (card removed?) - logging stopped\n");
    logFile.close();
    logging     = false;
    sdAvailable = false;
    showMessage("No SD Card", NO_SD_MESSAGE_MS);
    return;
  }
  rowCount++;
  if (rowCount % SAMPLES_PER_SECOND == 0) {
    logFile.flush();   // commit to card: safe to pull power up to this row
  }
}

// Same as old DataSensor::setupOSC() (single broadcast)
static void setupOSC() {
  unsigned long t0 = millis();
  Udp.stop();
  Udp.beginMulticast(NETWORK_MULTICAST_ADDRESS, NETWORK_RECEIVE_PORT);
  logf("Starting multicast (took %lu ms)\n", millis() - t0);
}

// Same as old DataSensor::oscLoop(): read one incoming packet, route messages
static bool isBundleFirst(int c)  { return c == '#'; }
static bool isMessageFirst(int c) { return c == '/'; }

static void receiveOSC() {
  int size = Udp.parsePacket();
  if (size <= 0) return;
  static uint8_t buf[2048];
  if (size > (int)sizeof(buf)) {
    logf("OSC too large: %d bytes\n", size);
    while (Udp.available()) Udp.read();
    return;
  }
  int first = Udp.peek();
  Udp.read(buf, size);
  if (isBundleFirst(first)) {
    OSCBundle b; b.fill(buf, size);
    if (!b.hasError()) {
      for (int i = 0; i < b.size(); i++) leds.dispatch(*b.getOSCMessage(i));
    } else {
      logf("OSC bundle parse error\n");
    }
  } else if (isMessageFirst(first)) {
    OSCMessage m; m.fill(buf, size);
    if (!m.hasError()) leds.dispatch(m);
    else logf("OSC message parse error\n");
  }
}

// Same as old DataSensor::sendMulticastFloatMessage()
static void sendMulticastFloatMessage(const char* address, float value) {
  OSCMessage msg(address);
  msg.add(value);
  Udp.beginMulticastPacket();
  msg.send(Udp);
  Udp.endPacket();
  msg.empty();
}

// Every 50 ms: one OSC float (volts) per input
static void updateOSC() {
  if (!oscTimer.isExpired()) {
    return;
  }
  advanceTimer(oscTimer, OSC_INTERVAL_MS);
  if (!adsOK) {
    return;
  }
  for (uint8_t i = 0; i < NUM_INPUTS; i++) {
    if (!isnan(inputMv[i])) {
      sendMulticastFloatMessage(oscAddress[i], inputMv[i] / 1000.0f);
    }
  }
}

static void reportWiFiStatus(wl_status_t status) {
  switch (status) {
    case WL_NO_SSID_AVAIL:
      logf("WiFi: %s not found (router off, 5 GHz only, or antenna not attached?)\n", WIFI_SSID);
      break;
    case WL_CONNECT_FAILED:
      logf("WiFi: %s refused the connection (check password)\n", WIFI_SSID);
      break;
    default:
      logf("WiFi: waiting for %s (status %d)\n", WIFI_SSID, (int)status);
      break;
  }
}

// Gatekeeper: switches between "No WiFi" (waiting) and normal running.
// A drop must last WIFI_LOST_GRACE_MS before we stop; reconnection is
// left to the WiFi stack's auto-reconnect, with a WiFi.reconnect()
// nudge every 30 s (all non-blocking).
static void updateWiFi() {
  if (!wifiCheckTimer.isExpired()) {
    return;
  }
  wifiCheckTimer.setTimer(WIFI_CHECK_MS);
  wl_status_t status = WiFi.status();
  bool connected = (status == WL_CONNECTED);

  if (connected) {
    if (wifiDropping) logf("WiFi: back after a short drop\n");
    wifiDropping = false;
    if (!wifiUp) {
      wifiUp = true;
      logf("WiFi: connected to %s, IP %s, RSSI %d dBm\n",
                    WIFI_SSID, WiFi.localIP().toString().c_str(), WiFi.RSSI());
      setupOSC();
      // Restart timers from now so nothing "catches up" after the wait
      adcBusy = false;
      sampleTimer.setTimer(SAMPLE_INTERVAL_MS);
      displayTimer.setTimer(DISPLAY_INTERVAL_MS);
      oscTimer.setTimer(OSC_INTERVAL_MS);
      drawScreen();
    }
    return;
  }

  if (wifiUp) {
    if (!wifiDropping) {
      wifiDropping = true;
      wifiLostTimer.setTimer(WIFI_LOST_GRACE_MS);
      logf("WiFi: signal lost (status %d), waiting %lu s\n", (int)status, WIFI_LOST_GRACE_MS / 1000);
    } else if (wifiLostTimer.isExpired()) {
      wifiUp = false;
      wifiDropping = false;
      logf("WiFi: lost connection -> No WiFi\n");
      if (logging) closeLog();
      message = nullptr;
      drawScreen();
      wifiRetryTimer.setTimer(WIFI_RETRY_MS);
    }
  } else if (wifiRetryTimer.isExpired()) {
    reportWiFiStatus(status);
    WiFi.reconnect();
    wifiRetryTimer.setTimer(WIFI_RETRY_MS);
  }
}

// Address-only I2C probe: drops to "Bad ADC" if the ADS1115 stops
// answering, and restarts it if it comes back
static void checkADC() {
  Wire.beginTransmission(ADS1115_ADDR);
  bool answering = (Wire.endTransmission() == 0);
  if (adsOK && !answering) {
    adsOK = false;
    for (uint8_t i = 0; i < NUM_INPUTS; i++) inputMv[i] = NAN;
  } else if (!adsOK && answering) {
    adsOK = startADC();
    if (adsOK) logf("ADS1115 back online\n");
  }
}

static void updateSampling() {
  if (!sampleTimer.isExpired()) {
    return;
  }
  advanceTimer(sampleTimer, SAMPLE_INTERVAL_MS);

  if (logging) {
    writeLogRow();
  }

  // Once a second: check the ADC still answers, and print a Serial summary
  static float sum[NUM_INPUTS] = {0};
  static uint32_t tick = 0;
  for (uint8_t i = 0; i < NUM_INPUTS; i++) sum[i] += inputMv[i];
  if (++tick % SAMPLES_PER_SECOND == 0) {
    checkADC();
    if (adsOK) {
      for (uint8_t i = 0; i < NUM_INPUTS; i++) {
        logf("input%u avg=%.3f mV  ", i + 1, sum[i] / SAMPLES_PER_SECOND);
      }
      logf("log=%s rows=%lu\n", logging ? "on" : "off", (unsigned long)rowCount);
      logf("timing max ms: loop=%lu adc=%lu sample=%lu osc=%lu disp=%lu wifi=%lu  rssi=%d oled=%s\n",
                    maxLoopMs, maxAdcMs, maxSampleMs, maxOscMs, maxDispMs, maxWifiMs, USE_WIFI ? WiFi.RSSI() : 0, display.isOK() ? "ok" : "MISSING");
      maxLoopMs = maxAdcMs = maxOscMs = maxDispMs = maxWifiMs = maxSampleMs = 0;
    } else {
      logf("Bad ADC: ADS1115 not answering at 0x48\n");
    }
    for (uint8_t i = 0; i < NUM_INPUTS; i++) sum[i] = 0;
  }
}

static void updateDisplay() {
  if (message && messageTimer.isExpired()) {
    message = nullptr;
    drawScreen();
    displayTimer.setTimer(DISPLAY_INTERVAL_MS);
    return;
  }
  if (displayTimer.isExpired()) {
    advanceTimer(displayTimer, DISPLAY_INTERVAL_MS);
    if (!message) {
      drawScreen();
    }
  }
}

// ------------------------------------------------------------

void setup() {
  Serial.setTxBufferSize(1024);   // room for a full once-a-second status burst
  Serial.begin(115200);
  // NOT 0: in this core (HWCDC, 2.0.17) a 0 timeout underflows a retry counter
  // and a print blocks until a computer reads the port, freezing the loop.
  // logf() below also never writes more than fits, so it never waits at all.
  Serial.setTxTimeoutMs(5);

  pinMode(PIN_POWER_LED, OUTPUT);
  analogWrite(PIN_POWER_LED, POWER_LED_LEVEL);   // PWM-dimmed power LED
  // R3 on the board pulls D1 to GND; the internal pulldown (~45K) backs it
  // up so the pin can't float and fake presses if R3 is missing
  pinMode(PIN_BUTTON, INPUT_PULLDOWN);

  // NeoPixels: set up after chipID is known (below)

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(I2C_HZ);

  logf("\n");
  logf("BioSymphonic BioElectric v%s - %s (%u input%s)\n", FIRMWARE_VERSION,
                PROJECT_NAME, NUM_INPUTS, NUM_INPUTS == 1 ? "" : "s");

  logf("Reset reason: %d (1=power-on, 3=software, 4=panic, 9=brownout, ...)\n",
                (int)esp_reset_reason());
  chipID = hashMacAddress(ESP.getEfuseMac());
  logf("Hashed chip: %hu\n", chipID);

  display.begin(OLED_ADDR);   // drawScreen() reports OK / not answering
  splashOn = true;            // project name + version for SPLASH_MS
  splashTimer.setTimer(SPLASH_MS);

  // NeoPixels red for 1 s; updatePixel() turns them off
  leds.begin(PIN_NEOPIXEL, NUM_PIXELS, chipID);
  leds.setColor(PIXEL_BRIGHTNESS, 0, 0);
  pixelOn = true;
  pixelTimer.setTimer(STARTUP_PIXEL_MS);
  if (USE_OSC_LEDS) logf("OSC in: /%hu/led, /%hu/on [0-4], /%hu/off\n", chipID, chipID, chipID);
  for (uint8_t i = 0; i < NUM_INPUTS; i++) {
    snprintf(oscAddress[i], sizeof(oscAddress[i]), "/data/%hu/v%d", chipID, i + 1);
  }
  if (USE_WIFI) logf("OSC: %s ... %s -> 239.0.0.1:%d every %lu ms\n",
                oscAddress[0], oscAddress[NUM_INPUTS - 1], NETWORK_RECEIVE_PORT, OSC_INTERVAL_MS);
  for (uint8_t i = 0; i < NUM_INPUTS; i++) inputMv[i] = NAN;
  adsOK       = startADC();
  sdAvailable = USE_SD_LOGGING ? mountSD() : false;

  if (USE_WIFI) {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);   // returns immediately; updateWiFi() takes it from here
    logf("WiFi: joining %s\n", WIFI_SSID);
    wifiCheckTimer.setTimer(WIFI_CHECK_MS);
    wifiRetryTimer.setTimer(WIFI_RETRY_MS);
  } else {
    WiFi.mode(WIFI_OFF);
    wifiUp = true;            // no WiFi in this project: run straight away
    logf("WiFi: off in this project (no OSC)\n");
  }

  sampleTimer.setTimer(SAMPLE_INTERVAL_MS);
  displayTimer.setTimer(DISPLAY_INTERVAL_MS);
  debounceTimer.setTimer(DEBOUNCE_MS);
  drawScreen();
}

// Time one call and keep the worst case for this second
#define TIMED(maxVar, call) do { unsigned long _t = millis(); call; \
  unsigned long _d = millis() - _t; if (_d > maxVar) maxVar = _d; } while (0)

void loop() {
  unsigned long loopStart = millis();
  updatePixel();
  updateSplash();
  if (USE_WIFI) TIMED(maxWifiMs, updateWiFi());
  if (!wifiUp) {
    return;   // "No WiFi" is on screen; nothing else runs until we connect
  }
  updateButton();
  TIMED(maxAdcMs, updateADC());
  TIMED(maxSampleMs, updateSampling());
  if (USE_WIFI) TIMED(maxOscMs, updateOSC(); if (USE_OSC_LEDS) receiveOSC());
  TIMED(maxDispMs, updateDisplay());
  unsigned long d = millis() - loopStart;
  if (d > maxLoopMs) maxLoopMs = d;
}
