#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <time.h>
#include "original_pixels.h"

namespace ogfx {

struct RGB {
  uint8_t r, g, b;
};

static inline RGB rgb(uint8_t r, uint8_t g, uint8_t b) { return RGB{r, g, b}; }
// Original firmware passes packed little-endian {R, G, B} as uint32_t 0x00BBGGRR.
static inline RGB bgr(uint32_t v) { return RGB{uint8_t(v & 0xff), uint8_t((v >> 8) & 0xff), uint8_t((v >> 16) & 0xff)}; }

static inline uint8_t clampU8(float v) {
  if (v <= 0.0f) return 0;
  if (v >= 255.0f) return 255;
  return static_cast<uint8_t>(v + 0.5f);
}

static inline uint16_t to565(RGB c) {
  return static_cast<uint16_t>(((c.r & 0xf8) << 8) | ((c.g & 0xfc) << 3) | (c.b >> 3));
}

static inline RGB from565(uint16_t c) {
  return RGB{
    static_cast<uint8_t>(((c >> 11) * 255) / 31),
    static_cast<uint8_t>((((c >> 5) & 0x3f) * 255) / 63),
    static_cast<uint8_t>(((c & 0x1f) * 255) / 31)
  };
}

static inline RGB lerpRGB(RGB a, RGB b, float t) {
  if (t <= 0.0f) return a;
  if (t >= 1.0f) return b;
  return RGB{
    clampU8(a.r + (int(b.r) - int(a.r)) * t),
    clampU8(a.g + (int(b.g) - int(a.g)) * t),
    clampU8(a.b + (int(b.b) - int(a.b)) * t)
  };
}

static inline RGB scaleRGB(RGB c, float s) {
  return RGB{clampU8(c.r * s), clampU8(c.g * s), clampU8(c.b * s)};
}

static inline RGB addRGB(RGB a, RGB b) {
  return RGB{clampU8(float(a.r) + b.r), clampU8(float(a.g) + b.g), clampU8(float(a.b) + b.b)};
}

static inline uint32_t hash3(int x, int y, int seed) {
  uint32_t h = uint32_t(y) * 0x27d4eb2fU + uint32_t(seed) * 0x85ebca77U + uint32_t(x) * 0x165667b1U;
  h = (h ^ (h >> 13)) * 0x4bf19f61U;
  return h ^ (h >> 16);
}

static inline float hashFloat(int x, int y, int seed) {
  return static_cast<float>(hash3(x, y, seed) & 0xffffU) / 65535.0f;
}

static inline void setPixel(uint16_t* buf, int x, int y, RGB c) {
  if ((unsigned)x >= 64U || (unsigned)y >= 64U) return;
  buf[y * 64 + x] = to565(c);
}

static inline void blendPixel(uint16_t* buf, int x, int y, RGB c, float alpha) {
  if ((unsigned)x >= 64U || (unsigned)y >= 64U || alpha <= 0.0f) return;
  if (alpha < 1.0f) {
    c = lerpRGB(from565(buf[y * 64 + x]), c, alpha);
  }
  buf[y * 64 + x] = to565(c);
}

static inline void fillRect(uint16_t* buf, int x, int y, int w, int h, RGB c) {
  uint16_t c565 = to565(c);
  int x0 = x < 0 ? 0 : x;
  int y0 = y < 0 ? 0 : y;
  int x1 = x + w > 64 ? 64 : x + w;
  int y1 = y + h > 64 ? 64 : y + h;
  for (int yy = y0; yy < y1; ++yy) {
    uint16_t* row = buf + yy * 64;
    for (int xx = x0; xx < x1; ++xx) row[xx] = c565;
  }
}

static inline void fillScreen(uint16_t* buf, RGB c) {
  uint16_t c565 = to565(c);
  for (int i = 0; i < 4096; ++i) buf[i] = c565;
}

static inline const uint8_t* smallGlyph(char ch, int* outW) {
  if (ch >= 'a' && ch <= 'z') ch = char(ch - 32);
  for (size_t i = 0; i < sizeof(SPECIAL_GLYPHS) / sizeof(SPECIAL_GLYPHS[0]); ++i) {
    if (SPECIAL_GLYPHS[i][0] == uint8_t(ch)) {
      *outW = SPECIAL_GLYPHS[i][1];
      return SPECIAL_GLYPHS[i] + 2;
    }
  }
  *outW = 3;
  const char* p = strchr(SMALL_CHARS, ch);
  if (p) return SMALL_GLYPHS[p - SMALL_CHARS];
  return SMALL_GLYPHS[40]; // space
}

static inline int smallTextWidth(const char* s, int scale = 1) {
  int total = 0;
  for (; *s; ++s) {
    int w = 3;
    smallGlyph(*s, &w);
    total += w + (s[1] != '\0' ? 1 : 0);
  }
  return total * scale;
}

static inline void drawSmallText(uint16_t* buf, int x, int y, const char* s, RGB c, int scale = 1) {
  for (; *s; ++s) {
    int w = 3;
    const uint8_t* g = smallGlyph(*s, &w);
    for (int row = 0; row < 5; ++row) {
      for (int col = 0; col < w; ++col) {
        if (g[row] & (1U << (w - 1 - col))) {
          fillRect(buf, x + col * scale, y + row * scale, scale, scale, c);
        }
      }
    }
    x += (w + 1) * scale;
  }
}

static inline void drawSmallTextShadow(uint16_t* buf, int x, int y, const char* s, RGB c, int scale, const RGB* shadow) {
  if (shadow) drawSmallText(buf, x + 1, y + 1, s, *shadow, scale);
  drawSmallText(buf, x, y, s, c, scale);
}

static inline int largeTextWidth(const char* s, int scale = 1) {
  int total = 0;
  for (; *s; ++s) {
    int cw = (*s == ':') ? 2 : 6;
    total += cw + (s[1] != '\0' ? 1 : 0);
  }
  return total * scale;
}

static inline void drawLargeText(uint16_t* buf, int x, int y, const char* s, RGB c, int scale = 1) {
  for (; *s; ++s) {
    if (*s == ':') {
      fillRect(buf, x, y + 2 * scale, 2 * scale, 2 * scale, c);
      fillRect(buf, x, y + 6 * scale, 2 * scale, 2 * scale, c);
      x += 3 * scale;
    } else {
      if (*s >= '0' && *s <= '9') {
        int d = *s - '0';
        for (int row = 0; row < 10; ++row) {
          for (int col = 0; col < 6; ++col) {
            if (LARGE_DIGITS[d][row][col] == '#') {
              fillRect(buf, x + col * scale, y + row * scale, scale, scale, c);
            }
          }
        }
      } else if (*s == '-') {
        fillRect(buf, x, y + 4 * scale, 6 * scale, scale, c);
      }
      x += 7 * scale;
    }
  }
}

static inline void drawLargeTextShadow(uint16_t* buf, int x, int y, const char* s, RGB c, int scale, const RGB* shadow) {
  if (shadow) drawLargeText(buf, x + 1, y + 1, s, *shadow, scale);
  drawLargeText(buf, x, y, s, c, scale);
}

static inline void fillCircleAA(uint16_t* buf, float cx, float cy, float r, RGB c) {
  int y0 = int(floorf(cy - r - 1.0f));
  int y1 = int(ceilf(cy + r + 1.0f));
  int x0 = int(floorf(cx - r - 1.0f));
  int x1 = int(ceilf(cx + r + 1.0f));
  for (int y = y0; y <= y1; ++y) {
    for (int x = x0; x <= x1; ++x) {
      float dx = (x + 0.5f) - cx;
      float dy = (y + 0.5f) - cy;
      float d = sqrtf(dx * dx + dy * dy);
      blendPixel(buf, x, y, c, (r + 0.5f) - d);
    }
  }
}

static inline void drawLineAA(uint16_t* buf, float x0, float y0, float x1, float y1, float width, RGB c) {
  float minX = fminf(x0, x1), maxX = fmaxf(x0, x1);
  float minY = fminf(y0, y1), maxY = fmaxf(y0, y1);
  float dx = x1 - x0, dy = y1 - y0;
  float len2 = dx * dx + dy * dy;
  int iy0 = int(floorf(minY - width - 1.0f));
  int iy1 = int(ceilf(maxY + width + 1.0f));
  int ix0 = int(floorf(minX - width - 1.0f));
  int ix1 = int(ceilf(maxX + width + 1.0f));
  for (int y = iy0; y <= iy1; ++y) {
    for (int x = ix0; x <= ix1; ++x) {
      float px = x + 0.5f, py = y + 0.5f;
      float t = 0.0f;
      if (len2 > 0.0f) {
        t = ((px - x0) * dx + (py - y0) * dy) / len2;
        if (t < 0.0f) t = 0.0f;
        else if (t > 1.0f) t = 1.0f;
      }
      float qx = (x0 + t * dx) - px;
      float qy = (y0 + t * dy) - py;
      float d = sqrtf(qx * qx + qy * qy);
      blendPixel(buf, x, y, c, (0.5f + width * 0.5f) - d);
    }
  }
}

struct SpritePal {
  char key;
  RGB col;
};

static inline void drawSprite(uint16_t* buf, int x, int y, const char* const* rows, int h,
                              const SpritePal* pal, int entries, bool flipX = false) {
  for (int row = 0; row < h; ++row) {
    int w = int(strlen(rows[row]));
    for (int col = 0; col < w; ++col) {
      char ch = rows[row][flipX ? (w - 1 - col) : col];
      for (int k = 0; k < entries; ++k) {
        if (pal[k].key == ch) {
          setPixel(buf, x + col, y + row, pal[k].col);
          break;
        }
      }
    }
  }
}

static inline const char* weekdayStr(int wday) {
  static const char* const DAYS[7] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
  int idx = ((wday % 7) + 7) % 7;
  return DAYS[idx];
}

static inline void formatTime(char* out, int hour, int minute, bool is24h = true) {
  sprintf(out, is24h ? "%02d:%02d" : "%d:%02d", hour, minute);
}

struct Daylight {
  RGB skyTop;
  RGB skyBot;
  float night;
  float warm;
};

static inline Daylight daylight(int minutesOfDay) {
  struct Key { int min; RGB top; RGB bot; float night; float warm; };
  static const Key KEYS[11] = {
    {   0, {  8, 12, 40}, { 22, 28, 72}, 1.00f, 0.00f},
    { 300, { 12, 16, 52}, { 40, 38, 90}, 0.90f, 0.10f},
    { 345, { 40, 50,120}, {210,110,120}, 0.50f, 0.80f},
    { 420, { 70,130,220}, {250,190,150}, 0.10f, 0.40f},
    { 510, { 50,130,235}, {160,210,250}, 0.00f, 0.00f},
    { 990, { 50,130,235}, {160,210,250}, 0.00f, 0.00f},
    {1050, { 80, 90,190}, {255,150, 90}, 0.10f, 0.90f},
    {1110, { 45, 40,110}, {200, 90,110}, 0.50f, 0.70f},
    {1170, { 14, 18, 55}, { 35, 35, 85}, 0.95f, 0.10f},
    {1260, {  8, 12, 40}, { 22, 28, 72}, 1.00f, 0.00f},
    {1440, {  8, 12, 40}, { 22, 28, 72}, 1.00f, 0.00f},
  };
  int m = ((minutesOfDay % 1440) + 1440) % 1440;
  int i = 0;
  while (i < 9 && m >= KEYS[i + 1].min) ++i;
  float t = float(m - KEYS[i].min) / float(KEYS[i + 1].min - KEYS[i].min);
  return Daylight{
    lerpRGB(KEYS[i].top, KEYS[i + 1].top, t),
    lerpRGB(KEYS[i].bot, KEYS[i + 1].bot, t),
    KEYS[i].night + (KEYS[i + 1].night - KEYS[i].night) * t,
    KEYS[i].warm + (KEYS[i + 1].warm - KEYS[i].warm) * t
  };
}

static inline float lunarPhase(int year, int month, int day) {
  int a = (14 - month) / 12;
  int y = year + 4800 - a;
  int m = month + 12 * a - 3;
  int jdn = day + (153 * m + 2) / 5 + 365 * y + y / 4 - y / 100 + y / 400 - 32045;
  double v = fmod((double(jdn) - 0.5 - 2451550.1) / 29.530588853, 1.0);
  if (v < 0.0) v += 1.0;
  return static_cast<float>(v);
}

struct TimeInfo {
  int year, month, day, wday, hour, minute, second;
  bool valid;
};

static inline TimeInfo makeTime(const tm& t, bool valid) {
  if (!valid) return TimeInfo{2026, 1, 1, 4, 0, 0, 0, false};
  return TimeInfo{t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_wday, t.tm_hour, t.tm_min, t.tm_sec, true};
}

// Shared 8KB static background cache for faces that pre-render static/minute-cached backgrounds.
// Returns pointer to 64x64 uint16_t buffer; sets *switched=true whenever a different face owns it.
inline uint16_t* sharedBgBuf(int ownerId, bool* switched = nullptr) {
  static uint16_t s_bg[4096];
  static int s_owner = -1;
  bool changed = (s_owner != ownerId);
  if (changed) s_owner = ownerId;
  if (switched) *switched = changed;
  return s_bg;
}

// Per-group exact renderer entrypoints (each renders directly into 64x64 uint16_t buf).
void renderAnalog(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderAquarium(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderBlocks(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderPong(uint16_t* buf, const TimeInfo& t, uint32_t ms);

void renderCat(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderCity(uint16_t* buf, const TimeInfo& t, uint32_t ms);

void renderMoon(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderPaddy(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderQuest(uint16_t* buf, const TimeInfo& t, uint32_t ms);

void renderRain(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderSakura(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderShooter(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderSnake(uint16_t* buf, const TimeInfo& t, uint32_t ms);

void renderRooftop(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderGulls(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderStation(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderWindows(uint16_t* buf, const TimeInfo& t, uint32_t ms);
struct FaceActionBus {
  uint32_t nonce = 0;   // Incremented each time user presses B on FACE screen
  uint32_t lastMs = 0;
  uint8_t faceId = 255; // Face ID active when B was pressed
};
extern FaceActionBus g_faceAction;

static inline bool consumeFaceAction(uint32_t& seenNonce, uint8_t myFaceId) {
  if (g_faceAction.faceId != myFaceId) {
    seenNonce = g_faceAction.nonce;
    return false;
  }
  if (seenNonce != g_faceAction.nonce) {
    seenNonce = g_faceAction.nonce;
    return true;
  }
  return false;
}

struct RainControl {
  uint8_t mode = 0;         // 0=Auto(weather), 1=Light, 2=Medium, 3=Heavy
  bool lightning = true;    // Lightning flash in NightRain & Puddle
  bool rippleText = true;   // Ripple-distorted clock text in Puddle
  bool weatherValid = false;
  uint8_t weatherCode = 0;
  int16_t windSpeed = 10;
  bool isDay = false;
  uint32_t boltNonce = 0;
};
extern RainControl g_rainCtrl;

struct FaceFxConfig {
  uint8_t magic = 0x46;
  uint8_t version = 1;
  // Pool (23)
  uint8_t poolKoi = 2;       // 0..3 koi fish
  uint8_t poolCaustic = 1;   // 0=soft, 1=normal, 2=strong
  bool poolDayAuto = true;   // weather/daytime tint
  // Aurora (24)
  uint8_t auroraPal = 0;     // 0=emerald-violet, 1=cyan-ice, 2=crimson-polar
  uint8_t auroraMeteor = 1;  // 0=off, 1=normal, 2=frequent
  bool auroraReflect = true; // lake mirror reflection
  // CyberAlley (25)
  uint8_t cyberTheme = 0;    // 0=cyan-magenta, 1=gold-blue, 2=lime-violet
  uint8_t cyberRain = 1;     // 0=off, 1=drizzle, 2=heavy
  bool cyberTraffic = true;  // hover cars & alley steam
  // SakuraTorii (26)
  uint8_t sakuraTime = 0;    // 0=dusk, 1=night, 2=day, 3=auto-clock
  uint8_t sakuraWind = 1;    // 0=gentle, 1=medium, 2=blizzard
  // SunsetTrain (28)
  uint8_t trainTime = 0;     // 0=sunset, 1=night, 2=day, 3=auto-clock
  uint8_t trainSpeed = 1;    // 0=slow, 1=normal, 2=express
  // CloudSea (29)
  uint8_t cloudMode = 0;     // 0=sunrise, 1=starry-dusk, 2=day, 3=auto-clock
  bool cloudStrobe = true;   // wingtip strobe beacon
  // MoonWave (30)
  uint8_t waveSwell = 1;     // 0=calm, 1=normal, 2=high
  uint8_t waveStyle = 0;     // 0=gold-moon, 1=blood-moon, 2=ice-moon
  bool waveSpray = true;     // sea-spray particles
};
extern FaceFxConfig g_faceFx;

static inline void resolveRainParams(uint8_t& outLevel, bool& outStorm) {
  // outLevel: 0=calm/sparse, 1=light, 2=medium, 3=heavy
  if (g_rainCtrl.mode == 1) { outLevel = 1; outStorm = false; return; }
  if (g_rainCtrl.mode == 2) { outLevel = 2; outStorm = false; return; }
  if (g_rainCtrl.mode == 3) { outLevel = 3; outStorm = true;  return; }
  // Auto weather-linked mode
  if (!g_rainCtrl.weatherValid) { outLevel = 2; outStorm = false; return; }
  uint8_t c = g_rainCtrl.weatherCode;
  if (c >= 95) { outLevel = 3; outStorm = true; }
  else if (c == 82 || (c >= 65 && c <= 67)) { outLevel = 3; outStorm = false; }
  else if (c == 63 || c == 81) { outLevel = 2; outStorm = false; }
  else if (c == 61 || c == 80 || (c >= 51 && c <= 57)) { outLevel = 1; outStorm = false; }
  else { outLevel = 0; outStorm = false; }
}

void renderArch(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderPole(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderNightRain(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderPuddle(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderPool(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderAurora(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderCyberAlley(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderSakuraTorii(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderSunsetTrain(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderCloudSea(uint16_t* buf, const TimeInfo& t, uint32_t ms);
void renderMoonWave(uint16_t* buf, const TimeInfo& t, uint32_t ms);

} // namespace ogfx
