#pragma once
#include "config.h"
#include <driver/gpio.h>

template<class Panel>
bool startClockPanel(Panel& panel, uint8_t brightness) {
 if(!panel.begin())return false;
 // Match original v6 hardware drive strength profile (42004ab0):
 // CLK at lowest drive (CAP_0), LAT at CAP_0 (prevents 1-line shift),
 // and all remaining 12 HUB75 data/addr/OE pins lowered to CAP_1 (10mA)
 // instead of library default CAP_3 (40mA), eliminating Wi-Fi 3.3V rail
 // ringing / pixel flicker. Apply AFTER begin() so library cannot overwrite.
 if(gpio_set_drive_capability(static_cast<gpio_num_t>(PIN_CLK),GPIO_DRIVE_CAP_0)!=ESP_OK)return false;
 if(gpio_set_drive_capability(static_cast<gpio_num_t>(PIN_LAT),GPIO_DRIVE_CAP_0)!=ESP_OK)return false;
 const int cap1Pins[]={PIN_R1,PIN_G1,PIN_B1,PIN_R2,PIN_G2,PIN_B2,PIN_A,PIN_B,PIN_C,PIN_D,PIN_E,PIN_OE};
 for(int p:cap1Pins){
  gpio_set_drive_capability(static_cast<gpio_num_t>(p),GPIO_DRIVE_CAP_1);
 }
 panel.setBrightness8(brightness);
 return true;
}
