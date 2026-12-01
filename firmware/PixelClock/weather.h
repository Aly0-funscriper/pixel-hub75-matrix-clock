#pragma once
#include <stdint.h>

struct WeatherDay {
  int16_t maxT = 0;
  int16_t minT = 0;
  uint8_t code = 0;
};

struct WeatherData {
  bool valid = false;
  bool loading = false;
  bool isDay = true;
  int16_t temp = 0;
  int16_t humidity = 0;
  int16_t wind = 0;
  uint8_t code = 0;
  float lat = 39.9042f;
  float lon = 116.4074f;
  char locName[32] = "北京";
  WeatherDay days[3];
  uint32_t updatedAt = 0;
};

// Category: 0=clear, 1=partly cloudy, 2=overcast, 3=fog, 4=rain, 5=snow, 6=thunder
static inline uint8_t weatherCategory(uint8_t code) {
  if (code == 0) return 0;
  if (code <= 2) return 1;
  if (code == 3) return 2;
  if (code == 45 || code == 48) return 3;
  if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) return 4;
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return 5;
  if (code >= 95) return 6;
  return 1;
}

static inline const char* weatherDesc(uint8_t code) {
  if (code == 0) return "晴";
  if (code <= 2) return "多云";
  if (code == 3) return "阴";
  if (code == 45 || code == 48) return "雾";
  if (code >= 51 && code <= 57) return "毛雨";
  if (code == 61 || code == 80) return "小雨";
  if (code == 63 || code == 81) return "中雨";
  if (code >= 65 && code <= 67) return "大雨";
  if (code == 82) return "暴雨";
  if (code == 71 || code == 85) return "小雪";
  if (code == 73 || code == 77) return "中雪";
  if (code == 75 || code == 86) return "大雪";
  if (code >= 95) return "雷雨";
  return "多云";
}
