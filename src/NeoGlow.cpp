/*
  MSTimer Implementation
  
  Written by Scott Kildall  
*/

#include "NeoGlow.h"

#define BRIGHTNESS_TIMER_MS (5)
#define MIN_BRIGHTNESS  (50)
#define MAX_BRIGHTNESS  (255)

NeoGlow::NeoGlow(int dataPin, int numPixels) {
  _dataPin = dataPin;
  _numPixels = numPixels;
  _brightnessTimer.setTimer(BRIGHTNESS_TIMER_MS);
  _brightnessTimer.start();
  //pinMode(_dataPin, OUTPUT);

  // Instatiate the NeoPixel from the ibrary
  strip = new Adafruit_NeoPixel(_numPixels, _dataPin, NEO_GRB + NEO_KHZ800);

  strip->begin();  // initialize the strip
  strip->show();   // make sure it is visible
  strip->clear();  // Initialize all pixels to 'off'
}

void NeoGlow::setColor(int red, int green, int blue) {
  _red = red;
  _green = green;
  _blue = blue;

  // set to all of them
  for( int i = 0; i < _numPixels; i++ ) {
    strip->setPixelColor(i, _red, _green, _blue); 
  }

  strip->setBrightness(_brightness);  
  strip->show();
}

void NeoGlow::update() {
  if( _brightnessTimer.isExpired()) {
    adjustBrightness();
    strip->setBrightness(_brightness);  
    strip->show();   // make sure it is visible
    _brightnessTimer.start();
  }

}

void NeoGlow::adjustBrightness() {
  _brightness = _brightness + _brightDirection;
  if( _brightness < MIN_BRIGHTNESS ) {
     _brightness = MIN_BRIGHTNESS;
     _brightDirection = -_brightDirection;
  }
  else if( _brightness > MAX_BRIGHTNESS ) {
     _brightness = MAX_BRIGHTNESS;
     _brightDirection = -_brightDirection;
  } 

  //Serial.println(_brightness);
}

