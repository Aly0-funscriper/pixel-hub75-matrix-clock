#pragma once
#include "config.h"
#include <driver/gpio.h>

template<class Panel>
bool startClockPanel(Panel& panel, uint8_t brightness) {
 if(!panel.begin())return false;
 // High-refresh (16 MHz) balanced drive profile:
 // CAP_1 (10mA) on CLK/LAT & all HUB75 pins provides clean 16 MHz edges and
 // strong noise margin against high-brightness ground bounce without CAP_3 ringing.
 const int hubPins[]={PIN_CLK,PIN_LAT,PIN_R1,PIN_G1,PIN_B1,PIN_R2,PIN_G2,PIN_B2,PIN_A,PIN_B,PIN_C,PIN_D,PIN_E,PIN_OE};
 for(int p:hubPins){
  if(gpio_set_drive_capability(static_cast<gpio_num_t>(p),GPIO_DRIVE_CAP_1)!=ESP_OK)return false;
 }
 panel.setBrightness8(brightness);
 return true;
}
