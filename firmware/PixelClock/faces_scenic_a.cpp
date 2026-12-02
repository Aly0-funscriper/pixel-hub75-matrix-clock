#include "original_gfx.h"

namespace ogfx {

FaceFxConfig g_faceFx;

namespace {

static inline float clampf(float v, float lo, float hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

static inline float lerpf(float a, float b, float t) {
  return a + (b - a) * t;
}

// Fast 256-entry sine LUT (1 KB) for 60fps per-pixel shaders on ESP32-S3
static const float* sinLut() {
  static float tbl[256];
  static bool ready = false;
  if (!ready) {
    for (int i = 0; i < 256; ++i) tbl[i] = sinf(i * (6.2831853f / 256.0f));
    ready = true;
  }
  return tbl;
}

static inline float fastSin(float rad) {
  // rad * (256 / 2pi) = rad * 40.7436654f
  int idx = static_cast<int>(floorf(rad * 40.7436654f)) & 255;
  return sinLut()[idx];
}

static inline float fastCos(float rad) {
  int idx = (static_cast<int>(floorf(rad * 40.7436654f)) + 64) & 255;
  return sinLut()[idx];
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

// Crisp 5x9 digits matching our web previews, with smooth non-shifting colon dim
static const uint8_t DIG5x9[10][9] = {
  {0x0E,0x1B,0x11,0x13,0x15,0x19,0x11,0x1B,0x0E}, // 0
  {0x04,0x0C,0x14,0x04,0x04,0x04,0x04,0x04,0x1F}, // 1
  {0x0E,0x11,0x01,0x02,0x04,0x08,0x10,0x11,0x1F}, // 2
  {0x0E,0x11,0x01,0x02,0x06,0x01,0x01,0x11,0x0E}, // 3
  {0x02,0x06,0x0A,0x12,0x12,0x1F,0x02,0x02,0x02}, // 4
  {0x1F,0x10,0x10,0x1E,0x01,0x01,0x01,0x11,0x0E}, // 5
  {0x0E,0x10,0x10,0x1E,0x11,0x11,0x11,0x11,0x0E}, // 6
  {0x1F,0x01,0x02,0x02,0x04,0x04,0x08,0x08,0x08}, // 7
  {0x0E,0x11,0x11,0x0E,0x11,0x11,0x11,0x11,0x0E}, // 8
  {0x0E,0x11,0x11,0x11,0x0F,0x01,0x01,0x11,0x0E}, // 9
};

static void drawScenicClock(uint16_t* buf, const TimeInfo& ti, uint32_t ms,
                            int x0, int y0, RGB fg, float shadowA, bool halo, bool neonGlow) {
  int d[4] = {
    (ti.hour / 10) % 10, ti.hour % 10,
    (ti.minute / 10) % 10, ti.minute % 10
  };
  bool colonOn = (ms % 1000U) < 550U;
  int xs[5] = {x0, x0 + 7, x0 + 14, x0 + 18, x0 + 25};

  // Shadow & halo pass
  if (shadowA > 0.0f) {
    for (int ci = 0; ci < 5; ++ci) {
      int gx = xs[ci];
      if (ci == 2) {
        float cs = colonOn ? 1.0f : 0.30f;
        static const int CR[4] = {2, 3, 6, 7};
        for (int k = 0; k < 4; ++k) {
          for (int c = 0; c < 2; ++c) {
            blendPxF(buf, gx + c + 1, y0 + CR[k] + 1, 4, 6, 10, shadowA * cs);
          }
        }
      } else {
        int di = ci < 2 ? d[ci] : d[ci - 1];
        for (int r = 0; r < 9; ++r) {
          uint8_t bits = DIG5x9[di][r];
          for (int c = 0; c < 5; ++c) {
            if (bits & (1U << (4 - c))) {
              blendPxF(buf, gx + c + 1, y0 + r + 1, 4, 6, 10, shadowA);
              if (halo) {
                blendPxF(buf, gx + c - 1, y0 + r, 4, 6, 12, shadowA * 0.42f);
                blendPxF(buf, gx + c + 1, y0 + r, 4, 6, 12, shadowA * 0.42f);
                blendPxF(buf, gx + c, y0 + r - 1, 4, 6, 12, shadowA * 0.42f);
                blendPxF(buf, gx + c, y0 + r + 1, 4, 6, 12, shadowA * 0.42f);
              }
            }
          }
        }
      }
    }
  }

  // Main digit pass
  for (int ci = 0; ci < 5; ++ci) {
    int gx = xs[ci];
    if (ci == 2) {
      float a = colonOn ? 0.98f : 0.28f;
      static const int CR[4] = {2, 3, 6, 7};
      for (int k = 0; k < 4; ++k) {
        for (int c = 0; c < 2; ++c) {
          blendPxF(buf, gx + c, y0 + CR[k], fg.r, fg.g, fg.b, a);
        }
      }
    } else {
      int di = ci < 2 ? d[ci] : d[ci - 1];
      for (int r = 0; r < 9; ++r) {
        uint8_t bits = DIG5x9[di][r];
        for (int c = 0; c < 5; ++c) {
          if (bits & (1U << (4 - c))) {
            if (neonGlow) {
              addPixel(buf, gx + c - 1, y0 + r, fg.r * 0.24f, fg.g * 0.24f, fg.b * 0.24f);
              addPixel(buf, gx + c + 1, y0 + r, fg.r * 0.24f, fg.g * 0.24f, fg.b * 0.24f);
              addPixel(buf, gx + c, y0 + r - 1, fg.r * 0.24f, fg.g * 0.24f, fg.b * 0.24f);
              addPixel(buf, gx + c, y0 + r + 1, fg.r * 0.24f, fg.g * 0.24f, fg.b * 0.24f);
            }
            blendPxF(buf, gx + c, y0 + r, fg.r, fg.g, fg.b, 0.98f);
          }
        }
      }
    }
  }
}

struct FastRng {
  uint32_t s = 0x243f6a88U;
  uint32_t next() {
    uint32_t x = s;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    s = x;
    return x;
  }
  float f01() { return float(next() & 0xffffU) / 65535.0f; }
};

// ============================================================================
// FACE 23: SUNLIT POOL CAUSTICS + SWIMMING KOI FISH (泳池)
// ============================================================================
struct Koi {
  float x, y, ang, speed, turn, phase;
  RGB body, spot, fin;
};

struct PoolState {
  bool inited = false;
  uint32_t lastMs = 0;
  FastRng rng;
  Koi koi[3];

  void init(uint32_t ms) {
    inited = true;
    lastMs = ms;
    rng.s = (ms ^ 0x9e3779b9U) | 1U;
    koi[0] = {20.0f, 40.0f, -0.4f, 9.2f, 0.0f, 0.0f, {248, 86, 26}, {255, 248, 238}, {255, 165, 95}};
    koi[1] = {48.0f, 26.0f,  2.3f, 7.6f, 0.0f, 2.4f, {252, 198, 42}, {255, 245, 200}, {255, 224, 120}};
    koi[2] = {32.0f, 50.0f, -1.7f, 8.4f, 0.0f, 4.1f, {245, 248, 252}, {235, 58, 36}, {215, 235, 248}};
  }

  static void drawKoi(uint16_t* buf, const Koi& k, float ox, float oy, bool shadow) {
    float cosA = fastCos(k.ang), sinA = fastSin(k.ang);
    float px = -sinA, py = cosA;
    static const float RADS[8] = {1.5f, 2.2f, 2.3f, 1.9f, 1.4f, 1.0f, 0.7f, 1.2f};

    for (int side = -1; side <= 1; side += 2) {
      float flap = fastSin(k.phase * 0.7f + side) * 0.5f;
      float fx = k.x - cosA * 1.5f + px * side * (2.6f + flap) + ox;
      float fy = k.y - sinA * 1.5f + py * side * (2.6f + flap) + oy;
      if (shadow) blendPxF(buf, int(fx + 0.5f), int(fy + 0.5f), 4, 24, 38, 0.26f);
      else blendPxF(buf, int(fx + 0.5f), int(fy + 0.5f), k.fin.r, k.fin.g, k.fin.b, 0.74f);
    }

    for (int s = 0; s < 8; ++s) {
      float dist = s * 1.35f;
      float sway = fastSin(k.phase - s * 0.62f) * (s * 0.26f);
      float sx = k.x - cosA * dist + px * sway + ox;
      float sy = k.y - sinA * dist + py * sway + oy;
      float rad = RADS[s];
      int rCeil = int(ceilf(rad));
      for (int dy = -rCeil; dy <= rCeil; ++dy) {
        for (int dx = -rCeil; dx <= rCeil; ++dx) {
          float d2 = float(dx * dx + dy * dy);
          if (d2 <= (rad + 0.2f) * (rad + 0.2f)) {
            float d = sqrtf(d2);
            int ix = int(sx + dx + 0.5f), iy = int(sy + dy + 0.5f);
            if (shadow) {
              blendPxF(buf, ix, iy, 3, 22, 36, 0.34f * (1.0f - d / (rad + 0.8f)));
            } else {
              bool isTail = (s >= 6);
              bool isSpot = (s == 2 || s == 4);
              RGB col = isTail ? k.fin : (isSpot ? k.spot : k.body);
              float spec = (!isTail && d < rad * 0.55f) ? 32.0f : 0.0f;
              blendPxF(buf, ix, iy, col.r + spec, col.g + spec, col.b + spec, isTail ? 0.76f : 0.96f);
            }
          }
        }
      }
    }
  }
};

static PoolState s_pool;

// ============================================================================
// FACE 24: AURORA BOREALIS + SNOWY MOUNTAIN + LAKE MIRROR + METEORS (极光)
// ============================================================================
struct Meteor {
  float x, y, vx, vy, life;
  bool active;
};

struct AuroraState {
  bool inited = false;
  uint32_t lastMs = 0;
  FastRng rng;
  int8_t mountainY[64];
  Meteor meteors[3];
  float nextMeteor = 2.0f;

  void init(uint32_t ms) {
    inited = true;
    lastMs = ms;
    rng.s = (ms ^ 0x517cc1b7U) | 1U;
    for (int x = 0; x < 64; ++x) {
      float p1 = fmaxf(0.0f, 9.0f - fabsf(float(x) - 13.0f) * 0.78f);
      float p2 = fmaxf(0.0f, 11.0f - fabsf(float(x) - 49.0f) * 0.72f);
      float p3 = fmaxf(0.0f, 5.0f - fabsf(float(x) - 31.0f) * 0.55f);
      float pine = ((x * 7) % 5 == 0) ? 0.7f : 0.0f;
      float m = fmaxf(p1, fmaxf(p2, p3));
      mountainY[x] = int8_t(roundf(43.0f - m - pine));
    }
    for (int i = 0; i < 3; ++i) meteors[i].active = false;
  }

  void spawnMeteor() {
    for (int i = 0; i < 3; ++i) {
      if (!meteors[i].active) {
        meteors[i] = {
          10.0f + rng.f01() * 36.0f,
          3.0f + rng.f01() * 11.0f,
          36.0f + rng.f01() * 18.0f,
          15.0f + rng.f01() * 10.0f,
          1.0f, true
        };
        return;
      }
    }
  }
};

static AuroraState s_aurora;

// ============================================================================
// FACE 25: CYBERPUNK NEON RAIN ALLEY (霓虹巷)
// ============================================================================
struct SteamPuff { float x, y, vy, life; };
struct HoverCar { float x, y, vx; RGB col; };

struct CyberState {
  bool inited = false;
  uint32_t lastMs = 0;
  FastRng rng;
  SteamPuff steam[14];
  HoverCar cars[2];

  void init(uint32_t ms) {
    inited = true;
    lastMs = ms;
    rng.s = (ms ^ 0xc2b2ae35U) | 1U;
    for (int i = 0; i < 14; ++i) {
      steam[i] = {24.0f + rng.f01() * 16.0f, 42.0f + rng.f01() * 18.0f, 5.0f + rng.f01() * 5.0f, rng.f01()};
    }
    cars[0] = {18.0f, 39.0f, 22.0f, {255, 42, 96}};
    cars[1] = {46.0f, 37.0f, -18.0f, {56, 238, 255}};
  }
};

static CyberState s_cyber;

// ============================================================================
// FACE 26: SAKURA WIND & TORII GATE (樱鸟居)
// ============================================================================
struct Petal { float x, y, vx, vy, phase; bool big; };

struct SakuraState {
  bool inited = false;
  uint32_t lastMs = 0;
  FastRng rng;
  Petal petals[34];

  void init(uint32_t ms) {
    inited = true;
    lastMs = ms;
    rng.s = (ms ^ 0x85ebca6bU) | 1U;
    for (int i = 0; i < 34; ++i) {
      petals[i] = {
        rng.f01() * 64.0f,
        rng.f01() * 58.0f,
        -10.0f - rng.f01() * 13.0f,
        4.5f + rng.f01() * 6.5f,
        rng.f01() * 6.28f,
        rng.f01() < 0.35f
      };
    }
  }
};

static SakuraState s_sakura;

} // namespace

// ============================================================================
// RENDERER 23: SUNLIT POOL CAUSTICS + KOI
// ============================================================================
void renderPool(uint16_t* buf, const TimeInfo& ti, uint32_t ms) {
  if (!s_pool.inited) s_pool.init(ms);
  float dt = clampf(float(ms - s_pool.lastMs) * 0.001f, 0.005f, 0.06f);
  s_pool.lastMs = ms;
  float t = float(ms) * 0.001f;

  // Caustic gain from user setting (0=soft, 1=normal, 2=strong)
  float caustGain = (g_faceFx.poolCaustic == 0) ? 0.62f : (g_faceFx.poolCaustic == 2 ? 1.38f : 1.0f);
  // Optional daytime/nighttime linkage: cool moonlight pool at night if enabled & night
  bool nightPool = false;
  if (g_faceFx.poolDayAuto) {
    if (g_rainCtrl.weatherValid) nightPool = !g_rainCtrl.isDay;
    else if (ti.valid) nightPool = (ti.hour < 6 || ti.hour >= 20);
  }
  float tintR = nightPool ? 0.45f : 1.0f;
  float tintG = nightPool ? 0.62f : 1.0f;
  float tintB = nightPool ? 0.85f : 1.0f;

  for (int y = 0; y < 64; ++y) {
    float rx = fastSin(y * 0.18f + t * 1.8f) * 0.85f;
    float v = y * 0.145f;
    float cv1 = fastCos(v * 0.9f - t * 0.85f) * 1.35f;
    for (int x = 0; x < 64; ++x) {
      float ry = fastCos(x * 0.18f - t * 1.5f) * 0.85f;
      float tx = x + rx, ty = y + ry;
      float gx = fmodf(tx + 16.0f, 8.0f);
      float gy = fmodf(ty + 16.0f, 8.0f);
      bool grout = (gx < 0.75f || gy < 0.75f);
      int tileId = (int(floorf(tx * 0.125f)) * 17 + int(floorf(ty * 0.125f)) * 31) & 3;
      float depthShade = 1.0f - (x * 0.002f + y * 0.004f);

      float r = (grout ? 10.0f : (14.0f + tileId * 2.0f)) * depthShade * tintR;
      float g = (grout ? 82.0f : (114.0f + tileId * 4.0f)) * depthShade * tintG;
      float b = (grout ? 116.0f : (156.0f + tileId * 4.0f)) * depthShade * tintB;

      // Dual-layer sunlight caustic web (fast squared pow4)
      float u = (x + rx * 0.5f) * 0.145f;
      float vv = (y + ry * 0.5f) * 0.145f;
      float w1 = fastSin(u + t * 1.25f + cv1);
      float w2 = fastCos(vv * 1.15f - t * 1.05f + fastSin(u * 0.85f + t * 0.9f) * 1.35f);
      float w3 = fastSin((u + vv) * 0.82f - t * 1.35f);
      float r1 = clampf(1.0f - fabsf(w1 + w2) * 0.5f, 0.0f, 1.0f);
      float r2 = clampf(1.0f - fabsf(w2 - w3) * 0.5f, 0.0f, 1.0f);
      float r1q = r1 * r1; r1q *= r1q;
      float r2q = r2 * r2; r2q *= r2q;
      float caust = clampf((r1q + r2q * 0.72f) * caustGain, 0.0f, 1.35f);

      r += caust * 142.0f * tintR;
      g += caust * 184.0f * tintG;
      b += caust * 170.0f * tintB;
      buf[y * 64 + x] = to565(RGB{clampU8(r), clampU8(g), clampU8(b)});
    }
  }

  int koiCount = g_faceFx.poolKoi & 3;
  for (int i = 0; i < koiCount; ++i) {
    Koi& k = s_pool.koi[i];
    k.phase += dt * (k.speed * 0.85f);
    k.turn += (s_pool.rng.f01() - 0.5f) * dt * 2.4f;
    k.turn *= (1.0f - clampf(dt * 1.4f, 0.0f, 0.5f));
    if (k.x < 10.0f || k.x > 54.0f || k.y < 14.0f || k.y > 54.0f) {
      float desired = atan2f(36.0f - k.y, 32.0f - k.x);
      float diff = desired - k.ang;
      while (diff > 3.14159f) diff -= 6.28318f;
      while (diff < -3.14159f) diff += 6.28318f;
      k.ang += diff * dt * 2.2f;
    } else {
      k.ang += k.turn * dt * 2.0f;
    }
    k.x = clampf(k.x + fastCos(k.ang) * k.speed * dt, 4.0f, 60.0f);
    k.y = clampf(k.y + fastSin(k.ang) * k.speed * dt, 8.0f, 60.0f);
  }

  // Pass 1: offset floor shadows (+4, +5)
  for (int i = 0; i < koiCount; ++i) PoolState::drawKoi(buf, s_pool.koi[i], 4.0f, 5.0f, true);
  // Pass 2: koi bodies
  for (int i = 0; i < koiCount; ++i) PoolState::drawKoi(buf, s_pool.koi[i], 0.0f, 0.0f, false);

  drawScenicClock(buf, ti, ms, 17, 8, RGB{252, 255, 255}, 0.55f, true, false);
}

// ============================================================================
// RENDERER 24: AURORA BOREALIS + MOUNTAIN + LAKE MIRROR + METEORS
// ============================================================================
void renderAurora(uint16_t* buf, const TimeInfo& ti, uint32_t ms) {
  if (!s_aurora.inited) s_aurora.init(ms);
  float dt = clampf(float(ms - s_aurora.lastMs) * 0.001f, 0.005f, 0.06f);
  s_aurora.lastMs = ms;
  float t = float(ms) * 0.001f;

  // Update meteors
  if (g_faceFx.auroraMeteor > 0) {
    s_aurora.nextMeteor -= dt;
    if (s_aurora.nextMeteor <= 0.0f) {
      s_aurora.spawnMeteor();
      s_aurora.nextMeteor = (g_faceFx.auroraMeteor == 2)
        ? (1.3f + s_aurora.rng.f01() * 1.8f)
        : (3.8f + s_aurora.rng.f01() * 4.2f);
    }
  }
  for (int i = 0; i < 3; ++i) {
    Meteor& m = s_aurora.meteors[i];
    if (!m.active) continue;
    m.x += m.vx * dt; m.y += m.vy * dt; m.life -= dt * 1.45f;
    if (m.life <= 0.0f || m.x > 66.0f || m.y > 40.0f) m.active = false;
  }

  // Palette selection: 0=Emerald/Violet, 1=Ice-Cyan/Blue, 2=Crimson/Amber-Violet
  uint8_t pal = g_faceFx.auroraPal % 3;
  // Precompute curtain base lines per X (3 curtains)
  float base0[64], base1[64], base2[64];
  for (int x = 0; x < 64; ++x) {
    base0[x] = 26.0f + fastSin(x * 0.085f + t * 0.65f) * 5.2f + fastCos(x * 0.045f - t * 0.45f) * 2.5f;
    base1[x] = 30.0f + fastSin(x * 0.117f - t * 0.90f + 2.1f) * 4.3f + fastCos(x * 0.045f - t * 0.45f + 1.0f) * 2.5f;
    base2[x] = 34.0f + fastSin(x * 0.149f + t * 1.15f + 4.2f) * 3.4f + fastCos(x * 0.045f - t * 0.45f + 2.0f) * 2.5f;
  }

  // Render sky into buf[0..43*64] (also acts as reflection source!)
  uint16_t* skyCache = sharedBgBuf(24);
  for (int y = 0; y < 43; ++y) {
    float yf = float(y) / 43.0f;
    float bgR = 3.0f + yf * 6.0f;
    float bgG = 6.0f + yf * 14.0f;
    float bgB = 18.0f + yf * 20.0f;
    for (int x = 0; x < 64; ++x) {
      float ar = 0.0f, ag = 0.0f, ab = 0.0f;
      float bs[3] = {base0[x], base1[x], base2[x]};
      for (int c = 0; c < 3; ++c) {
        float dy = bs[c] - float(y);
        if (dy > -2.0f && dy < 22.0f) {
          float env = (dy < 0.0f)
            ? (1.0f / (1.0f + dy * dy * 1.1f))
            : (1.0f / (1.0f + dy * (0.19f + c * 0.03f) + dy * dy * 0.012f));
          float ray = 0.62f + 0.38f * fastSin(x * (0.48f + c * 0.15f) + t * (1.6f - c * 0.3f) + dy * 0.12f);
          float inten = env * ray * (0.88f - c * 0.17f);
          float alt = clampf(dy * 0.0625f, 0.0f, 1.0f);
          if (pal == 0) {
            if (c == 2) {
              ar += inten * lerpf(28.0f, 175.0f, alt);
              ag += inten * lerpf(215.0f, 75.0f, alt);
              ab += inten * lerpf(155.0f, 225.0f, alt);
            } else {
              ar += inten * lerpf(20.0f, 130.0f, alt * alt);
              ag += inten * lerpf(245.0f, 90.0f, alt);
              ab += inten * lerpf(120.0f, 218.0f, alt);
            }
          } else if (pal == 1) {
            ar += inten * lerpf(18.0f, 75.0f, alt);
            ag += inten * lerpf(230.0f, 150.0f, alt);
            ab += inten * lerpf(220.0f, 255.0f, alt);
          } else {
            ar += inten * lerpf(245.0f, 165.0f, alt);
            ag += inten * lerpf(62.0f, 110.0f, alt);
            ab += inten * lerpf(115.0f, 235.0f, alt);
          }
        }
      }
      skyCache[y * 64 + x] = to565(RGB{clampU8(bgR + ar), clampU8(bgG + ag), clampU8(bgB + ab)});
    }
  }

  // Add twinkling stars to skyCache
  for (int i = 0; i < 36; ++i) {
    int sx = (i * 19 + 7) % 62 + 1;
    int sy = (i * 11 + 3) % 34 + 1;
    if (sy < s_aurora.mountainY[sx] - 1) {
      float tw = (0.45f + 0.55f * fastSin(t * (1.5f + (i % 5) * 0.5f) + i * 1.3f)) * (0.45f + (i % 4) * 0.18f);
      addPixel(skyCache, sx, sy, 215.0f * tw, 235.0f * tw, 255.0f * tw);
    }
  }

  // Add meteors to skyCache (so they automatically reflect in lake!)
  for (int i = 0; i < 3; ++i) {
    const Meteor& m = s_aurora.meteors[i];
    if (!m.active) continue;
    for (int step = 0; step < 9; ++step) {
      int mx = int(roundf(m.x - m.vx * step * 0.014f));
      int my = int(roundf(m.y - m.vy * step * 0.014f));
      if (mx >= 0 && mx < 64 && my >= 0 && my < 43) {
        float f = (1.0f - step / 9.0f) * m.life;
        addPixel(skyCache, mx, my, 255.0f * f, 245.0f * f, 220.0f * f);
      }
    }
  }

  // Copy sky + snow-rimmed mountains into buf
  for (int y = 0; y < 43; ++y) {
    for (int x = 0; x < 64; ++x) {
      if (y >= s_aurora.mountainY[x]) {
        if (y == s_aurora.mountainY[x] && y < 39) {
          RGB sc = from565(skyCache[(y > 3 ? y - 3 : 0) * 64 + x]);
          buf[y * 64 + x] = to565(RGB{clampU8(24 + sc.r * 0.35f), clampU8(38 + sc.g * 0.42f), clampU8(48 + sc.b * 0.42f)});
        } else {
          buf[y * 64 + x] = to565(RGB{5, 9, 14});
        }
      } else {
        buf[y * 64 + x] = skyCache[y * 64 + x];
      }
    }
  }

  // Lake reflection (or dark snowy meadow when reflection disabled)
  for (int y = 43; y < 64; ++y) {
    int dy = y - 43;
    if (!g_faceFx.auroraReflect) {
      for (int x = 0; x < 64; ++x) {
        float n = hashFloat(x, y, 5);
        buf[y * 64 + x] = to565(RGB{clampU8(10 + n * 10), clampU8(18 + n * 12), clampU8(28 + n * 14)});
      }
      continue;
    }
    int srcY = 42 - int(dy * 1.45f);
    if (srcY < 0) srcY = 0;
    int waveShift = int(roundf(fastSin(dy * 0.95f - t * 3.8f) * (0.8f + dy * 0.07f)));
    float atten = 0.56f - dy * 0.012f;
    float shimmer = 0.88f + 0.12f * fastSin(dy * 1.9f + t * 4.5f);
    for (int x = 0; x < 64; ++x) {
      int sx = x + waveShift;
      if (sx < 0) sx = 0; else if (sx > 63) sx = 63;
      if (srcY >= s_aurora.mountainY[sx]) {
        buf[y * 64 + x] = to565(RGB{4, 8, 13});
      } else {
        RGB sc = from565(skyCache[srcY * 64 + sx]);
        buf[y * 64 + x] = to565(RGB{
          clampU8(sc.r * atten * shimmer),
          clampU8(sc.g * (atten + 0.05f) * shimmer),
          clampU8(sc.b * (atten + 0.06f) * shimmer)
        });
      }
    }
  }
  for (int x = 0; x < 64; ++x) blendPxF(buf, x, 43, 110, 190, 185, 0.25f);

  drawScenicClock(buf, ti, ms, 17, 6, RGB{238, 252, 255}, 0.65f, true, false);
}

// ============================================================================
// RENDERER 25: CYBERPUNK NEON RAIN ALLEY (霓虹巷)
// ============================================================================
void renderCyberAlley(uint16_t* buf, const TimeInfo& ti, uint32_t ms) {
  if (!s_cyber.inited) s_cyber.init(ms);
  float dt = clampf(float(ms - s_cyber.lastMs) * 0.001f, 0.005f, 0.06f);
  s_cyber.lastMs = ms;
  float t = float(ms) * 0.001f;

  // Theme palettes: 0=Cyan+Magenta, 1=Gold+ElectricBlue, 2=ToxicLime+Violet
  uint8_t th = g_faceFx.cyberTheme % 3;
  RGB cLeft  = (th == 0) ? RGB{40, 240, 255}  : (th == 1 ? RGB{255, 198, 45}  : RGB{88, 255, 96});
  RGB cRight = (th == 0) ? RGB{255, 36, 168}  : (th == 1 ? RGB{56, 152, 255}  : RGB{204, 62, 255});
  RGB cClock = (th == 0) ? RGB{170, 252, 255} : (th == 1 ? RGB{255, 242, 186} : RGB{195, 255, 185});

  // Smoggy violet-black sky
  for (int y = 0; y < 44; ++y) {
    float yf = float(y) / 44.0f;
    RGB sky = {clampU8(8 + yf * 18), clampU8(6 + yf * 10), clampU8(22 + yf * 26)};
    uint16_t c565 = to565(sky);
    for (int x = 0; x < 64; ++x) buf[y * 64 + x] = c565;
  }

  // Perspective alley walls with lit apartment windows
  for (int y = 4; y < 44; ++y) {
    int wallL = 14 + (y * 7) / 44;
    int wallR = 50 - (y * 7) / 44;
    for (int x = 0; x < wallL; ++x) {
      bool win = ((x & 3) == 1 && (y % 5) == 1 && (hash3(x, y, 7) & 7) > 3);
      buf[y * 64 + x] = to565(win ? scaleRGB(cLeft, 0.55f) : RGB{10, 10, 18});
    }
    for (int x = wallR; x < 64; ++x) {
      bool win = ((x & 3) == 2 && (y % 5) == 2 && (hash3(x, y, 8) & 7) > 3);
      buf[y * 64 + x] = to565(win ? scaleRGB(cRight, 0.55f) : RGB{10, 10, 18});
    }
  }

  float flick1 = (fastSin(t * 23.0f) > -0.82f) ? 1.0f : 0.28f;
  float flick2 = (fastSin(t * 17.0f + 1.4f) > -0.78f) ? 1.0f : 0.35f;

  // Left vertical neon sign (x=6..11, y=14..32)
  for (int y = 14; y <= 32; ++y) {
    for (int x = 6; x <= 11; ++x) {
      bool lit = (x == 6 || x == 11 || y == 14 || y == 32 || (x >= 8 && x <= 9 && (y & 3) != 0));
      if (lit) {
        buf[y * 64 + x] = to565(scaleRGB(cLeft, flick1));
        addPixel(buf, x + 2, y, cLeft.r * 0.25f * flick1, cLeft.g * 0.25f * flick1, cLeft.b * 0.25f * flick1);
      } else {
        buf[y * 64 + x] = to565(scaleRGB(cLeft, 0.14f));
      }
    }
  }

  // Right vertical neon sign (x=52..57, y=16..34)
  for (int y = 16; y <= 34; ++y) {
    for (int x = 52; x <= 57; ++x) {
      bool lit = (x == 52 || x == 57 || y == 16 || y == 34 || (x >= 54 && x <= 55 && ((y + 1) % 3) != 0));
      if (lit) {
        buf[y * 64 + x] = to565(scaleRGB(cRight, flick2));
        addPixel(buf, x - 2, y, cRight.r * 0.28f * flick2, cRight.g * 0.28f * flick2, cRight.b * 0.28f * flick2);
      } else {
        buf[y * 64 + x] = to565(scaleRGB(cRight, 0.14f));
      }
    }
  }

  // Warm amber street lantern mid-left
  fillRect(buf, 15, 28, 4, 8, RGB{255, 162, 34});

  // Hover-car tail-light trails
  if (g_faceFx.cyberTraffic) {
    for (int i = 0; i < 2; ++i) {
      HoverCar& car = s_cyber.cars[i];
      car.x += car.vx * dt;
      if (car.vx > 0 && car.x > 46.0f) car.x = 18.0f;
      if (car.vx < 0 && car.x < 18.0f) car.x = 46.0f;
      float sgn = car.vx > 0 ? 1.0f : -1.0f;
      for (int k = 0; k < 5; ++k) {
        float f = 1.0f - k * 0.2f;
        addPixel(buf, int(car.x - sgn * k), int(car.y), car.col.r * f, car.col.g * f, car.col.b * f);
      }
    }
  }

  // Wet reflective neon asphalt (y = 44..63)
  for (int y = 44; y < 64; ++y) {
    int dy = y - 44;
    float rip = fastSin(dy * 1.4f + t * 5.2f) * 0.22f + 0.78f;
    int srcY = 43 - dy;
    if (srcY < 12) srcY = 12;
    int shift = int(roundf(fastSin(y * 1.2f - t * 4.0f) * 1.2f));
    for (int x = 0; x < 64; ++x) {
      int sx = x + shift;
      if (sx < 0) sx = 0; else if (sx > 63) sx = 63;
      RGB sc = from565(buf[srcY * 64 + sx]);
      float dl = float(x - 12) / 14.0f;
      float dr = float(x - 52) / 14.0f;
      float wL = (1.0f / (1.0f + dl * dl * 1.4f)) * 0.26f * flick1;
      float wR = (1.0f / (1.0f + dr * dr * 1.4f)) * 0.26f * flick2;
      buf[y * 64 + x] = to565(RGB{
        clampU8((sc.r * 0.48f + cLeft.r * wL + cRight.r * wR) * rip + 8.0f),
        clampU8((sc.g * 0.48f + cLeft.g * wL + cRight.g * wR) * rip + 6.0f),
        clampU8((sc.b * 0.52f + cLeft.b * wL + cRight.b * wR) * rip + 14.0f)
      });
    }
  }

  // Rising alley steam
  if (g_faceFx.cyberTraffic) {
    for (int i = 0; i < 14; ++i) {
      SteamPuff& s = s_cyber.steam[i];
      s.y -= s.vy * dt;
      s.x += fastSin(t * 2.2f + s.y * 0.2f) * 3.5f * dt;
      s.life -= dt * 0.45f;
      if (s.life <= 0.0f || s.y < 32.0f) {
        s.x = 25.0f + s_cyber.rng.f01() * 14.0f;
        s.y = 56.0f + s_cyber.rng.f01() * 6.0f;
        s.life = 0.8f + s_cyber.rng.f01() * 0.5f;
      }
      float a = fastSin(s.life * 3.14159f) * 0.24f;
      blendPxF(buf, int(s.x), int(s.y), 130, 175, 225, a);
      blendPxF(buf, int(s.x) + 1, int(s.y), 180, 120, 210, a * 0.7f);
    }
  }

  // Rain streaks (0=off, 1=drizzle, 2=heavy)
  int rainN = (g_faceFx.cyberRain == 0) ? 0 : (g_faceFx.cyberRain == 2 ? 46 : 22);
  for (int i = 0; i < rainN; ++i) {
    int rx = (i * 17 + int(t * 24.0f)) & 63;
    int ry = (i * 29 + int(t * 78.0f)) & 63;
    addPixel(buf, rx, ry, 36, 86, 108);
    if (g_faceFx.cyberRain == 2) addPixel(buf, (rx + 1) & 63, (ry + 1) & 63, 24, 58, 76);
  }

  drawScenicClock(buf, ti, ms, 17, 6, cClock, 0.82f, true, true);
}

// ============================================================================
// RENDERER 26: SAKURA WIND & TORII GATE (樱鸟居)
// ============================================================================
void renderSakuraTorii(uint16_t* buf, const TimeInfo& ti, uint32_t ms) {
  if (!s_sakura.inited) s_sakura.init(ms);
  float dt = clampf(float(ms - s_sakura.lastMs) * 0.001f, 0.005f, 0.06f);
  s_sakura.lastMs = ms;
  float t = float(ms) * 0.001f;

  // Time-of-day mode: 0=dusk, 1=night sakura, 2=daytime, 3=auto clock
  uint8_t mode = g_faceFx.sakuraTime & 3;
  if (mode == 3) {
    if (!ti.valid) mode = 0;
    else if (ti.hour >= 19 || ti.hour < 5) mode = 1;
    else if (ti.hour >= 8 && ti.hour < 16) mode = 2;
    else mode = 0;
  }

  // Sky gradient (y = 0..51)
  RGB skyTop = (mode == 0) ? RGB{24, 18, 62}   : (mode == 1 ? RGB{8, 12, 34}    : RGB{68, 148, 238});
  RGB skyBot = (mode == 0) ? RGB{242, 118, 112} : (mode == 1 ? RGB{44, 34, 76}   : RGB{186, 224, 250});
  for (int y = 0; y < 52; ++y) {
    float f = float(y) / 51.0f;
    uint16_t c565 = to565(lerpRGB(skyTop, skyBot, f));
    for (int x = 0; x < 64; ++x) buf[y * 64 + x] = c565;
  }

  // Sun (dusk/day) or Full Moon (night)
  if (mode == 0) {
    for (int y = 34; y < 52; ++y) {
      for (int x = 22; x <= 42; ++x) {
        float d = sqrtf(float((x - 32) * (x - 32) + (y - 47) * (y - 47)));
        if (d < 9.5f) blendPxF(buf, x, y, 255, 224, 178, (1.0f - d / 9.5f) * 0.85f);
      }
    }
  } else if (mode == 1) {
    // Twinkling night stars + pale moon
    for (int i = 0; i < 18; ++i) {
      int sx = (i * 23 + 5) % 60 + 2, sy = (i * 11 + 3) % 26 + 2;
      float tw = 0.5f + 0.5f * fastSin(t * 2.5f + i);
      addPixel(buf, sx, sy, 185 * tw, 195 * tw, 240 * tw);
    }
    fillCircleAA(buf, 14.0f, 22.0f, 4.5f, RGB{248, 242, 212});
  }

  // Distant rolling hills
  RGB hillCol = (mode == 0) ? RGB{36, 18, 42} : (mode == 1 ? RGB{14, 12, 28} : RGB{68, 108, 128});
  for (int x = 0; x < 64; ++x) {
    int hill = int(roundf(49.0f - fastSin(x * 0.08f + 0.8f) * 3.5f - fastCos(x * 0.18f) * 1.5f));
    for (int y = hill; y < 52; ++y) buf[y * 64 + x] = to565(hillCol);
  }

  // Classic Vermilion Torii Gate silhouette (centered at x=32, y=28..51)
  RGB toriiHi = (mode == 1) ? RGB{132, 24, 34} : RGB{182, 32, 38};
  RGB toriiLo = (mode == 1) ? RGB{88, 16, 24}  : RGB{128, 20, 26};
  for (int x = 14; x <= 50; ++x) {
    float dx = (float(x) - 32.0f) / 18.0f;
    int curve = int(dx * dx * 2.4f);
    setPixel(buf, x, 30 - curve, RGB{24, 10, 16});
    setPixel(buf, x, 31 - curve, toriiHi);
    setPixel(buf, x, 32 - curve, toriiLo);
  }
  for (int x = 18; x <= 46; ++x) {
    setPixel(buf, x, 36, toriiHi);
    setPixel(buf, x, 37, toriiLo);
  }
  fillRect(buf, 31, 32, 3, 5, RGB{26, 12, 18});
  for (int y = 32; y < 52; ++y) {
    setPixel(buf, 21, y, toriiHi); setPixel(buf, 22, y, toriiLo);
    setPixel(buf, 41, y, toriiHi); setPixel(buf, 42, y, toriiLo);
  }

  // Overhanging Sakura blossom branch in top-right corner
  float windMult = (g_faceFx.sakuraWind == 0) ? 0.55f : (g_faceFx.sakuraWind == 2 ? 2.15f : 1.0f);
  for (int x = 44; x < 64; ++x) {
    int by = int(roundf(14.0f + fastSin(x * 0.16f) * 3.0f));
    setPixel(buf, x, by, RGB{34, 18, 24});
    int sway = int(roundf(fastSin(t * 2.8f + x * 0.2f) * (0.5f + windMult * 0.35f)));
    for (int dy = -4; dy <= 3; ++dy) {
      for (int dx = -2; dx <= 2; ++dx) {
        if ((hash3(x + dx, by + dy, 31) & 15) > 9) {
          blendPxF(buf, x + dx + sway, by + dy, 255, 178, 204, mode == 1 ? 0.68f : 0.88f);
        }
      }
    }
  }

  // Shimmering pond reflection (y = 52..63)
  for (int y = 52; y < 64; ++y) {
    int dy = y - 52;
    int srcY = 51 - dy * 2;
    if (srcY < 26) srcY = 26;
    int wave = int(roundf(fastSin(dy * 1.3f - t * 3.5f) * 1.1f));
    for (int x = 0; x < 64; ++x) {
      int sx = x + wave;
      if (sx < 0) sx = 0; else if (sx > 63) sx = 63;
      RGB sc = from565(buf[srcY * 64 + sx]);
      buf[y * 64 + x] = to565(RGB{clampU8(sc.r * 0.68f), clampU8(sc.g * 0.62f), clampU8(sc.b * 0.72f)});
    }
  }

  // Swirling Sakura petals
  int activePetals = (g_faceFx.sakuraWind == 0) ? 16 : (g_faceFx.sakuraWind == 2 ? 34 : 24);
  for (int i = 0; i < activePetals; ++i) {
    Petal& p = s_sakura.petals[i];
    p.x += p.vx * windMult * dt;
    p.y += (p.vy + fastSin(t * 4.5f + p.phase) * 3.5f) * dt;
    if (p.x < -2.0f || p.y > 62.0f) {
      p.x = 64.0f + s_sakura.rng.f01() * 14.0f;
      p.y = s_sakura.rng.f01() * 44.0f;
    }
    float fl = 0.75f + 0.25f * fastSin(t * 9.0f + p.phase);
    blendPxF(buf, int(p.x), int(p.y), 255, 188 * fl + 45, 214, 0.95f);
    if (p.big) blendPxF(buf, int(p.x) + 1, int(p.y), 255, 152, 188, 0.65f);
  }

  drawScenicClock(buf, ti, ms, 17, 6, RGB{255, 248, 244}, 0.72f, true, false);
}

} // namespace ogfx
