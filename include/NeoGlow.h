/*
  NeoGlow

  Written by Scott Kildall
  
  Simple NeoPixel Glow code
*/


#ifndef H_NEOGLOW
#define H_NEOGLOW

#include <Adafruit_NeoPixel.h>
#include "MSTimer.h"

class NeoGlow
{
  public:
    NeoGlow(int dataPin, int numPixels);
    void setColor(int red, int green, int blue);
    void update();

    // Instatiate the NeoPixel from the ibrary
    Adafruit_NeoPixel *strip;
    
  protected:
    int _dataPin;
    int _numPixels;
    int _red, _green, _blue;

    int _brightness = 255; 
    int _brightDirection = -1;

    MSTimer _brightnessTimer;
    

    void adjustBrightness();
};

#endif // 


