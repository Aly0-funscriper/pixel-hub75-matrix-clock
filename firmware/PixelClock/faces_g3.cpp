#include "original_gfx.h"

namespace ogfx {

namespace {

static uint32_t s_g3Rng = 0x9e3779b9U;

static inline int g3Rand(int lo, int hi) {
  if (hi <= lo) return lo;
  s_g3Rng = s_g3Rng * 1664525U + 1013904223U;
  return lo + int((s_g3Rng >> 8) % uint32_t(hi - lo));
}

// ============================================================================
// Moon (月夜小屋)
// ============================================================================

struct MoonStar {
  uint8_t x;
  uint8_t y;
  float brightness;
  float phase;
  float speed;
  RGB col;
};

static int moonGroundY(int x) {
  float fx = float(x);
  return int(53.0f + sinf(fx * 0.16f) * 2.5f + sinf(1.0f + fx * 0.41f) * 1.5f);
}

static void moonBuildBg(uint16_t* bg, const TimeInfo& t, MoonStar* stars, int* outStarCount) {
  // Sky gradient
  for (int y = 0; y < 64; ++y) {
    float p = powf(float(y) / 46.0f, 1.6f);
    RGB c = lerpRGB(bgr(0x1e0806), bgr(0x481a2a), p);
    for (int x = 0; x < 64; ++x) {
      setPixel(bg, x, y, c);
    }
  }

  // Milky Way band
  for (int y = 0; y < 46; ++y) {
    float fy = float(y) * 1.3f;
    for (int x = 0; x < 64; ++x) {
      float d = fabsf((float(x) + fy) - 58.0f) / 9.0f;
      if (d < 1.0f && hashFloat(x, y, 41) > 0.55f) {
        blendPixel(bg, x, y, bgr(0x8c505a), (1.0f - d) * 0.35f);
      }
    }
  }

  // Moon halo + lunar phase disc
  float phase = lunarPhase(t.year, t.month, t.day);
  float cosP = cosf(phase * 6.28318548f);
  RGB skyAtMoon = from565(bg[10 * 64 + 10]);
  RGB haloCol = lerpRGB(skyAtMoon, bgr(0x967878), 0.12f);
  fillCircleAA(bg, 10.5f, 10.5f, 9.2f, haloCol);

  for (int y = 3; y < 18; ++y) {
    float dy = (float(y) + 0.5f) - 10.5f;
    float dy2 = dy * dy;
    for (int x = 3; x < 18; ++x) {
      float dx = (float(x) + 0.5f) - 10.5f;
      float alpha = 6.7f - sqrtf(dy2 + dx * dx);
      if (alpha > 0.0f) {
        float halfW = sqrtf(fmaxf(38.44f - dy2, 0.01f));
        float nx = dx / halfW;
        bool lit = (phase < 0.5f) ? (nx > cosP) : (nx < -cosP);
        RGB mc;
        if (lit) {
          mc = bgr(0xc8ecf2);
          if (hashFloat(x, y, 51) > 0.78f) {
            mc = bgr(0xa8c6cd);
          }
        } else {
          mc = bgr(0x341e1e);
        }
        blendPixel(bg, x, y, mc, alpha);
      }
    }
  }

  // Generate up to 46 twinkling stars
  int count = 0;
  for (int i = 0; i < 400 && count < 46; ++i) {
    int sx = int(hash3(i, 1, 13) & 63U);
    int sy = int(hash3(i, 2, 13) % 44U);
    float dx = float(sx) - 10.5f;
    float dy = float(sy) - 10.5f;
    bool outsideMoon = (dx * dx + dy * dy >= 100.0f);
    bool outsideText = (uint32_t(sy - 17) > 23U) && (sx < 41 || sy > 15);
    if (outsideMoon && (outsideText || hashFloat(i, 9, 13) <= 0.25f)) {
      float br = 0.35f + hashFloat(i, 3, 13) * 0.65f;
      float tint = hashFloat(i, 4, 13);
      RGB sc;
      if (tint < 0.2f) {
        sc = rgb(255, 225, 190);
      } else if (tint <= 0.8f) {
        sc = rgb(240, 242, 255);
      } else {
        sc = rgb(180, 205, 255);
      }
      MoonStar& s = stars[count++];
      s.x = uint8_t(sx);
      s.y = uint8_t(sy);
      s.brightness = br;
      s.phase = hashFloat(i, 5, 13) * 6.28f;
      s.speed = 1.2f + hashFloat(i, 6, 13) * 2.5f;
      s.col = sc;
    }
  }
  *outStarCount = count;

  // Ground silhouette
  for (int x = 0; x < 64; ++x) {
    for (int y = moonGroundY(x); y < 64; ++y) {
      setPixel(bg, x, y, bgr(0x180b09));
    }
  }

  // Pine trees
  static const int TREES[6][2] = {
    {4, 9}, {9, 7}, {15, 10}, {47, 8}, {53, 10}, {59, 7}
  };
  for (int i = 0; i < 6; ++i) {
    int tx = TREES[i][0];
    int th = TREES[i][1];
    int gy = moonGroundY(tx);
    for (int u = 0; u < th; ++u) {
      int w = (th - u) / 2;
      if (u != 0 && (u % 3) == 0) {
        w += 1;
      }
      for (int dx = -(w / 2); dx <= (w >> 1); ++dx) {
        setPixel(bg, tx + dx, gy - u, bgr(0x100705));
      }
    }
    setPixel(bg, tx, gy + 1, bgr(0x100705));
  }

  // Cabin silhouette at x = 32
  int hy = moonGroundY(32);
  fillRect(bg, 28, hy - 5, 9, 6, bgr(0x160e10));
  for (int rx = 27; rx < 33; ++rx) {
    fillRect(bg, rx, (hy + 21) - rx, 65 - rx * 2, 1, bgr(0x181016));
  }
  fillRect(bg, 34, hy - 11, 2, 3, bgr(0x160e10));
}

// ============================================================================
// Paddy (四季稻田)
// ============================================================================

struct PaddyPal {
  RGB sky[5];
  RGB cloudHi;
  RGB cloudMid;
  RGB cloudLo;
  RGB fieldDark;
  RGB fieldMid;
  RGB fieldLight;
  RGB ridge;
  RGB windHi;
  RGB text;
  RGB textShadow;
};

static const PaddyPal PADDY_PALS[4] = {
  // 0: Spring (05:00 - 10:59)
  {
    {{132, 176, 220}, {160, 196, 230}, {196, 214, 236}, {232, 220, 220}, {248, 214, 196}},
    {255, 246, 240}, {236, 222, 228}, {206, 196, 214},
    {78, 132, 72}, {112, 168, 84}, {150, 196, 104},
    {200, 230, 150}, {196, 232, 160}, {54, 66, 104}, {232, 238, 250}
  },
  // 1: Summer (11:00 - 15:59)
  {
    {{40, 104, 196}, {58, 126, 210}, {82, 150, 222}, {112, 172, 232}, {150, 196, 238}},
    {255, 255, 255}, {226, 236, 250}, {184, 204, 232},
    {46, 104, 46}, {70, 140, 52}, {104, 172, 64},
    {170, 214, 110}, {150, 210, 100}, {255, 255, 255}, {26, 70, 140}
  },
  // 2: Autumn (16:00 - 19:59)
  {
    {{70, 90, 140}, {98, 118, 164}, {150, 130, 160}, {214, 150, 130}, {240, 186, 130}},
    {255, 206, 96}, {200, 170, 160}, {150, 136, 156},
    {74, 88, 40}, {186, 128, 20}, {224, 164, 40},
    {252, 212, 100}, {255, 224, 130}, {255, 240, 210}, {60, 50, 80}
  },
  // 3: Winter (20:00 - 04:59)
  {
    {{10, 16, 40}, {16, 24, 54}, {24, 34, 70}, {34, 46, 86}, {48, 60, 104}},
    {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
    {130, 144, 186}, {176, 188, 222}, {208, 218, 242},
    {236, 242, 255}, {230, 236, 255}, {214, 226, 255}, {6, 10, 30}
  }
};

static const uint8_t PADDY_BAYER4[16] = {
  0, 8, 2, 10,
  12, 4, 14, 6,
  3, 11, 1, 9,
  15, 7, 13, 5
};

static const float PADDY_CLOUDS_0[5][3] = {
  {8.0f, 30.0f, 5.0f},
  {16.0f, 28.0f, 6.0f},
  {26.0f, 30.0f, 4.0f},
  {48.0f, 18.0f, 4.0f},
  {56.0f, 16.0f, 5.0f}
};

static const float PADDY_CLOUDS_1[9][3] = {
  {6.0f, 28.0f, 7.0f},
  {16.0f, 22.0f, 8.0f},
  {27.0f, 26.0f, 7.0f},
  {12.0f, 15.0f, 6.0f},
  {22.0f, 13.0f, 5.0f},
  {44.0f, 17.0f, 6.0f},
  {54.0f, 13.0f, 7.0f},
  {62.0f, 18.0f, 5.0f},
  {50.0f, 8.0f, 4.0f}
};

static const float PADDY_CLOUDS_2[8][3] = {
  {4.0f, 30.0f, 6.0f},
  {13.0f, 26.0f, 7.0f},
  {24.0f, 29.0f, 6.0f},
  {34.0f, 25.0f, 5.0f},
  {44.0f, 20.0f, 6.0f},
  {53.0f, 18.0f, 6.0f},
  {62.0f, 15.0f, 6.0f},
  {18.0f, 20.0f, 4.0f}
};

struct PaddyParticle {
  float x;
  float y;
  float phase;
};

static float paddyRidgeY(int x) {
  float fx = float(x);
  return (36.0f - fx * 0.27f) - sinf(0.5f + fx * 0.09f) * 2.2f + sinf(fx * 0.31f) * 0.8f;
}

static RGB paddyBayerSky(const RGB sky[5], float t, int x, int y) {
  if (t < 0.0f) t = 0.0f;
  else if (t > 1.0f) t = 1.0f;
  float v = t * 4.0f;
  int idx = int(v);
  if (idx >= 4) return sky[4];
  float d = 0.5f + ((v - float(idx)) - 0.5f) * 3.0f;
  if (d >= 0.0f) {
    if (d > 1.0f) d = 1.0f;
    if (float(PADDY_BAYER4[(x & 3) + (y & 3) * 4]) + 0.5f < d * 16.0f) {
      idx += 1;
    }
  }
  return sky[idx];
}

static float paddyNoise(float x, float y, int seed) {
  int ix = int(floorf(x));
  int iy = int(floorf(y));
  float fx = x - float(ix);
  float fy = y - float(iy);
  float ux = fx * fx * (3.0f - fx * 2.0f);
  float uy = fy * fy * (3.0f - fy * 2.0f);
  float v00 = hashFloat(ix, iy, seed);
  float v10 = hashFloat(ix + 1, iy, seed);
  float v01 = hashFloat(ix, iy + 1, seed);
  float v11 = hashFloat(ix + 1, iy + 1, seed);
  return v00 + (v10 - v00) * ux + (v01 - v00) * uy +
         (((v00 - v10) - v01) + v11) * ux * uy;
}

static void paddyDrawClouds(uint16_t* bg, const PaddyPal& pal,
                            const float (*clouds)[3], int count,
                            float baseY, bool rimLight) {
  for (int y = 0; y < 48; ++y) {
    float fy = float(y);
    for (int x = 0; x < 64; ++x) {
      float fx = float(x);
      float minD = 9.0f;
      for (int c = 0; c < count; ++c) {
        float dx = fx - clouds[c][0];
        float dy = fy - clouds[c][1];
        float dist = sqrtf(dx * dx + dy * dy);
        float n = paddyNoise(fx * 0.4f, fy * 0.4f, 3);
        minD = fminf(minD, dist / (clouds[c][2] + n * 1.6f));
      }
      if (minD < 1.0f && fy <= baseY + paddyNoise(fx * 0.3f, 0.0f, 5) * 2.0f) {
        float shade = ((1.0f - minD) * 0.5f + paddyNoise(fx * 0.25f, fy * 0.25f, 9) * 0.6f) -
                      (fy - (baseY - 10.0f)) * 0.04f;
        RGB col = pal.cloudHi;
        if (shade <= 0.62f) {
          col = (shade <= 0.38f) ? pal.cloudLo : pal.cloudMid;
        }
        if (rimLight && minD > 0.7f && fy < baseY - 4.0f && shade > 0.45f) {
          col = pal.cloudHi;
        }
        setPixel(bg, x, y, col);
      }
    }
  }
}

static void paddyBuildBg(uint16_t* bg, uint8_t* fieldMask, int season) {
  const PaddyPal& pal = PADDY_PALS[season];
  memset(fieldMask, 0, 4096);

  // Dithered sky
  for (int y = 0; y < 64; ++y) {
    float fy = float(y) / 40.0f;
    for (int x = 0; x < 64; ++x) {
      setPixel(bg, x, y, paddyBayerSky(pal.sky, fy, x, y));
    }
  }

  // Clouds or winter night stars & crescent moon
  if (season == 0) {
    paddyDrawClouds(bg, pal, PADDY_CLOUDS_0, 5, 32.0f, false);
  } else if (season == 1) {
    paddyDrawClouds(bg, pal, PADDY_CLOUDS_1, 9, 30.0f, false);
  } else if (season == 2) {
    paddyDrawClouds(bg, pal, PADDY_CLOUDS_2, 8, 32.0f, true);
  } else {
    for (int i = 0; i < 46; ++i) {
      int sx = int(hash3(i, 1, 7) & 63U);
      int sy = int(hash3(i, 2, 7) % 26U) + 16;
      setPixel(bg, sx, sy, bgr(0xaa7a6e));
    }
    fillCircleAA(bg, 9.0f, 24.0f, 3.4f, bgr(0xd6e6e8));
    RGB moonCut = paddyBayerSky(pal.sky, 0.575f, 10, 23);
    fillCircleAA(bg, 10.8f, 22.8f, 3.0f, moonCut);
  }

  // Terraced paddy field
  for (int x = 0; x < 64; ++x) {
    float ry = paddyRidgeY(x);
    int y0 = int(ry);
    for (int y = y0; y < 64; ++y) {
      float dy = float(y) - ry;
      float u = dy * 0.6f + float(x) * 0.9f;
      float v = powf(dy + 1.0f, 0.8f) * 0.55f;
      float n1 = paddyNoise(u * 0.07f, v, 21);
      float n2 = paddyNoise(u * 0.2f, v * 2.1f, 22) * 0.35f;
      uint32_t h = hash3(x, int(v), 23);
      float n3 = ((h % 5U) == 0 && (y & 1) != 0) ? 0.12f : 0.0f;
      float val = n1 + n2 + n3;

      RGB col = pal.fieldDark;
      if (val >= 0.55f) {
        col = (val < 0.92f) ? pal.fieldMid : pal.fieldLight;
      }

      if (dy < 1.2f) {
        col = pal.ridge;
      } else if (dy < 3.0f && hashFloat(x, y, 24) > 0.6f) {
        col = pal.fieldLight;
      }

      uint8_t mask = 1;
      if (season == 3) {
        if (val < 0.5f && ((y + x) % 3) == 0) {
          col = bgr(0x685c60);
        }
      } else if (season == 0 && val > 0.8f && val < 0.9f) {
        col = lerpRGB(PADDY_PALS[0].sky[3], bgr(0xfaecdc), 0.4f);
        mask = 2;
      }

      fieldMask[y * 64 + x] = mask;
      setPixel(bg, x, y, col);
    }
  }
}

// ============================================================================
// Quest (勇者斗史莱姆)
// ============================================================================

static const char* const HERO_ATK[12] = {
  "...KKKK.....",
  "..KHHHHK....",
  ".KHHHHhhK...",
  ".KhFFFEFK...",
  ".KRFFFFFK...",
  ".RRKKKKKGWWW",
  "RRKBBBBFKK..",
  "RRKBBBBBK...",
  ".RKbBBBbK...",
  "..KBBKBBK...",
  "..KTK.KTK...",
  "..KK...KK..."
};

static const char* const HERO_WALK1[12] = {
  "...KKKK.....",
  "..KHHHHK.W..",
  ".KHHHHhhKW..",
  ".KhFFFEFKW..",
  ".KRFFFFFKW..",
  ".RRKKKKKGK..",
  "RRKBBBBFKK..",
  "RRKBBBBBK...",
  ".RKbBBBbK...",
  "..KBBKBBK...",
  "..KTK.KTK...",
  "..KK...KK..."
};

static const char* const HERO_WALK2[12] = {
  "............",
  "...KKKK..W..",
  "..KHHHHK.W..",
  ".KHHHHhhKW..",
  ".KhFFFEFKW..",
  ".KRFFFFFKG..",
  "RRRKKKKFKK..",
  "RRKBBBBBK...",
  ".RKbBBBbK...",
  "..KBBBBK....",
  "...KTTK.....",
  "...KKKK....."
};

static const SpritePal HERO_PAL[11] = {
  {'K', {22, 18, 34}},
  {'H', {196, 206, 222}},
  {'h', {120, 130, 156}},
  {'F', {250, 204, 164}},
  {'E', {22, 18, 34}},
  {'B', {64, 116, 236}},
  {'b', {38, 70, 165}},
  {'R', {222, 52, 64}},
  {'W', {238, 242, 255}},
  {'G', {244, 192, 64}},
  {'T', {112, 72, 42}}
};

static const char* const SLIME_1[6] = {
  "........",
  "..KKKK..",
  ".KLSSSSK",
  "KSSKSSKSK",
  "KsSSSSSsK",
  ".KKKKKKK."
};

static const char* const SLIME_2[6] = {
  "..KKKK..",
  ".KLSSSK.",
  "KSSKSKSK",
  "KSSSSSSK",
  "KsSSSSsK",
  ".KKKKKK."
};

static const RGB SLIME_COLS[3][3] = {
  {{80, 210, 90},  {40, 140, 60},  {190, 255, 190}},
  {{80, 150, 250}, {40, 80, 180},  {190, 220, 255}},
  {{245, 110, 90}, {170, 60, 50},  {255, 200, 190}}
};

} // namespace

// ============================================================================
// Public Renderers
// ============================================================================

void renderMoon(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  static MoonStar s_stars[46];
  static int s_starCount = 0;
  static int s_cachedDayKey = -1;
  static bool s_meteorInited = false;
  static bool s_meteorActive = false;
  static uint32_t s_nextMeteorMs = 0;
  static uint32_t s_meteorStartMs = 0;
  static float s_meteorX = 0.0f;
  static float s_meteorY = 0.0f;
  static uint32_t s_seenB = 0;
  static uint32_t s_twinMeteorMs = 0;
  static bool s_twinActive = false;

  bool switched = false;
  uint16_t* bg = sharedBgBuf(9, &switched);
  int dayKey = t.month * 31 + t.day;

  if (!s_meteorInited || switched) {
    s_meteorInited = true;
    s_meteorActive = false;
    s_twinActive = false;
    s_nextMeteorMs = ms + 4000U;
  }

  // B-key interaction: launch dramatic twin shooting star shower + stoke warm cabin chimney glow!
  if (consumeFaceAction(s_seenB, 7)) {
    s_meteorActive = true;
    s_meteorStartMs = ms;
    s_meteorX = 56.0f;
    s_meteorY = 4.0f;
    s_twinActive = true;
    s_twinMeteorMs = ms + 220U;
  }

  if (switched || s_cachedDayKey != dayKey) {
    moonBuildBg(bg, t, s_stars, &s_starCount);
    s_cachedDayKey = dayKey;
  }

  memcpy(buf, bg, 4096 * sizeof(uint16_t));

  float sec = float(ms) / 1000.0f;

  // Twinkling stars
  for (int i = 0; i < s_starCount; ++i) {
    const MoonStar& s = s_stars[i];
    float tw = (0.55f + sinf(s.phase + s.speed * sec) * 0.45f) * s.brightness;
    blendPixel(buf, s.x, s.y, s.col, tw);
  }

  // Soft golden hillside fireflies drifting above meadow
  for (int i = 0; i < 6; ++i) {
    int fx = 6 + i * 10 + int(sinf(sec * 0.9f + float(i) * 1.7f) * 3.5f);
    int fy = moonGroundY(fx) - 3 - int(fabsf(sinf(sec * 1.3f + float(i))) * 4.0f);
    float glow = 0.35f + 0.65f * (0.5f + 0.5f * sinf(sec * 3.2f + float(i) * 2.1f));
    blendPixel(buf, fx, fy, rgb(242, 255, 130), glow * 0.85f);
  }

  // Shooting star / meteor
  if (!s_meteorActive && int32_t(ms - s_nextMeteorMs) >= 0) {
    s_meteorActive = true;
    s_meteorStartMs = ms;
    s_meteorX = float(g3Rand(0, 28) + 34);
    s_meteorY = float(g3Rand(0, 10));
  }
  if (s_meteorActive) {
    float mt = float(ms - s_meteorStartMs) / 1000.0f;
    float fade = 1.0f - mt / 0.7f;
    for (int i = 0; i < 8; ++i) {
      float fi = float(i);
      int mx = int((s_meteorX - mt * 70.0f) + fi * 1.4f);
      int my = int((s_meteorY + mt * 32.0f) - fi * 0.64f);
      blendPixel(buf, mx, my, bgr(0xf0ffff), (1.0f - fi * 0.125f) * fade);
    }
    if (mt > 0.7f) {
      s_meteorActive = false;
      s_nextMeteorMs = ms + 15000U + uint32_t(g3Rand(0, 25000));
    }
  }
  // Twin meteor from B-key shower
  if (s_twinActive && int32_t(ms - s_twinMeteorMs) >= 0) {
    float mt = float(ms - s_twinMeteorMs) / 1000.0f;
    float fade = 1.0f - mt / 0.75f;
    if (fade <= 0.0f) { s_twinActive = false; }
    else {
      for (int i = 0; i < 9; ++i) {
        float fi = float(i);
        int mx = int((46.0f - mt * 64.0f) + fi * 1.3f);
        int my = int((8.0f + mt * 28.0f) - fi * 0.6f);
        blendPixel(buf, mx, my, rgb(255, 232, 168), (1.0f - fi * 0.11f) * fade);
      }
    }
  }

  // Cabin warm window, cozy door light spill & rising chimney smoke puffs!
  int hy = moonGroundY(32);
  bool stoked = s_twinActive || s_meteorActive;
  float flk = (stoked ? 1.0f : 0.85f) + sinf(sec * 7.3f) * 0.15f * sinf(sec * 3.1f);
  RGB winCol = scaleRGB(bgr(0x56baff), flk);
  fillRect(buf, 30, hy - 4, 2, 2, winCol);
  RGB doorCol = scaleRGB(winCol, 0.8f);
  fillRect(buf, 34, hy - 4, 1, 4, doorCol);
  blendPixel(buf, 29, hy - 4, winCol, 0.28f);
  blendPixel(buf, 32, hy - 4, winCol, 0.28f);
  // Warm golden light spilled onto grass outside cabin door
  blendPixel(buf, 33, hy, winCol, 0.35f);
  blendPixel(buf, 34, hy, winCol, 0.45f);
  blendPixel(buf, 35, hy, winCol, 0.30f);
  // Gentle curling chimney smoke puffs
  for (int i = 0; i < 4; ++i) {
    float sp = fmodf(sec * 0.45f + float(i) * 0.25f, 1.0f);
    int sx = 35 + int(sinf(sp * 5.0f + float(i)) * 1.8f + sp * 3.0f);
    int sy = hy - 8 - int(sp * 10.0f);
    blendPixel(buf, sx, sy, rgb(180, 192, 218), (1.0f - sp) * (stoked ? 0.65f : 0.42f));
  }

  // Clock time & date
  char str[16];
  formatTime(str, t.hour, t.minute, true);
  int tw = largeTextWidth(str, 2);
  drawLargeTextShadow(buf, (64 - tw) / 2, 19, str, bgr(0xffe6de), 2, nullptr);

  const char* wd = weekdayStr(t.wday);
  drawSmallTextShadow(buf, 62 - smallTextWidth(wd, 1), 3, wd, bgr(0xd7a096), 1, nullptr);

  sprintf(str, "%02d.%02d", t.month, t.day);
  drawSmallTextShadow(buf, 62 - smallTextWidth(str, 1), 9, str, bgr(0xd7a096), 1, nullptr);
}

void renderPaddy(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  static uint8_t s_fieldMask[4096];
  static PaddyParticle s_particles[26];
  static int s_cachedSeason = -1;
  static bool s_inited = false;
  static uint32_t s_lastMs = 0;
  static uint32_t s_seenB = 0;
  static uint32_t s_gustUntil = 0;
  static int8_t s_seasonOffset = 0;

  bool switched = false;
  uint16_t* bg = sharedBgBuf(12, &switched);

  if (!s_inited || switched) {
    s_inited = true;
    s_lastMs = ms;
    for (int i = 0; i < 26; ++i) {
      s_particles[i].x = float(g3Rand(0, 64));
      s_particles[i].y = float(g3Rand(0, 64));
      s_particles[i].phase = float(g3Rand(0, 628)) / 100.0f;
    }
  }

  // B-key interaction: cycle through Spring/Summer/Autumn/Winter seasons + trigger dramatic wind gust & bird flock!
  if (consumeFaceAction(s_seenB, 10)) {
    s_seasonOffset = int8_t((s_seasonOffset + 1) & 3);
    s_gustUntil = ms + 3200U;
  }
  bool gust = int32_t(s_gustUntil - ms) > 0;

  float dt = fminf(float(ms - s_lastMs) / 1000.0f, 0.1f);
  s_lastMs = ms;

  int h = t.hour;
  int baseSeason = 3;
  if (h >= 5 && h <= 10) baseSeason = 0;
  else if (h >= 11 && h <= 15) baseSeason = 1;
  else if (h >= 16 && h <= 19) baseSeason = 2;
  int season = (baseSeason + s_seasonOffset) & 3;

  if (switched || s_cachedSeason != season) {
    paddyBuildBg(bg, s_fieldMask, season);
    s_cachedSeason = season;
  }

  memcpy(buf, bg, 4096 * sizeof(uint16_t));

  const PaddyPal& pal = PADDY_PALS[season];
  float sec = float(ms) / 1000.0f;
  float windSpd = gust ? 3.8f : 1.8f;
  float windAlpha = (season == 3) ? 0.25f : (gust ? 0.56f : 0.38f);

  // Soft drifting sunlit clouds in upper sky (spring/summer/autumn)
  if (season != 3) {
    RGB clCol = (season == 2) ? rgb(255, 212, 165) : rgb(255, 255, 255);
    for (int i = 0; i < 2; ++i) {
      int cx = int(fmodf(float(i * 34) + sec * (1.8f + float(i)), 80.0f)) - 12;
      int cy = 15 + i * 5;
      blendPixel(buf, cx + 1, cy - 1, clCol, 0.55f);
      blendPixel(buf, cx + 2, cy - 1, clCol, 0.65f);
      blendPixel(buf, cx + 3, cy - 1, clCol, 0.55f);
      for (int dx = 0; dx < 6; ++dx) blendPixel(buf, cx + dx, cy, clCol, 0.65f);
    }
  }

  // Wind waves on paddy & spring water glint
  for (int y = 0; y < 64; ++y) {
    for (int x = 0; x < 64; ++x) {
      uint8_t m = s_fieldMask[y * 64 + x];
      if (m == 1) {
        float ry = paddyRidgeY(x);
        float w1 = sinf(((float(y) - ry) * 0.35f + float(x) * 0.22f) - sec * windSpd);
        float w2 = sinf(float(x) * 0.5f - sec * (windSpd * 0.62f));
        if (w1 + w2 * 0.4f > (gust ? 0.88f : 1.15f)) {
          blendPixel(buf, x, y, pal.windHi, windAlpha);
        }
      } else if (m == 2) {
        if (sinf(sec * 2.0f + float(x) * 0.8f + float(y)) > 0.7f) {
          blendPixel(buf, x, y, rgb(255, 255, 255), 0.5f);
        }
      }
    }
  }

  // Charming tiny red-hat wooden scarecrow on distant ridge (x=52)
  int scY = int(paddyRidgeY(52)) + 1;
  if (scY > 22 && scY < 48) {
    fillRect(buf, 52, scY - 5, 1, 5, rgb(92, 58, 34));
    fillRect(buf, 50, scY - 3, 5, 1, rgb(126, 82, 46));
    fillRect(buf, 51, scY - 6, 3, 1, rgb(212, 62, 48));
    setPixel(buf, 52, scY - 7, rgb(245, 195, 92));
  }

  // Foreground 7 rice stalks (bending further during wind gust!)
  float swayAmp = gust ? 3.2f : 1.5f;
  for (int i = 0; i < 7; ++i) {
    float bx = float((i & 1) * 3 + i * 10 + 3);
    float sway = sinf(sec * (gust ? 3.4f : 1.6f) + float(i) * 0.9f) * swayAmp + (gust ? 1.5f : 0.0f);
    if (season == 2) {
      float tx = bx + sway * 0.5f;
      drawLineAA(buf, bx, 64.0f, tx, 50.0f, 1.0f, bgr(0x287896));
      for (int k = 0; k < 6; ++k) {
        float u = float(k) / 5.0f;
        int gx = int(tx + u * 5.0f + sway * u);
        int gy = int(50.0f + u * u * 7.0f);
        RGB gc = ((k & 1) == 0) ? bgr(0x289cd6) : bgr(0x46bef0);
        fillRect(buf, gx, gy, 2, 1, gc);
      }
      drawLineAA(buf, bx, 60.0f, (bx - 4.0f) + sway, 54.0f, 0.8f, bgr(0x286e78));
    } else if (season == 1) {
      drawLineAA(buf, bx, 64.0f, bx + sway, 46.0f, 1.0f, rgb(60, 130, 50));
      drawLineAA(buf, bx, 62.0f, (bx - 4.0f) + sway * 0.7f, 50.0f, 0.8f, bgr(0x3ca05a));
      drawLineAA(buf, bx + 1.0f, 63.0f, bx + 5.0f + sway * 0.8f, 52.0f, 0.8f, bgr(0x2c6e2e));
    } else if (season == 0) {
      drawLineAA(buf, bx, 64.0f, bx + sway * 0.4f, 57.0f, 0.8f, bgr(0x50b478));
      drawLineAA(buf, bx, 63.0f, bx + 2.0f + sway * 0.4f, 58.0f, 0.7f, bgr(0x64c896));
    } else {
      int ix = int(bx);
      fillRect(buf, ix, 59, 1, 5, bgr(0x5a646e));
      fillRect(buf, ix + 2, 60, 1, 4, bgr(0x545a60));
      fillRect(buf, ix - 1, 58, 5, 1, bgr(0xfff4f0));
    }
  }

  // Seasonal ambient particles (snow / dragonflies / startled bird flock!)
  float birdSpeed = (season == 1 || gust) ? 16.0f : 6.0f;
  int birdCount = gust ? 5 : 2;
  for (int i = 0; i < 26; ++i) {
    PaddyParticle& p = s_particles[i];
    if (season == 3) {
      p.y += float((i & 3) * 2 + (gust ? 9 : 5)) * dt;
      p.x += (sinf(p.phase + sec * 0.8f) * 4.0f + (gust ? 10.0f : 0.0f)) * dt;
      if (p.y > 64.0f) { p.y = -1.0f; p.x = float(g3Rand(0, 64)); }
      if (p.x > 64.0f) p.x -= 64.0f;
      float a = ((i % 3) == 0) ? 1.0f : 0.7f;
      blendPixel(buf, int(p.x), int(p.y), bgr(0xfff0ec), a);
    } else if (season == 2 && i < 4) {
      int dx = int(float((i + 1) * 13) + sinf(p.phase + sec * 0.7f) * 9.0f);
      int dy = int(float(i * 3 + 35) + sinf(p.phase + sec * 1.4f) * 3.0f);
      setPixel(buf, dx, dy, bgr(0x2832d2));
      setPixel(buf, dx + 1, dy, bgr(0x2832d2));
      if (fmodf(float(i) + sec * 9.0f, 1.0f) < 0.5f) blendPixel(buf, dx, dy - 1, bgr(0xdcf0ff), 0.6f);
    } else if (season != 2 && i < birdCount) {
      p.x += birdSpeed * dt;
      if (p.x > 70.0f) { p.x = -6.0f; p.y = float(g3Rand(0, 10) + 17); }
      int wing = (fmodf(p.phase + sec * 2.6f, 1.0f) < 0.5f) ? 1 : 0;
      RGB bc = (season == 0) ? rgb(250, 250, 250) : bgr(0x32221e);
      int bx = int(p.x), by = int(p.y);
      setPixel(buf, bx, by, bc);
      setPixel(buf, bx - 1, by - wing, bc);
      setPixel(buf, bx + 1, by - wing, bc);
    }
  }

  // Winter night twinkling stars
  if (season == 3) {
    float s2 = sec * 2.0f;
    for (int i = 0; i < 46; ++i) {
      if (sinf(s2 + float(i) * 1.7f) > 0.7f) {
        int sx = int(hash3(i, 1, 7) & 63U);
        int sy = int(hash3(i, 2, 7) % 26U) + 16;
        setPixel(buf, sx, sy, bgr(0xffece6));
      }
    }
  }

  // Clock time
  char str[16];
  formatTime(str, t.hour, t.minute, true);
  int tw = largeTextWidth(str, 1);
  drawLargeTextShadow(buf, (64 - tw) / 2, 3, str, pal.text, 1, &pal.textShadow);
}

void renderQuest(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  static bool s_inited = false;
  static uint32_t s_lastMs = 0;
  static uint32_t s_fightStartMs = 0;
  static uint32_t s_nextSpawnMs = 0;
  static float s_mountainScroll = 0.0f;
  static float s_groundScroll = 0.0f;
  static float s_slimeX = 66.0f;
  static uint8_t s_state = 0;
  static uint8_t s_slimeType = 0;
  static int s_gold = 0;
  static uint32_t s_seenB = 0;
  static bool s_waveActive = false;
  static float s_waveX = 0.0f;
  static uint32_t s_waveStartMs = 0;

  if (!s_inited) {
    s_inited = true;
    s_state = 0;
    s_lastMs = ms;
    s_nextSpawnMs = ms + 2500U;
  }

  // B-key interaction: Hero fires a Golden Sword Energy Wave (+ instantly spawns/slays a Golden King Slime for +5G!)
  if (consumeFaceAction(s_seenB, 1)) {
    s_waveActive = true;
    s_waveX = 22.0f;
    s_waveStartMs = ms;
    if (s_state == 0) {
      s_state = 1;
      s_slimeX = 52.0f;
      s_slimeType = 2; // golden bonus slime!
    }
  }

  float dt = fminf(float(ms - s_lastMs) / 1000.0f, 0.1f);
  s_lastMs = ms;

  // Update Hero Golden Energy Wave
  if (s_waveActive) {
    s_waveX += dt * 58.0f;
    if (s_state == 1 && s_waveX >= s_slimeX - 2.0f) {
      s_state = 2;
      s_fightStartMs = ms - 520U; // instant explosion!
      s_gold += 4;                // bonus +5G total!
      s_waveActive = false;
    }
    if (s_waveX > 66.0f) s_waveActive = false;
  }

  // Update quest state machine
  if (s_state != 2) {
    s_mountainScroll += dt * 2.5f;
    s_groundScroll += dt * 12.0f;
    if (s_state == 0 && int32_t(ms - s_nextSpawnMs) >= 0) {
      s_state = 1;
      s_slimeX = 66.0f;
      s_slimeType = uint8_t(g3Rand(0, 3));
    }
    if (s_state == 1) {
      s_slimeX -= dt * 14.0f;
      if (s_slimeX <= 23.0f) {
        s_state = 2;
        s_fightStartMs = ms;
      }
    }
  } else {
    if ((ms - s_fightStartMs) > 900U) {
      s_state = 0;
      s_gold += 1;
      s_nextSpawnMs = ms + 4000U + uint32_t(g3Rand(0, 6000));
    }
  }

  // Sky gradient (daylight cycle)
  Daylight dl = daylight(t.hour * 60 + t.minute);
  for (int y = 0; y < 31; ++y) {
    RGB c = lerpRGB(dl.skyTop, dl.skyBot, float(y) / 30.0f);
    for (int x = 0; x < 64; ++x) setPixel(buf, x, y, c);
  }

  // Drifting pixel clouds during daytime
  if (dl.night < 0.6f) {
    float clDim = 1.0f - dl.night * 0.5f;
    RGB clCol = scaleRGB(rgb(255, 250, 244), clDim);
    for (int i = 0; i < 2; ++i) {
      int cx = 66 - int(fmodf(s_mountainScroll * 0.65f + float(i * 34), 78.0f));
      int cy = 6 + i * 6;
      fillRect(buf, cx + 1, cy, 6, 2, clCol);
      fillRect(buf, cx, cy + 1, 8, 1, clCol);
    }
  }

  // Night stars
  for (int i = 0; i < 14; ++i) {
    int sx = int(hash3(i, 1, 9) & 63U);
    int sy = int(hash3(i, 2, 9) % 20U);
    float a = (0.5f + sinf(float(ms) / 600.0f + float(i)) * 0.5f) * dl.night;
    blendPixel(buf, sx, sy, bgr(0xfff0f0), a);
  }

  // Sun or crescent moon
  if (dl.night < 0.5f) {
    RGB sunCol = lerpRGB(bgr(0xb4f0ff), bgr(0x5aa0ff), dl.warm);
    fillCircleAA(buf, 52.0f, 8.0f, 3.2f, sunCol);
  } else {
    fillCircleAA(buf, 52.0f, 8.0f, 3.0f, bgr(0xd4eaec));
    RGB moonCut = lerpRGB(dl.skyTop, dl.skyBot, 0.25f);
    fillCircleAA(buf, 53.5f, 7.0f, 2.6f, moonCut);
  }

  // Distant scrolling mountains
  RGB mtnCol = lerpRGB(lerpRGB(bgr(0xc8a06e), bgr(0x967896), dl.warm), bgr(0x40221a), dl.night);
  RGB bushCol = lerpRGB(bgr(0x46963c), bgr(0x1e2812), dl.night);
  for (int x = 0; x < 64; ++x) {
    float u = float(x) + s_mountainScroll;
    int mh = int((24.0f - fabsf(sinf(u * 0.07f)) * 4.0f) - sinf(u * 0.19f) * 2.0f);
    for (int y = mh; y < 31; ++y) setPixel(buf, x, y, mtnCol);
  }

  // Grass verge & dirt road (y = 31..40)
  RGB grassCol = lerpRGB(bgr(0x4cb654), bgr(0x1e2e14), dl.night);
  RGB grassHi = scaleRGB(grassCol, 1.2f);
  RGB roadCol = lerpRGB(bgr(0x649cc4), bgr(0x282e38), dl.night);
  for (int y = 31; y < 41; ++y) {
    RGB rowCol = (y <= 35) ? ((y == 31) ? grassHi : grassCol) : roadCol;
    for (int x = 0; x < 64; ++x) setPixel(buf, x, y, rowCol);
  }

  // Scrolling bushes, wildflowers & pebbles
  RGB bushDark = scaleRGB(bushCol, 0.8f);
  RGB roadDark = scaleRGB(roadCol, 0.75f);
  float gMod = fmodf(s_groundScroll, 77.0f);
  for (int k = 70; k < 169; k += 11) {
    int rx = int(float(k) - gMod) % 77;
    setPixel(buf, rx - 6, 33, bushDark);
    setPixel(buf, rx - 5, 32, bushDark);
    setPixel(buf, rx - 4, 33, bushDark);
    if ((k % 22) == 4) setPixel(buf, rx - 5, 31, rgb(255, 224, 92));
    setPixel(buf, rx - 1, 38, roadDark);
  }

  // Hero sprite (shows attack pose during wave cast too!)
  uint32_t fightElapsed = ms - s_fightStartMs;
  const char* const* heroRows = HERO_WALK1;
  if ((s_waveActive && (ms - s_waveStartMs) < 280U) || (s_state == 2 && uint32_t(fightElapsed - 151U) <= 368U)) {
    heroRows = HERO_ATK;
  } else if (s_state != 2) {
    heroRows = ((int(s_groundScroll / 3.0f) & 1) == 0) ? HERO_WALK2 : HERO_WALK1;
  }
  drawSprite(buf, 12, 27, heroRows, 12, HERO_PAL, 11, false);

  // Golden Sword Energy Wave projectile from B key!
  if (s_waveActive) {
    int wx = int(s_waveX);
    for (int dy = -3; dy <= 3; ++dy) {
      int arcX = wx - (dy * dy) / 3;
      setPixel(buf, arcX, 34 + dy, rgb(255, 232, 92));
      blendPixel(buf, arcX - 1, 34 + dy, rgb(255, 138, 36), 0.75f);
      blendPixel(buf, arcX - 2, 34 + dy, rgb(255, 82, 24), 0.42f);
    }
  }

  // Sword slash arc
  if (s_state == 2 && uint32_t(fightElapsed - 201U) < 219U) {
    for (int i = 0; i < 6; ++i) {
      float ang = -1.1f + float(i) * 0.4f;
      int sx = int(cosf(ang) * 6.0f) + 22;
      int sy = int(sinf(ang) * 6.0f) + 32;
      blendPixel(buf, sx, sy, bgr(0xc8faff), 0.9f);
    }
  }

  // Slime enemy & defeat burst + golden coin pop
  if (s_state != 0) {
    const RGB* sc = SLIME_COLS[s_slimeType % 3];
    SpritePal slimePal[4] = {
      {'K', {22, 18, 34}},
      {'S', sc[0]},
      {'s', sc[1]},
      {'L', sc[2]}
    };
    if (s_state == 2 && fightElapsed > 300U && fightElapsed < 520U &&
        (((fightElapsed / 60U) & 1U) != 0)) {
      slimePal[1].col = rgb(255, 255, 255);
      slimePal[2].col = rgb(220, 220, 220);
    }

    if (s_state != 2 || fightElapsed < 520U) {
      uint32_t frame = (s_state != 2) ? ((ms / 250U) & 1U) : 0U;
      drawSprite(buf, int(s_slimeX), 33, frame == 0U ? SLIME_2 : SLIME_1, 6, slimePal, 4, false);
    } else {
      float p = float(fightElapsed - 520U) / 380.0f;
      float fade = 1.0f - p;
      for (int i = 0; i < 8; ++i) {
        float ang = float(i) * 0.785f;
        int px = int(s_slimeX + 4.0f + cosf(ang) * p * 9.0f);
        int py = int(36.0f + sinf(ang) * p * 7.0f);
        blendPixel(buf, px, py, sc[2], fade);
      }
      // Rising spinning golden coin
      int cy = 31 - int(p * 8.0f);
      blendPixel(buf, int(s_slimeX) + 3, cy, rgb(255, 224, 68), fade);
      blendPixel(buf, int(s_slimeX) + 4, cy, rgb(255, 185, 36), fade);
    }
  }

  // Bottom RPG dialog box (y = 41..63) + mini green HP/EXP bar at top-left (x=2, y=2)
  fillRect(buf, 2, 2, 16, 3, rgb(18, 12, 24));
  fillRect(buf, 3, 3, 14, 1, rgb(76, 232, 112));
  fillRect(buf, 0, 41, 64, 23, bgr(0x140808));
  for (int y = 43; y < 62; ++y) {
    RGB c = lerpRGB(bgr(0x963424), bgr(0x50160e), float(y - 43) / 19.0f);
    fillRect(buf, 2, y, 60, 1, c);
  }
  RGB frameCol = bgr(0xfff0f0);
  fillRect(buf, 1, 42, 62, 1, frameCol);
  fillRect(buf, 1, 62, 62, 1, frameCol);
  fillRect(buf, 1, 42, 1, 21, frameCol);
  fillRect(buf, 62, 42, 1, 21, frameCol);

  // Clock time, date & gold counter
  char str[20];
  formatTime(str, t.hour, t.minute, true);
  int tw = largeTextWidth(str, 1);
  drawLargeTextShadow(buf, (64 - tw) / 2, 45, str, rgb(255, 255, 255), 1, nullptr);

  sprintf(str, "%s %02d.%02d", weekdayStr(t.wday), t.month, t.day);
  drawSmallTextShadow(buf, 4, 56, str, bgr(0xffd2c8), 1, nullptr);

  sprintf(str, "%dG", s_gold);
  drawSmallTextShadow(buf, 60 - smallTextWidth(str, 1), 56, str, bgr(0x50d2ff), 1, nullptr);

  if (((ms / 500U) & 1U) != 0) {
    buf[50 * 64 + 57] = 0xffff;
    buf[50 * 64 + 58] = 0xffff;
    buf[51 * 64 + 57] = 0xffff;
  }
}

} // namespace ogfx
