#pragma once
#include <Arduino.h>
#include "logic.h"
constexpr const char* CLOCK_FW_VERSION="1.0.4";
#ifndef CLOCK_ADC_KEYS
#define CLOCK_ADC_KEYS 0
#endif
// Recovered from the user's actual PCB netlist, not the library's defaults.
constexpr int PIN_R1=4,PIN_G1=5,PIN_B1=6,PIN_R2=7,PIN_G2=15,PIN_B2=16;
constexpr int PIN_A=18,PIN_B=8,PIN_C=9,PIN_D=10,PIN_E=17;
constexpr int PIN_CLK=13,PIN_LAT=11,PIN_OE=12,PIN_BUZZER=14,PIN_LDR=1;
constexpr int LEGACY_UP=40,LEGACY_DOWN=41,LEGACY_LEFT=39,LEGACY_RIGHT=38;
constexpr int PIN_SET=47,PIN_BACK=CLOCK_ADC_KEYS?42:3,PIN_ADC=3,PIN_CENTER=42;
struct ClockConfig {
 uint32_t magic=0x50435831;uint16_t version=2;
 // Actual v6 NVS backup: displayRotation=3, swapBlueGreen=1.
 uint8_t brightness=64,rotation=3,face=0,snoozeMinutes=5;
 bool wifiEnabled=false,swapGB=true,clockPhase=false;
 int16_t utcOffsetMinutes=480;
 clockcore::Alarm alarms[clockcore::MAX_ALARMS];
};
inline bool migrateDisplayProfile(ClockConfig& c){
 if(c.magic!=0x50435831||c.version!=1)return false;
 c.version=2;c.rotation=3;c.swapGB=true;c.clockPhase=false;
 return true;
}
