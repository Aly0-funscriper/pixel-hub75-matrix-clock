#include "original_gfx.h"

namespace ogfx {

RainControl g_rainCtrl;

namespace {

struct NrRng {
  uint32_t s = 0x2468ace1U;
  uint32_t next() {
    uint32_t x = s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s = x;
    return x;
  }
  float f01() { return static_cast<float>(next() & 0xffffU) / 65535.0f; }
};

struct NrDrop {
  uint8_t layer;
  float x, y, vx, vy, len, groundY, alpha;
};

struct NrRipple {
  float x, y, r, maxR, life, strength;
};

struct NrSplash {
  float x, y, vx, vy, life;
};

struct NrDrip {
  float x, y, vy;
};

struct NrBuilding {
  int x, w, top;
  RGB col;
};

struct NrWindow {
  uint8_t x, y;
  bool warm;
  float phase;
};

static inline void addPixel(uint16_t* buf, int x, int y, float r, float g, float b, float a) {
  if (static_cast<unsigned>(x) >= 64U || static_cast<unsigned>(y) >= 64U || a <= 0.0f) return;
  if (a > 1.0f) a = 1.0f;
  RGB cur = from565(buf[y * 64 + x]);
  RGB out{
    clampU8(static_cast<float>(cur.r) + r * a),
    clampU8(static_cast<float>(cur.g) + g * a),
    clampU8(static_cast<float>(cur.b) + b * a)
  };
  buf[y * 64 + x] = to565(out);
}

static inline void blendPixelF(uint16_t* buf, int x, int y, float r, float g, float b, float a) {
  if (static_cast<unsigned>(x) >= 64U || static_cast<unsigned>(y) >= 64U || a <= 0.0f) return;
  if (a > 1.0f) a = 1.0f;
  RGB cur = from565(buf[y * 64 + x]);
  RGB out{
    clampU8(cur.r + (r - cur.r) * a),
    clampU8(cur.g + (g - cur.g) * a),
    clampU8(cur.b + (b - cur.b) * a)
  };
  buf[y * 64 + x] = to565(out);
}

static const NrBuilding NR_BUILDINGS[7] = {
  { 0,  9, 31, {14, 19, 30}},
  { 8,  8, 25, {18, 24, 38}},
  {15, 11, 34, {13, 18, 28}},
  {25,  9, 28, {16, 22, 35}},
  {33, 10, 35, {12, 16, 26}},
  {42,  9, 27, {17, 23, 36}},
  {50, 14, 30, {14, 19, 31}},
};

struct NightRainState {
  bool inited = false;
  uint32_t lastMs = 0;
  NrRng rng;

  // Precomputed volumetric light LUTs (0..255) for fast 25fps rendering
  uint8_t lampLut[56][64];
  uint8_t neonLut[56][64];

  NrWindow windows[48];
  int winCount = 0;

  static constexpr int MAX_DROPS = 116;
  static constexpr int MAX_RIPPLES = 24;
  static constexpr int MAX_SPLASHES = 40;
  static constexpr int MAX_DRIPS = 4;

  NrDrop drops[MAX_DROPS];
  NrRipple ripples[MAX_RIPPLES];
  int rippleCount = 0;
  NrSplash splashes[MAX_SPLASHES];
  int splashCount = 0;
  NrDrip drips[MAX_DRIPS];
  int dripCount = 0;

  uint32_t lastBoltNonce = 0;
  bool boltActive = false;
  float boltTimerMs = 0.0f;
  float nextBoltMs = 9500.0f;
  float flash = 0.0f;

  void spawnDrop(NrDrop& d, uint8_t layer, bool randomY, uint8_t level, float windSlant) {
    static const float SPEED_SCALES[4] = {0.62f, 0.76f, 1.02f, 1.38f};
    float speedScale = SPEED_SCALES[level < 4 ? level : 2];
    float baseVy = (layer == 0) ? 18.0f : ((layer == 1) ? 35.0f : 58.0f);
    d.layer = layer;
    d.vy = baseVy * speedScale * (0.85f + rng.f01() * 0.35f);
    d.vx = d.vy * windSlant * (0.85f + rng.f01() * 0.30f);
    d.x = rng.f01() * 88.0f - 4.0f;
    d.y = randomY ? (rng.f01() * 58.0f) : (-rng.f01() * 10.0f);
    d.len = (layer == 0) ? 1.8f : ((layer == 1) ? 3.2f : 5.0f);
    d.groundY = (layer == 0) ? (48.0f + rng.f01() * 4.0f)
              : ((layer == 1) ? (49.0f + rng.f01() * 9.0f)
                              : (51.0f + rng.f01() * 11.0f));
    d.alpha = (layer == 0) ? 0.25f : ((layer == 1) ? 0.52f : 0.88f);
  }

  void addRipple(float x, float y, float strength) {
    if (rippleCount >= MAX_RIPPLES) {
      memmove(ripples, ripples + 1, sizeof(NrRipple) * (MAX_RIPPLES - 1));
      rippleCount = MAX_RIPPLES - 1;
    }
    NrRipple& r = ripples[rippleCount++];
    r.x = x;
    r.y = y;
    r.r = 0.4f;
    r.maxR = 2.2f + strength * 3.0f + rng.f01() * 1.4f;
    r.life = 1.0f;
    r.strength = strength;
  }

  void addSplash(float x, float y, float strength) {
    int n = (strength > 0.7f) ? 3 : 2;
    for (int i = 0; i < n; ++i) {
      if (splashCount >= MAX_SPLASHES) {
        memmove(splashes, splashes + 1, sizeof(NrSplash) * (MAX_SPLASHES - 1));
        splashCount = MAX_SPLASHES - 1;
      }
      NrSplash& sp = splashes[splashCount++];
      sp.x = x;
      sp.y = y - 0.3f;
      sp.vx = (rng.f01() - 0.5f) * (12.0f + strength * 12.0f);
      sp.vy = -(10.0f + rng.f01() * 14.0f * strength);
      sp.life = 1.0f;
    }
  }

  void init(uint32_t ms) {
    inited = true;
    lastMs = ms;
    rng.s = (ms ^ 0x9e3779b9U) | 1U;

    // Precompute volumetric streetlamp cone (lamp head at 11.2, 25) & right neon mist (53.5, 41)
    for (int y = 0; y < 56; ++y) {
      for (int x = 0; x < 64; ++x) {
        float lc = 0.0f;
        if (y >= 24 && y <= 54) {
          float dy = static_cast<float>(y) - 25.0f;
          float halfW = 1.6f + dy * 0.56f;
          float dx = fabsf(static_cast<float>(x) - 11.2f);
          if (dx < halfW) {
            float radial = 1.0f - dx / halfW;
            float atten = fmaxf(0.0f, 1.0f - dy / 31.0f);
            lc = radial * radial * (0.28f + 0.72f * atten);
          }
        }
        lampLut[y][x] = clampU8(lc * 255.0f);

        float ndx = static_cast<float>(x) - 53.5f;
        float ndy = static_cast<float>(y) - 41.0f;
        float ng = expf(-(ndx * ndx * 0.14f + ndy * ndy * 0.18f));
        neonLut[y][x] = clampU8(ng * 255.0f);
      }
    }

    // Populate city apartment windows deterministically
    winCount = 0;
    for (int i = 0; i < 7; ++i) {
      const NrBuilding& b = NR_BUILDINGS[i];
      for (int wy = b.top + 3; wy < 46 && winCount < 48; wy += 3) {
        for (int wx = b.x + 2; wx < b.x + b.w - 2 && winCount < 48; wx += 2) {
          float h = hashFloat(wx, wy, 41);
          if (h < 0.28f) {
            windows[winCount++] = {
              static_cast<uint8_t>(wx),
              static_cast<uint8_t>(wy),
              h < 0.21f,
              h * 25.0f
            };
          }
        }
      }
    }

    // Spawn 3-layer parallax rain pool (interleaved layers so activeCount scales all 3 depths cleanly!)
    for (int i = 0; i < MAX_DROPS; ++i) {
      int m = i % 10;
      uint8_t layer = (m < 4) ? 0 : ((m < 8) ? 1 : 2);
      spawnDrop(drops[i], layer, true, 2, -0.22f);
    }
    lastBoltNonce = g_rainCtrl.boltNonce;
    rippleCount = 0;
    splashCount = 0;
    dripCount = 0;
    boltActive = false;
    boltTimerMs = 0.0f;
    nextBoltMs = 8000.0f;
    flash = 0.0f;
  }

  inline float lampAt(int x, int y) const {
    if (static_cast<unsigned>(x) >= 64U || static_cast<unsigned>(y) >= 56U) return 0.0f;
    return static_cast<float>(lampLut[y][x]) * (1.0f / 255.0f);
  }
  inline float neonAt(int x, int y) const {
    if (static_cast<unsigned>(x) >= 64U || static_cast<unsigned>(y) >= 56U) return 0.0f;
    return static_cast<float>(neonLut[y][x]) * (1.0f / 255.0f);
  }
};

static NightRainState g_nr;

} // namespace

void renderNightRain(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  if (!g_nr.inited) g_nr.init(ms);
  float dt = static_cast<float>(ms - g_nr.lastMs) * 0.001f;
  if (dt < 0.0f || dt > 0.12f) dt = 0.04f;
  g_nr.lastMs = ms;

  float nowSec = static_cast<float>(ms) * 0.001f;
  uint8_t level = 2;
  bool storm = false;
  resolveRainParams(level, storm);

  // Active drop count per level (0=sparse mist, 1=light, 2=medium, 3=heavy storm)
  static const int ACTIVE_COUNTS[4] = {24, 48, 84, NightRainState::MAX_DROPS};
  int activeDrops = ACTIVE_COUNTS[level < 4 ? level : 2];

  // Wind slant: linked to live Open-Meteo windSpeed in Auto mode, or preset slant in manual mode
  static const float PRESET_WIND[4] = {-0.08f, -0.11f, -0.22f, -0.38f};
  float windSlant = PRESET_WIND[level < 4 ? level : 2];
  if (g_rainCtrl.mode == 0 && g_rainCtrl.weatherValid) {
    float wNorm = fminf(1.0f, fmaxf(0.0f, static_cast<float>(g_rainCtrl.windSpeed) / 36.0f));
    windSlant = -(0.08f + wNorm * 0.34f);
  }

  // Double-flicker lightning schedule (respects g_rainCtrl.lightning + manual boltNonce!)
  if (g_rainCtrl.boltNonce != g_nr.lastBoltNonce) {
    g_nr.lastBoltNonce = g_rainCtrl.boltNonce;
    if (g_rainCtrl.lightning) { g_nr.boltActive = true; g_nr.boltTimerMs = 0.0f; }
  }
  if (!g_rainCtrl.lightning) {
    g_nr.boltActive = false;
    g_nr.flash = 0.0f;
  } else {
    if (!g_nr.boltActive && (storm || level >= 2)) {
      g_nr.nextBoltMs -= dt * 1000.0f;
      if (g_nr.nextBoltMs <= 0.0f) {
        g_nr.boltActive = true;
        g_nr.boltTimerMs = 0.0f;
        g_nr.nextBoltMs = storm ? (4200.0f + g_nr.rng.f01() * 5200.0f)
                                : (13000.0f + g_nr.rng.f01() * 11000.0f);
      }
    }
    if (g_nr.boltActive) {
      g_nr.boltTimerMs += dt * 1000.0f;
      float bt = g_nr.boltTimerMs;
      if (bt < 45.0f) g_nr.flash = 0.95f;
      else if (bt < 110.0f) g_nr.flash = 0.20f;
      else if (bt < 175.0f) g_nr.flash = 1.00f;
      else if (bt < 480.0f) g_nr.flash = expf(-(bt - 175.0f) / 95.0f);
      else { g_nr.flash = 0.0f; g_nr.boltActive = false; }
    } else {
      g_nr.flash = 0.0f;
    }
  }
  const float flash = g_nr.flash;

  // Update rain particles
  for (int i = 0; i < activeDrops; ++i) {
    NrDrop& d = g_nr.drops[i];
    d.x += d.vx * dt;
    d.y += d.vy * dt;

    // Raindrop bounce off top of floating clock digits (x in [16..47], y ~ 5)
    if (d.layer >= 1 && d.y >= 4.5f && d.y <= 6.2f && d.x >= 16.0f && d.x <= 47.0f && g_nr.rng.f01() < 0.07f) {
      g_nr.addSplash(d.x, 5.0f, 0.45f);
      if (g_nr.dripCount < NightRainState::MAX_DRIPS && g_nr.rng.f01() < 0.25f) {
        g_nr.drips[g_nr.dripCount++] = {d.x, 15.0f, 6.0f};
      }
      g_nr.spawnDrop(d, d.layer, false, level, windSlant);
      continue;
    }

    if (d.y >= d.groundY) {
      if (d.layer >= 1) {
        g_nr.addRipple(d.x, d.groundY, (d.layer == 2) ? 0.95f : 0.48f);
        if (d.layer == 2 || g_nr.rng.f01() < 0.35f) {
          g_nr.addSplash(d.x, d.groundY, (d.layer == 2) ? 0.90f : 0.45f);
        }
      }
      g_nr.spawnDrop(d, d.layer, false, level, windSlant);
    } else if (d.x < -10.0f) {
      d.x += 80.0f;
    }
  }

  // Update puddle ripples
  for (int i = g_nr.rippleCount - 1; i >= 0; --i) {
    NrRipple& rp = g_nr.ripples[i];
    rp.r += dt * (4.2f + rp.strength * 2.2f);
    rp.life = 1.0f - rp.r / rp.maxR;
    if (rp.life <= 0.02f) {
      g_nr.ripples[i] = g_nr.ripples[--g_nr.rippleCount];
    }
  }

  // Update splashes
  for (int i = g_nr.splashCount - 1; i >= 0; --i) {
    NrSplash& sp = g_nr.splashes[i];
    sp.x += sp.vx * dt;
    sp.y += sp.vy * dt;
    sp.vy += 88.0f * dt;
    sp.life -= dt * 4.2f;
    if (sp.life <= 0.0f) {
      g_nr.splashes[i] = g_nr.splashes[--g_nr.splashCount];
    }
  }

  // Update clock-digit drips
  for (int i = g_nr.dripCount - 1; i >= 0; --i) {
    NrDrip& dd = g_nr.drips[i];
    dd.y += dd.vy * dt;
    dd.vy += 45.0f * dt;
    if (dd.y >= 50.0f) {
      g_nr.addRipple(dd.x, 50.0f, 0.55f);
      g_nr.drips[i] = g_nr.drips[--g_nr.dripCount];
    }
  }

  // 1. Stormy night sky with drifting rain clouds (y = 0..48)
  for (int y = 0; y < 49; ++y) {
    float ty = static_cast<float>(y) / 48.0f;
    float br = 7.0f + ty * 15.0f;
    float bg = 11.0f + ty * 19.0f;
    float bb = 22.0f + ty * 24.0f;
    float skyF = flash * (1.0f - ty * 0.35f);
    float yCloudFade = (y < 28) ? (1.0f - static_cast<float>(y) / 28.0f) : 0.0f;
    uint16_t* row = buf + y * 64;
    for (int x = 0; x < 64; ++x) {
      float cr = br + skyF * 75.0f;
      float cg = bg + skyF * 88.0f;
      float cb = bb + skyF * 118.0f;
      if (yCloudFade > 0.0f) {
        float wave = sinf((x + nowSec * 1.8f) * 0.14f) * 0.5f +
                     cosf((x + nowSec * 0.9f) * 0.24f + y * 0.22f) * 0.5f;
        float cloud = (wave + 0.25f) * yCloudFade;
        if (cloud > 0.0f) {
          if (cloud > 1.0f) cloud = 1.0f;
          cr += cloud * (5.0f + flash * 95.0f);
          cg += cloud * (7.0f + flash * 105.0f);
          cb += cloud * (14.0f + flash * 135.0f);
        }
      }
      row[x] = to565(RGB{clampU8(cr), clampU8(cg), clampU8(cb)});
    }
  }

  // 2. City skyline silhouette
  for (int i = 0; i < 7; ++i) {
    const NrBuilding& b = NR_BUILDINGS[i];
    fillRect(buf, b.x, b.top, b.w, 49 - b.top, b.col);
    if (flash > 0.05f) {
      RGB rim{
        clampU8(b.col.r + flash * 20.0f),
        clampU8(b.col.g + flash * 24.0f),
        clampU8(b.col.b + flash * 28.0f)
      };
      fillRect(buf, b.x, b.top, b.w, 1, rim);
    }
  }

  // 3. Softly glowing apartment windows & cyan/magenta right shop sign
  for (int i = 0; i < g_nr.winCount; ++i) {
    const NrWindow& w = g_nr.windows[i];
    float flick = 0.88f + 0.12f * sinf(nowSec * 1.5f + w.phase);
    RGB c = w.warm
      ? RGB{clampU8(195.0f * flick), clampU8(138.0f * flick), clampU8(62.0f * flick)}
      : RGB{clampU8(85.0f * flick),  clampU8(150.0f * flick), clampU8(195.0f * flick)};
    setPixel(buf, w.x, w.y, c);
  }
  float np = 0.88f + 0.12f * sinf(nowSec * 4.2f);
  fillRect(buf, 51, 41, 6, 1, RGB{clampU8(35.0f * np), clampU8(185.0f * np), clampU8(225.0f * np)});
  RGB pink{clampU8(230.0f * np), clampU8(75.0f * np), clampU8(145.0f * np)};
  setPixel(buf, 52, 40, pink);
  setPixel(buf, 55, 40, pink);

  // 4. Streetlamp post + warm lamp head
  fillRect(buf, 9, 25, 1, 24, RGB{28, 32, 40});
  setPixel(buf, 10, 25, RGB{36, 40, 48});
  setPixel(buf, 11, 25, RGB{255, 225, 145});
  setPixel(buf, 12, 25, RGB{255, 200, 110});

  // 5. Volumetric warm streetlamp cone + neon mist halo (from precomputed LUT!)
  for (int y = 23; y < 49; ++y) {
    for (int x = 0; x < 64; ++x) {
      float lc = g_nr.lampAt(x, y);
      if (lc > 0.01f) addPixel(buf, x, y, 255.0f, 185.0f, 88.0f, lc * 0.34f);
      float ng = g_nr.neonAt(x, y);
      if (ng > 0.02f) addPixel(buf, x, y, 45.0f, 175.0f, 220.0f, ng * 0.22f);
    }
  }

  // 6. Wet reflective asphalt street (y = 49..63) with mirrored reflections & live ripple distortion
  for (int y = 49; y < 64; ++y) {
    int dy = y - 49;
    int srcY = 48 - static_cast<int>(dy * 1.45f);
    if (srcY < 10) srcY = 10;
    float fade = 0.56f - (static_cast<float>(dy) / 16.0f) * 0.22f;
    for (int x = 0; x < 64; ++x) {
      int rx = x;
      float rippleGlint = 0.0f;
      for (int i = 0; i < g_nr.rippleCount; ++i) {
        const NrRipple& rp = g_nr.ripples[i];
        float ddx = static_cast<float>(x) - rp.x;
        float ddy = (static_cast<float>(y) - rp.y) * 2.4f;
        float dist = sqrtf(ddx * ddx + ddy * ddy);
        float ring = fabsf(dist - rp.r);
        if (ring < 0.85f) {
          float k = (1.0f - ring / 0.85f) * rp.life;
          rx += static_cast<int>((ddx / (dist + 0.1f)) * k * 1.4f);
          rippleGlint += k * rp.strength;
        }
      }
      if (rx < 0) rx = 0; else if (rx > 63) rx = 63;
      RGB ref = from565(buf[srcY * 64 + rx]);
      float rr = 6.0f + ref.r * fade;
      float gg = 9.0f + ref.g * fade;
      float bb = 16.0f + ref.b * fade;

      float ldx = fabsf(static_cast<float>(x) - 11.5f);
      if (ldx < 7.0f) {
        float spec = expf(-(ldx * ldx) / (5.0f + dy * 0.9f)) * (0.42f - dy * 0.015f);
        rr += 255.0f * spec;
        gg += 180.0f * spec;
        bb += 82.0f * spec;
      }
      float ndx = fabsf(static_cast<float>(x) - 53.5f);
      if (ndx < 6.0f) {
        float nspec = expf(-(ndx * ndx) / (4.0f + dy * 0.7f)) * (0.28f - dy * 0.01f);
        rr += 55.0f * nspec;
        gg += 180.0f * nspec;
        bb += 225.0f * nspec;
      }
      if (rippleGlint > 0.02f) {
        float wdx = (static_cast<float>(x) - 11.5f) / 11.0f;
        float warmMix = expf(-(wdx * wdx));
        float gr = (130.0f + 125.0f * warmMix) + flash * 120.0f;
        float ggc = (175.0f + 50.0f * warmMix) + flash * 120.0f;
        float gb = (225.0f - 60.0f * warmMix) + flash * 120.0f;
        rr += gr * rippleGlint * 0.45f;
        gg += ggc * rippleGlint * 0.45f;
        bb += gb * rippleGlint * 0.45f;
      }
      buf[y * 64 + x] = to565(RGB{clampU8(rr), clampU8(gg), clampU8(bb)});
    }
  }
  for (int x = 0; x < 64; ++x) blendPixel(buf, x, 48, RGB{22, 30, 44}, 0.45f);

  // 7. Crisp floating clock digits (HH:MM) + subtle date (MM.DD)
  char timeStr[8];
  if (t.valid) sprintf(timeStr, "%02d:%02d", t.hour, t.minute);
  else strcpy(timeStr, "--:--");
  RGB shadowCol{4, 8, 16};
  int tx = (64 - largeTextWidth(timeStr, 1)) / 2;
  drawLargeTextShadow(buf, tx, 5, timeStr, RGB{232, 244, 255}, 1, &shadowCol);
  if (t.valid && (ms % 1000U) >= 550U) {
    // Gently dim the colon without shifting digit layout
    int cx = tx + 14;
    for (int ry = 7; ry <= 13; ++ry) {
      for (int rx = cx; rx <= cx + 2; ++rx) {
        blendPixel(buf, rx, ry, RGB{32, 48, 72}, 0.65f);
      }
    }
  }

  if (t.valid) {
    char dateStr[12];
    sprintf(dateStr, "%02d.%02d", t.month, t.day);
    int dx = (64 - smallTextWidth(dateStr, 1)) / 2;
    drawSmallTextShadow(buf, dx, 17, dateStr, RGB{140, 195, 230}, 1, &shadowCol);
  }

  // 8. Foreground 3-layer wind-slanted rain streaks picking up streetlamp, neon & lightning!
  for (int i = 0; i < activeDrops; ++i) {
    const NrDrop& d = g_nr.drops[i];
    int steps = static_cast<int>(ceilf(d.len * 1.4f));
    if (steps < 1) steps = 1;
    for (int s = 0; s <= steps; ++s) {
      float frac = static_cast<float>(s) / static_cast<float>(steps);
      float px = d.x - d.vx * 0.032f * d.len * frac;
      float py = d.y - d.vy * 0.032f * d.len * frac;
      int ix = static_cast<int>(floorf(px));
      int iy = static_cast<int>(floorf(py));
      if (static_cast<unsigned>(ix) >= 64U || static_cast<unsigned>(iy) >= 64U) continue;
      if (static_cast<float>(iy) > d.groundY) continue;

      float tailFade = 1.0f - frac * 0.82f;
      float lc = g_nr.lampAt(ix, iy);
      float ng = g_nr.neonAt(ix, iy);
      float r = 128.0f + lc * 145.0f + ng * 20.0f + flash * 120.0f;
      float g = 165.0f + lc * 75.0f  + ng * 85.0f + flash * 125.0f;
      float b = 215.0f - lc * 30.0f  + ng * 60.0f + flash * 90.0f;
      float a = d.alpha * tailFade * (1.0f + lc * 1.15f + ng * 0.45f + flash * 0.85f) * 0.72f;
      addPixel(buf, ix, iy, r, g, b, a);
    }
  }

  // 9. Micro-splashes & clock-digit drips
  for (int i = 0; i < g_nr.splashCount; ++i) {
    const NrSplash& sp = g_nr.splashes[i];
    int ix = static_cast<int>(roundf(sp.x));
    int iy = static_cast<int>(roundf(sp.y));
    float lc = g_nr.lampAt(ix, iy);
    addPixel(buf, ix, iy,
             170.0f + lc * 85.0f + flash * 80.0f,
             205.0f + lc * 40.0f + flash * 80.0f,
             240.0f - lc * 25.0f + flash * 60.0f,
             sp.life * 0.85f);
  }
  for (int i = 0; i < g_nr.dripCount; ++i) {
    const NrDrip& dd = g_nr.drips[i];
    addPixel(buf, static_cast<int>(roundf(dd.x)), static_cast<int>(roundf(dd.y)), 185.0f, 225.0f, 255.0f, 0.75f);
  }
}

} // namespace ogfx
