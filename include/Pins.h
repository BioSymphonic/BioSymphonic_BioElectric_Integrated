/***************************************************************
  Pin map: BioElectric Sensor board v0.4 (KiCad: ../BioSymphonic_BioElectric_Node)
  Seeed XIAO ESP32C3. SD pins tested with an Adafruit microSD BFF (#5683);
  board v0.4 has no SD slot

  XIAO pin  GPIO  Board net / use
  --------  ----  ---------------------------------------------
  D0        2     unused (C3 boot-strap pin)
  D1        3     SW1 button: switches 3V3, 10K pulldown (R3)
                  -> reads HIGH when pressed
  D2        4     NeoPixel data (J6 pin 1; pin 2 GND, pin 3 5V)
  D3        5     LED D1 via 1K (R1), active HIGH (power LED)
  D4        6     I2C SDA: ADS1115 (0x48) + SSD1306 OLED (0x3C)
  D5        7     I2C SCL
  D6        21    SD CS   (BFF TX pad)
  D7        20    unused
  D8        8     SD SCK  (BFF SCK)
  D9        9     SD MISO (BFF MI)
  D10       10    SD MOSI (BFF MO)

  ADS1115 inputs (board silkscreen -> jack -> ADC -> shunt):
    Input 1 = J1 = A0 (R5)    Input 2 = J5 = A1 (R6)
    Input 3 = J4 = A2 (R7)    Input 4 = J3 = A3 (R8)
    Shunts R5-R8: 1M fitted now (10M for plants / mycelium)

  C3 boot-strap pins: GPIO2 (D0), GPIO8 (D8), GPIO9 (D9).
  BFF pull-ups keep D8/D9 high, so normal boot is unaffected.
***************************************************************/

#pragma once
#include <Arduino.h>

// Button, LEDs
#define PIN_BUTTON     D1    // GPIO3, active HIGH
#define PIN_NEOPIXEL   D2    // GPIO4
#define PIN_POWER_LED  D3    // GPIO5, active HIGH

// I2C bus (ADS1115 + OLED)
#define PIN_I2C_SDA    D4    // GPIO6
#define PIN_I2C_SCL    D5    // GPIO7
#define ADS1115_ADDR   0x48  // ADDR pulled to GND on the module
#define OLED_ADDR      0x3C

// SD card (microSD BFF)
#define PIN_SD_CS      D6    // GPIO21 (XIAO TX pad)
#define PIN_SD_SCK     D8    // GPIO8
#define PIN_SD_MISO    D9    // GPIO9
#define PIN_SD_MOSI    D10   // GPIO10
