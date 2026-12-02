#include "original_gfx.h"

namespace ogfx {
namespace {

static inline float clampf(float v, float lo, float hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

static inline float lerpf(float a, float b, float t) {
  return a + (b - a) * t;
}

static const float* sinLutB() {
  static float tbl[256];
  static bool ready = false;
  if (!ready) {
    for (int i = 0; i < 256; ++i) tbl[i] = sinf(i * (6.2831853f / 256.0f));
    ready = true;
  }
  return tbl;
}

static inline float fastSin(float rad) {
  int idx = static_cast<int>(floorf(rad * 40.7436654f)) & 255;
  return sinLutB()[idx];
}

static inline float fastCos(float rad) {
  int idx = (static_cast<int>(floorf(rad * 40.7436654f)) + 64) & 255;
  return sinLutB()[idx];
}

static inline void addPixel(uint16_t* buf, int x, int y, float r, float g, float b) {
  if ((unsigned)x >= 64U || (unsigned)y >= 64U) return;
  RGB cur = from565(buf[y * 64 + x]);
  buf[y * 64 + x] = to565(RGB{
    clampU8(float(cur.r) + r),
    clampU8(float(cur.g) + g),
    clampU8(float(cur.b) + b)
  });
}

static inline void blendPxF(uint16_t* buf, int x, int y, float r, float g, float b, float a) {
  if ((unsigned)x >= 64U || (unsigned)y >= 64U || a <= 0.0f) return;
  if (a >= 1.0f) {
    buf[y * 64 + x] = to565(RGB{clampU8(r), clampU8(g), clampU8(b)});
    return;
  }
  RGB cur = from565(buf[y * 64 + x]);
  float ia = 1.0f - a;
  buf[y * 64 + x] = to565(RGB{
    clampU8(cur.r * ia + r * a),
    clampU8(cur.g * ia + g * a),
    clampU8(cur.b * ia + b * a)
  });
}

static const uint8_t DIG5x9B[10][9] = {
  {0x0E,0x1B,0x11,0x13,0x15,0x19,0x11,0x1B,0x0E},
  {0x04,0x0C,0x14,0x04,0x04,0x04,0x04,0x04,0x1F},
  {0x0E,0x11,0x01,0x02,0x04,0x08,0x10,0x11,0x1F},
  {0x0E,0x11,0x01,0x02,0x06,0x01,0x01,0x11,0x0E},
  {0x02,0x06,0x0A,0x12,0x12,0x1F,0x02,0x02,0x02},
  {0x1F,0x10,0x10,0x1E,0x01,0x01,0x01,0x11,0x0E},
  {0x0E,0x10,0x10,0x1E,0x11,0x11,0x11,0x11,0x0E},
  {0x1F,0x01,0x02,0x02,0x04,0x04,0x08,0x08,0x08},
  {0x0E,0x11,0x11,0x0E,0x11,0x11,0x11,0x11,0x0E},
  {0x0E,0x11,0x11,0x11,0x0F,0x01,0x01,0x11,0x0E},
};

static void drawScenicClockB(uint16_t* buf, const TimeInfo& ti, uint32_t ms,
                             int x0, int y0, RGB fg, float shadowA, bool halo, bool thickShadow) {
  int d[4] = {
    (ti.hour / 10) % 10, ti.hour % 10,
    (ti.minute / 10) % 10, ti.minute % 10
  };
  bool colonOn = (ms % 1000U) < 550U;
  int xs[5] = {x0, x0 + 7, x0 + 14, x0 + 18, x0 + 25};

  if (shadowA > 0.0f) {
    for (int ci = 0; ci < 5; ++ci) {
      int gx = xs[ci];
      if (ci == 2) {
        float cs = colonOn ? 1.0f : 0.30f;
        static const int CR[4] = {2, 3, 6, 7};
        for (int k = 0; k < 4; ++k) {
          for (int c = 0; c < 2; ++c) {
            blendPxF(buf, gx + c + 1, y0 + CR[k] + 1, 4, 6, 8, shadowA * cs);
            if (thickShadow) blendPxF(buf, gx + c + 2, y0 + CR[k] + 2, 4, 4, 6, shadowA * 0.55f * cs);
          }
        }
      } else {
        int di = ci < 2 ? d[ci] : d[ci - 1];
        for (int r = 0; r < 9; ++r) {
          uint8_t bits = DIG5x9B[di][r];
          for (int c = 0; c < 5; ++c) {
            if (bits & (1U << (4 - c))) {
              blendPxF(buf, gx + c + 1, y0 + r + 1, 4, 6, 8, shadowA);
              if (thickShadow) blendPxF(buf, gx + c + 2, y0 + r + 2, 4, 4, 6, shadowA * 0.55f);
              if (halo) {
                blendPxF(buf, gx + c - 1, y0 + r, 4, 6, 10, shadowA * 0.45f);
                blendPxF(buf, gx + c + 1, y0 + r, 4, 6, 10, shadowA * 0.45f);
                blendPxF(buf, gx + c, y0 + r - 1, 4, 6, 10, shadowA * 0.45f);
                blendPxF(buf, gx + c, y0 + r + 1, 4, 6, 10, shadowA * 0.45f);
              }
            }
          }
        }
      }
    }
  }

  for (int ci = 0; ci < 5; ++ci) {
    int gx = xs[ci];
    if (ci == 2) {
      float a = colonOn ? 0.98f : 0.28f;
      static const int CR[4] = {2, 3, 6, 7};
      for (int k = 0; k < 4; ++k) {
        for (int c = 0; c < 2; ++c) blendPxF(buf, gx + c, y0 + CR[k], fg.r, fg.g, fg.b, a);
      }
    } else {
      int di = ci < 2 ? d[ci] : d[ci - 1];
      for (int r = 0; r < 9; ++r) {
        uint8_t bits = DIG5x9B[di][r];
        for (int c = 0; c < 5; ++c) {
          if (bits & (1U << (4 - c))) blendPxF(buf, gx + c, y0 + r, fg.r, fg.g, fg.b, 0.98f);
        }
      }
    }
  }
}

struct FastRngB {
  uint32_t s = 0x7f4a7c15U;
  uint32_t next() {
    uint32_t x = s;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    s = x;
    return x;
  }
  float f01() { return float(next() & 0xffffU) / 65535.0f; }
};

// ============================================================================
// FACE 28: SUNSET TRAIN WINDOW STATE (电车)
// ============================================================================
struct TrainState {
  uint32_t lastMs = 0;
  bool inited = false;
  float poleX = 64.0f;
  float travel = 0.0f;
  FastRngB rng;
};
static TrainState s_train;

// ============================================================================
// FACE 30: MOONLIT UKIYO-E WAVE STATE (月浪)
// ============================================================================
struct Spray { float x, y, vx, vy, life; };
struct WaveState {
  bool inited = false;
  uint32_t lastMs = 0;
  FastRngB rng;
  Spray drops[22];

  void init(uint32_t ms) {
    inited = true;
    lastMs = ms;
    rng.s = (ms ^ 0x1b873593U) | 1U;
    for (int i = 0; i < 22; ++i) {
      drops[i] = {rng.f01() * 64.0f, 36.0f + rng.f01() * 14.0f, 8.0f + rng.f01() * 14.0f, -8.0f - rng.f01() * 10.0f, rng.f01()};
    }
  }
};
static WaveState s_wave;

} // namespace

// ============================================================================
// RENDERER 28: SUNSET JAPANESE TRAIN WINDOW (电车)
// ============================================================================
void renderSunsetTrain(uint16_t* buf, const TimeInfo& ti, uint32_t ms) {
  if (!s_train.inited) { s_train.inited = true; s_train.lastMs = ms; }
  float dt = clampf(float(ms - s_train.lastMs) * 0.001f, 0.005f, 0.06f);
  s_train.lastMs = ms;
  float t = float(ms) * 0.001f;

  float spd = (g_faceFx.trainSpeed == 0) ? 0.55f : (g_faceFx.trainSpeed == 2 ? 1.85f : 1.0f);
  s_train.travel += dt * spd;
  s_train.poleX -= 90.0f * spd * dt;
  if (s_train.poleX < -18.0f) s_train.poleX = 76.0f + s_train.rng.f01() * 26.0f;

  // Time-of-day: 0=sunset, 1=night blue hour, 2=sunny day, 3=auto clock
  uint8_t mode = g_faceFx.trainTime & 3;
  if (mode == 3) {
    if (!ti.valid) mode = 0;
    else if (ti.hour >= 19 || ti.hour < 5) mode = 1;
    else if (ti.hour >= 8 && ti.hour < 16) mode = 2;
    else mode = 0;
  }

  RGB skyTop = (mode == 0) ? RGB{42, 48, 118}  : (mode == 1 ? RGB{8, 14, 42}    : RGB{44, 128, 232});
  RGB skyBot = (mode == 0) ? RGB{255, 142, 86} : (mode == 1 ? RGB{32, 46, 98}   : RGB{182, 224, 252});
  for (int y = 4; y < 54; ++y) {
    float f = float(y - 4) / 50.0f;
    uint16_t c565 = to565(lerpRGB(skyTop, skyBot, f));
    for (int x = 4; x < 60; ++x) buf[y * 64 + x] = c565;
  }

  // Stars (night) or warm drifting clouds (sunset/day)
  if (mode == 1) {
    for (int i = 0; i < 16; ++i) {
      int sx = (i * 19 + 7) % 52 + 6, sy = (i * 11 + 5) % 24 + 6;
      float tw = 0.5f + 0.5f * fastSin(t * 2.5f + i);
      addPixel(buf, sx, sy, 180 * tw, 200 * tw, 250 * tw);
    }
  } else {
    float cOff = s_train.travel * 3.0f;
    RGB cCol = (mode == 0) ? RGB{255, 206, 152} : RGB{252, 255, 255};
    for (int y = 10; y < 30; ++y) {
      float sy = fastSin(y * 0.25f) * 1.2f;
      for (int x = 4; x < 60; ++x) {
        float c = fastSin((x + cOff) * 0.11f + sy) * fastCos((x + cOff * 0.6f) * 0.06f - y * 0.18f);
        if (c > 0.36f) blendPxF(buf, x, y, cCol.r, cCol.g, cCol.b, clampf((c - 0.36f) * 1.7f, 0.0f, 0.72f));
      }
    }
  }

  // Distant Mount Fuji silhouette
  float fujiCx = 44.0f - fmodf(s_train.travel * 0.35f, 24.0f);
  RGB fujiBody = (mode == 0) ? RGB{54, 42, 78} : (mode == 1 ? RGB{18, 22, 46} : RGB{68, 96, 146});
  RGB fujiSnow = (mode == 0) ? RGB{248, 210, 218} : (mode == 1 ? RGB{150, 175, 220} : RGB{245, 250, 255});
  for (int x = 4; x < 60; ++x) {
    float d = fabsf(float(x) - fujiCx);
    float fh = fmaxf(0.0f, 14.0f - d * 0.92f);
    int topY = int(roundf(40.0f - fh));
    for (int y = topY; y < 40; ++y) {
      buf[y * 64 + x] = to565((y < topY + 4 && d < 4.5f) ? fujiSnow : fujiBody);
    }
  }

  // Shimmering river below (y = 40..54)
  for (int y = 40; y < 54; ++y) {
    float f = float(y - 40) / 14.0f;
    for (int x = 4; x < 60; ++x) {
      float glint = (fastSin(x * 0.45f + s_train.travel * 14.0f + y * 1.7f) > 0.65f) ? 62.0f : 0.0f;
      if (mode == 0) buf[y * 64 + x] = to565(RGB{clampU8(165 - f * 55 + glint), clampU8(72 - f * 24 + glint * 0.7f), clampU8(82 - f * 20 + glint * 0.3f)});
      else if (mode == 1) buf[y * 64 + x] = to565(RGB{clampU8(18 + glint * 0.4f), clampU8(32 - f * 10 + glint * 0.6f), clampU8(72 - f * 20 + glint)});
      else buf[y * 64 + x] = to565(RGB{clampU8(52 - f * 14 + glint * 0.8f), clampU8(136 - f * 30 + glint), clampU8(205 - f * 30 + glint)});
    }
  }

  // Passing riverside town silhouette
  int townOff = int(s_train.travel * 28.0f);
  for (int x = 4; x < 60; ++x) {
    int wx = x + townOff;
    int bh = 3 + (((wx / 6) * 7) % 5);
    for (int y = 42 - bh; y < 42; ++y) {
      bool win = (mode == 1 && (wx % 3 == 1) && (y == 40));
      buf[y * 64 + x] = to565(win ? RGB{245, 200, 96} : RGB{24, 18, 34});
    }
  }

  // Curved scrolling catenary power lines
  for (int x = 4; x < 60; ++x) {
    float sag = fastSin(((float(x) - s_train.poleX) / 80.0f) * 3.14159f) * 3.5f;
    blendPxF(buf, x, int(26.0f + sag), 18, 12, 24, 0.75f);
    blendPxF(buf, x, int(30.0f + sag * 0.8f), 18, 12, 24, 0.58f);
  }

  // Whizzing foreground utility pole
  int px = int(roundf(s_train.poleX));
  if (px >= 2 && px <= 61) {
    for (int y = 4; y < 54; ++y) {
      setPixel(buf, px, y, RGB{16, 12, 22});
      setPixel(buf, px + 1, y, RGB{24, 18, 30});
    }
    for (int dx = -4; dx <= 5; ++dx) setPixel(buf, px + dx, 24, RGB{18, 14, 24});
  }

  // Swaying train interior hand-strap on upper-left
  float strapAng = fastSin(t * 3.1f) * 0.14f;
  float sx = 12.0f + fastSin(strapAng) * 5.0f;
  for (int y = 4; y <= 14; ++y) {
    int tx = int(roundf(12.0f + fastSin(strapAng) * ((y - 4) * 0.45f)));
    setPixel(buf, tx, y, RGB{28, 22, 32});
  }
  for (int a = 0; a < 16; ++a) {
    int rx = int(roundf(sx + fastCos(a * 0.3927f) * 2.5f));
    int ry = int(roundf(17.0f + fastSin(a * 0.3927f) * 2.5f));
    setPixel(buf, rx, ry, RGB{44, 36, 50});
  }

  // Cabin metallic window frame & sill
  for (int y = 0; y < 64; ++y) {
    for (int x = 0; x < 64; ++x) {
      bool isFrame = (x < 4 || x >= 60 || y < 4 || y >= 54);
      bool corner = (x < 6 && y < 6) || (x >= 58 && y < 6) || (x < 6 && y >= 52) || (x >= 58 && y >= 52);
      if (isFrame || corner) {
        float rim = (y == 54 || x == 3 || x == 60) ? (mode == 0 ? 28.0f : 14.0f) : 0.0f;
        buf[y * 64 + x] = to565(RGB{clampU8(22 + rim), clampU8(18 + rim * 0.5f), clampU8(28 + rim * 0.3f)});
      }
    }
  }
  for (int y = 6; y < 52; ++y) blendPxF(buf, 8 + (y * 3) / 10, y, 255, 228, 185, 0.14f);

  drawScenicClockB(buf, ti, ms, 17, 8, RGB{255, 248, 236}, 0.68f, true, false);
}

// ============================================================================
// RENDERER 29: AIRPLANE WINDOW CLOUD SEA (云海)
// ============================================================================
void renderCloudSea(uint16_t* buf, const TimeInfo& ti, uint32_t ms) {
  float t = float(ms) * 0.001f;

  // Mode: 0=sunrise gold, 1=starry dusk, 2=bright day, 3=auto clock
  uint8_t mode = g_faceFx.cloudMode & 3;
  if (mode == 3) {
    if (!ti.valid) mode = 0;
    else if (ti.hour >= 20 || ti.hour < 5) mode = 1;
    else if (ti.hour >= 9 && ti.hour < 16) mode = 2;
    else mode = 0;
  }

  // Precompute rounded-oval airplane window mask once in static 4KB buffer? Even better, compute super fast inline!
  for (int y = 0; y < 64; ++y) {
    float ny = fabsf(float(y) - 32.0f) / 27.5f;
    float ny3 = ny * ny * ny;
    for (int x = 0; x < 64; ++x) {
      float nx = fabsf(float(x) - 32.0f) / 23.5f;
      float dOval = nx * nx * nx + ny3;
      if (dOval > 1.0f) {
        float bevel = clampf(1.0f - (dOval - 1.0f) * 4.8f, 0.0f, 1.0f);
        float nightDim = (mode == 1) ? 0.55f : 1.0f;
        buf[y * 64 + x] = to565(RGB{
          clampU8(lerpf(32.0f, 96.0f, bevel) * nightDim),
          clampU8(lerpf(34.0f, 78.0f, bevel) * nightDim),
          clampU8(lerpf(42.0f, 84.0f, bevel))
        });
        continue;
      }

      if (y < 34) {
        float f = float(y) / 34.0f;
        float r, g, b;
        if (mode == 0) {
          r = lerpf(22.0f, 248.0f, f * f);
          g = lerpf(42.0f, 138.0f, f * f);
          b = lerpf(112.0f, 118.0f, f);
          float ds = sqrtf(float((x - 42) * (x - 42) + (y - 31) * (y - 31)));
          float sun = 1.0f / (1.0f + ds * ds * 0.045f);
          r += sun * 235.0f; g += sun * 180.0f; b += sun * 100.0f;
          if (ds < 3.6f) { r = 255.0f; g = 248.0f; b = 212.0f; }
        } else if (mode == 1) {
          r = lerpf(8.0f, 68.0f, f * f);
          g = lerpf(14.0f, 52.0f, f * f);
          b = lerpf(42.0f, 118.0f, f);
          if ((hash3(x, y, 5) & 255) > 251 && y < 25) { r += 170.0f; g += 195.0f; b += 245.0f; }
        } else {
          r = lerpf(36.0f, 152.0f, f);
          g = lerpf(118.0f, 208.0f, f);
          b = lerpf(228.0f, 252.0f, f);
        }
        buf[y * 64 + x] = to565(RGB{clampU8(r), clampU8(g), clampU8(b)});
      } else {
        // Endless 3D perspective billowing cloud sea
        float dy = float(y - 33) / 30.0f;
        float z = 1.0f / (dy + 0.12f);
        float u = (float(x) - 32.0f) * z * 0.08f + t * 0.55f;
        float v = z * 0.32f - t * 0.85f;
        float cloud = 0.5f + 0.32f * fastSin(u * 2.1f + fastCos(v * 1.7f))
                           + 0.18f * fastCos(v * 2.8f - u * 1.3f);
        float lit = clampf(cloud * (1.2f - dy * 0.35f), 0.0f, 1.0f);
        if (mode == 0) {
          buf[y * 64 + x] = to565(RGB{clampU8(lerpf(58, 255, lit)), clampU8(lerpf(46, 178, lit)), clampU8(lerpf(92, 152, lit))});
        } else if (mode == 1) {
          buf[y * 64 + x] = to565(RGB{clampU8(lerpf(22, 92, lit)), clampU8(lerpf(28, 108, lit)), clampU8(lerpf(58, 158, lit))});
        } else {
          buf[y * 64 + x] = to565(RGB{clampU8(lerpf(126, 255, lit)), clampU8(lerpf(154, 255, lit)), clampU8(lerpf(192, 255, lit))});
        }
      }
    }
  }

  // Airplane wingtip edge in lower-right + double-flash red aviation strobe
  for (int y = 44; y <= 52; ++y) {
    int wx0 = 40 + ((y - 44) * 7) / 5;
    for (int x = wx0; x < 54; ++x) {
      float nx = fabsf(float(x) - 32.0f) / 23.5f;
      float ny = fabsf(float(y) - 32.0f) / 27.5f;
      if (nx * nx * nx + ny * ny * ny <= 1.0f) buf[y * 64 + x] = to565(RGB{42, 46, 58});
    }
  }
  if (g_faceFx.cloudStrobe) {
    float cyc = fmodf(t, 1.6f);
    if (cyc < 0.09f || (cyc > 0.19f && cyc < 0.27f)) {
      addPixel(buf, 42, 44, 255, 45, 45);
      addPixel(buf, 41, 44, 140, 20, 20);
      addPixel(buf, 43, 44, 140, 20, 20);
    }
  }

  drawScenicClockB(buf, ti, ms, 17, 14, RGB{255, 252, 244}, 0.72f, true, false);
}

// ============================================================================
// RENDERER 30: MOONLIT UKIYO-E OCEAN WAVES (月浪)
// ============================================================================
void renderMoonWave(uint16_t* buf, const TimeInfo& ti, uint32_t ms) {
  if (!s_wave.inited) s_wave.init(ms);
  float dt = clampf(float(ms - s_wave.lastMs) * 0.001f, 0.005f, 0.06f);
  s_wave.lastMs = ms;
  float t = float(ms) * 0.001f;

  // Moon style: 0=Gold Moon, 1=Crimson Blood Moon, 2=Ice Blue Moon
  uint8_t st = g_faceFx.waveStyle % 3;
  RGB moonCol = (st == 0) ? RGB{255, 234, 168} : (st == 1 ? RGB{255, 92, 68} : RGB{212, 242, 255});
  RGB haloCol = (st == 0) ? RGB{255, 210, 120} : (st == 1 ? RGB{235, 60, 42} : RGB{128, 205, 255});

  // Woodblock night sky (y = 0..43)
  for (int y = 0; y < 44; ++y) {
    float f = float(y) / 44.0f;
    RGB sky = (st == 1)
      ? RGB{clampU8(24 + f * 32), clampU8(14 + f * 16), clampU8(32 + f * 24)}
      : RGB{clampU8(14 + f * 22), clampU8(22 + f * 30), clampU8(48 + f * 36)};
    uint16_t c565 = to565(sky);
    for (int x = 0; x < 64; ++x) buf[y * 64 + x] = c565;
  }

  // Giant luminous Ukiyo-e Full Moon at (48, 22)
  for (int y = 7; y <= 37; ++y) {
    for (int x = 33; x <= 63; ++x) {
      float d = sqrtf(float((x - 48) * (x - 48) + (y - 22) * (y - 22)));
      if (d < 10.5f) {
        blendPxF(buf, x, y, moonCol.r, moonCol.g, moonCol.b, clampf((10.5f - d) * 1.2f, 0.0f, 1.0f));
      } else if (d < 15.5f) {
        float h = clampf(1.0f - (d - 10.5f) * 0.2f, 0.0f, 1.0f) * 0.28f;
        addPixel(buf, x, y, haloCol.r * h, haloCol.g * h, haloCol.b * h);
      }
    }
  }

  // 4 layered rolling Prussian-blue & cyan Hokusai waves
  float swell = (g_faceFx.waveSwell == 0) ? 0.58f : (g_faceFx.waveSwell == 2 ? 1.48f : 1.0f);
  struct WaveLayer { float baseY, amp, freq, spd; RGB col, foam; };
  static const WaveLayer LAYERS[4] = {
    {36.0f, 4.0f, 0.12f, 1.5f, {22, 58, 108},  {185, 225, 245}},
    {42.0f, 5.2f, 0.14f, 2.1f, {18, 86, 146},  {215, 242, 255}},
    {49.0f, 5.8f, 0.11f, 2.7f, {14, 118, 172}, {244, 252, 255}},
    {56.0f, 4.5f, 0.15f, 3.3f, {10, 42, 86},   {232, 248, 255}}
  };

  for (int li = 0; li < 4; ++li) {
    const WaveLayer& L = LAYERS[li];
    float amp = L.amp * swell;
    for (int x = 0; x < 64; ++x) {
      float ph = x * L.freq - t * L.spd + li * 1.7f;
      float crest = fastSin(ph) + 0.35f * fastSin(ph * 2.0f - 0.6f);
      int wy = int(roundf(L.baseY - crest * amp));
      if (wy < 22) wy = 22;
      for (int y = wy; y < 64; ++y) {
        int depth = y - wy;
        if (depth <= 1 || (depth == 2 && crest > 0.55f)) {
          buf[y * 64 + x] = to565(L.foam);
        } else {
          float shade = clampf(1.0f - depth * 0.045f, 0.42f, 1.0f);
          float stripe = (((depth + (x * 3) / 10) % 5) == 0) ? 1.15f : 1.0f;
          buf[y * 64 + x] = to565(RGB{
            clampU8(L.col.r * shade * stripe),
            clampU8(L.col.g * shade * stripe),
            clampU8(L.col.b * shade * stripe)
          });
        }
      }
    }
  }

  // Flying sea-spray droplets
  if (g_faceFx.waveSpray) {
    for (int i = 0; i < 22; ++i) {
      Spray& s = s_wave.drops[i];
      s.x += s.vx * dt;
      s.y += s.vy * dt;
      s.vy += 26.0f * dt;
      s.life -= dt * 0.85f;
      if (s.life <= 0.0f || s.y > 58.0f || s.x > 63.0f) {
        s.x = 6.0f + s_wave.rng.f01() * 44.0f;
        s.y = 38.0f + s_wave.rng.f01() * 10.0f;
        s.vx = 6.0f + s_wave.rng.f01() * 14.0f * swell;
        s.vy = (-9.0f - s_wave.rng.f01() * 10.0f) * swell;
        s.life = 0.7f + s_wave.rng.f01() * 0.5f;
      }
      blendPxF(buf, int(s.x), int(s.y), 245, 252, 255, clampf(s.life * 1.4f, 0.0f, 0.95f));
    }
  }

  // Clock tucked cleanly in upper-left sky opposite the giant moon
  drawScenicClockB(buf, ti, ms, 6, 8, RGB{255, 250, 236}, 0.75f, true, false);
}

} // namespace ogfx
