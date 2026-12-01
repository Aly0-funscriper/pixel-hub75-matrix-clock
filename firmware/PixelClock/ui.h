#pragma once
#include <time.h>
#include "weather.h"
#ifdef CLOCK_HOST_TEST
#include "../../tests/host_canvas.h"
#else
#include <Adafruit_GFX.h>
#endif
void uiText(GFXcanvas16&,const char*,int,int,uint16_t=0xffff);
void uiCalendar(GFXcanvas16&,int,int,const tm&,bool,uint32_t=0);
void uiMenu(GFXcanvas16&,int,uint32_t=0);
void uiWeather(GFXcanvas16&,const WeatherData&,int page,uint32_t=0);
void uiPanelTest(GFXcanvas16&,unsigned,uint32_t);
const char* uiPairingLabel(bool enabled);
