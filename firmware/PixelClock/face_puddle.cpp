#include "original_gfx.h"

namespace ogfx {
namespace {

struct PdRng {
  uint32_t s = 0x51a7b3c9U;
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

struct PdSplash {
  uint8_t x, y;
  uint8_t life; // 0..255
  bool onWater;
};

struct PdStreak {
  float x, y, tx, ty, t;
};

struct PuddleState {
  bool inited = false;
  bool skyBuiltForDay = false;
  uint32_t lastMs = 0;
  uint32_t lastBoltNonce = 0;
  PdRng rng;

  // Compact static buffers (~44 KB total, zero heap alloc)
  uint8_t depth[4096];      // 0 = dry/damp concrete, 1..255 = puddle water depth
  uint16_t concrete[4096];  // Textured wet concrete + seam + fallen leaf
  uint16_t skyRef[4096];    // Reflected overcast sky + lamp/neon bokeh + branch silhouette
  int16_t hCurr[4096];      // 2D wave heightfield (fixed-point, scaled x16)
  int16_t hPrev[4096];
  int16_t hNext[4096];
  uint8_t clockMask[4096];  // 0=none, 1=shadow, 2=digit, 3=date

  static constexpr int MAX_SPLASH = 24;
  static constexpr int MAX_STREAK = 12;
  PdSplash splashes[MAX_SPLASH];
  int splashCount = 0;
  PdStreak streaks[MAX_STREAK];
  int streakCount = 0;

  float dropAcc = 0.0f;
  bool boltActive = false;
  float boltTimerMs = 0.0f;
  float nextBoltMs = 9000.0f;
  float flash = 0.0f;

  static float puddleField(int x, int y) {
    struct Blob { float cx, cy, rx, ry, w; };
    static const Blob BLOBS[5] = {
      {31.5f, 33.0f, 22.5f, 19.5f, 1.00f},
      {18.0f, 26.0f, 14.0f, 12.5f, 0.78f},
      {45.5f, 38.0f, 15.5f, 13.0f, 0.82f},
      {24.0f, 45.0f, 13.5f, 10.5f, 0.72f},
      {43.0f, 22.5f, 12.0f, 11.0f, 0.65f},
    };
    float v = 0.0f;
    for (int i = 0; i < 5; ++i) {
      float dx = (static_cast<float>(x) - BLOBS[i].cx) / BLOBS[i].rx;
      float dy = (static_cast<float>(y) - BLOBS[i].cy) / BLOBS[i].ry;
      float d2 = dx * dx + dy * dy;
      if (d2 < 1.6f) v += BLOBS[i].w * expf(-d2 * 1.45f);
    }
    float wobble = 0.08f * sinf(x * 0.27f + y * 0.19f) + 0.05f * cosf(x * 0.43f - y * 0.35f);
    return v + wobble - 0.88f;
  }

  void buildSkyRef(bool dayMode) {
    skyBuiltForDay = dayMode;
    for (int y = 0; y < 64; ++y) {
      float sy = static_cast<float>(y) / 63.0f;
      for (int x = 0; x < 64; ++x) {
        float cloud = 0.5f + 0.5f * sinf(x * 0.11f + y * 0.08f) * cosf(x * 0.06f - y * 0.13f);
        float sr, sg, sb;
        if (dayMode) {
          // Overcast rainy daytime sky reflection (cool silver-slate)
          sr = 58.0f + (1.0f - sy) * 52.0f + cloud * 34.0f;
          sg = 68.0f + (1.0f - sy) * 58.0f + cloud * 36.0f;
          sb = 82.0f + (1.0f - sy) * 66.0f + cloud * 40.0f;
        } else {
          // Moody rainy evening sky + warm streetlamp & cyan neon bokeh
          sr = 24.0f + (1.0f - sy) * 34.0f + cloud * 22.0f;
          sg = 36.0f + (1.0f - sy) * 46.0f + cloud * 26.0f;
          sb = 56.0f + (1.0f - sy) * 68.0f + cloud * 32.0f;
          float ldx = static_cast<float>(x) - 19.5f;
          float ldy = static_cast<float>(y) - 22.5f;
          float lamp = expf(-(ldx * ldx + ldy * ldy) / 72.0f);
          sr += lamp * 165.0f;
          sg += lamp * 112.0f;
          sb += lamp * 42.0f;
          float ndx = static_cast<float>(x) - 46.0f;
          float ndy = static_cast<float>(y) - 41.0f;
          float neon = expf(-(ndx * ndx + ndy * ndy) / 60.0f);
          sr += neon * 18.0f;
          sg += neon * 105.0f;
          sb += neon * 135.0f;
        }
        // Reflected dark overhanging tree branch silhouette
        float branchY = 14.0f + (64.0f - static_cast<float>(x)) * 0.34f + sinf(x * 0.25f) * 1.4f;
        if (x > 34 && fabsf(static_cast<float>(y) - branchY) < 1.05f) {
          sr *= 0.42f; sg *= 0.44f; sb *= 0.50f;
        }
        float twigY = branchY + (static_cast<float>(x) - 45.0f) * 0.45f;
        if (x > 45 && x < 55 && fabsf(static_cast<float>(y) - twigY) < 0.75f) {
          sr *= 0.52f; sg *= 0.54f; sb *= 0.58f;
        }
        skyRef[y * 64 + x] = to565(RGB{clampU8(sr), clampU8(sg), clampU8(sb)});
      }
    }
  }

  void init(uint32_t ms) {
    inited = true;
    lastMs = ms;
    lastBoltNonce = g_rainCtrl.boltNonce;
    rng.s = (ms ^ 0x6a09e667U) | 1U;
    memset(hCurr, 0, sizeof(hCurr));
    memset(hPrev, 0, sizeof(hPrev));
    memset(hNext, 0, sizeof(hNext));
    splashCount = 0;
    streakCount = 0;

    for (int y = 0; y < 64; ++y) {
      for (int x = 0; x < 64; ++x) {
        int idx = y * 64 + x;
        float d = puddleField(x, y);
        depth[idx] = (d > 0.0f) ? clampU8(d * 1.65f * 255.0f) : 0;

        float n1 = hashFloat(x, y, 73);
        float n2 = hashFloat(x >> 1, y >> 1, 91);
        float mottle = 0.5f + 0.5f * sinf(x * 0.13f + y * 0.09f) * cosf(x * 0.07f - y * 0.14f);
        float base = 54.0f + n1 * 18.0f + n2 * 10.0f + mottle * 8.0f;

        // Concrete expansion joint seams
        float seam1 = fabsf((static_cast<float>(y) - 13.5f) - static_cast<float>(x) * 0.14f);
        float seam2 = fabsf((static_cast<float>(x) - 53.5f) + static_cast<float>(y) * 0.08f);
        if (seam1 < 0.75f || seam2 < 0.72f) base *= 0.48f;
        else if (seam1 < 1.40f || seam2 < 1.35f) base *= 0.78f;

        float r = base * 0.94f, g = base * 0.98f, b = base * 1.07f;
        // Capillary wet darkening band just outside the puddle shoreline
        if (d <= 0.0f && d > -0.22f) {
          float damp = 1.0f - (-d / 0.22f);
          float k = 1.0f - damp * 0.44f;
          r *= k; g *= k; b *= k * 1.04f;
        }
        if (n1 > 0.93f) { r += 16.0f; g += 16.0f; b += 15.0f; }
        else if (n1 < 0.05f) { r -= 14.0f; g -= 14.0f; b -= 13.0f; }
        concrete[idx] = to565(RGB{clampU8(r), clampU8(g), clampU8(b)});
      }
    }

    // One tiny fallen wet autumn leaf resting on the bottom-left concrete shore
    struct LeafPx { uint8_t x, y, r, g, b; };
    static const LeafPx LEAF[9] = {
      {16,45,135,72,26}, {17,45,168,94,32}, {18,45,142,76,28},
      {15,46,118,62,22}, {16,46,178,104,36}, {17,46,156,84,30}, {18,46,122,64,24},
      {17,47,112,58,20}, {19,44,86,52,26},
    };
    for (int i = 0; i < 9; ++i) {
      concrete[LEAF[i].y * 64 + LEAF[i].x] = to565(RGB{LEAF[i].r, LEAF[i].g, LEAF[i].b});
    }

    bool daySky = (g_rainCtrl.mode == 0 && g_rainCtrl.weatherValid && g_rainCtrl.isDay);
    buildSkyRef(daySky);

    // Seed two initial gentle ripples
    injectDrop(26, 29, 2600);
    injectDrop(41, 37, 2200);
  }

  void injectDrop(int ix, int iy, int amp) {
    if (ix < 1 || ix > 62 || iy < 1 || iy > 62) return;
    int idx = iy * 64 + ix;
    if (depth[idx] > 8) {
      auto sub = [](int16_t& v, int d) {
        int nv = static_cast<int>(v) - d;
        if (nv < -4200) nv = -4200;
        v = static_cast<int16_t>(nv);
      };
      sub(hCurr[idx], amp);
      int half = (amp * 9) >> 4;
      if (depth[idx - 1] > 4) sub(hCurr[idx - 1], half);
      if (depth[idx + 1] > 4) sub(hCurr[idx + 1], half);
      if (depth[idx - 64] > 4) sub(hCurr[idx - 64], half);
      if (depth[idx + 64] > 4) sub(hCurr[idx + 64], half);
      if (splashCount < MAX_SPLASH) splashes[splashCount++] = {static_cast<uint8_t>(ix), static_cast<uint8_t>(iy), 255, true};
    } else {
      if (splashCount < MAX_SPLASH) splashes[splashCount++] = {static_cast<uint8_t>(ix), static_cast<uint8_t>(iy), 255, false};
    }
  }

  void stepWaves(int damp256) {
    for (int y = 1; y < 63; ++y) {
      int row = y * 64;
      for (int x = 1; x < 63; ++x) {
        int i = row + x;
        if (depth[i] <= 3) { hNext[i] = 0; continue; }
        int hc = hCurr[i];
        // Reflective Neumann shoreline boundary: dry neighbor mirrors current height!
        int hL = (depth[i - 1]  > 3) ? hCurr[i - 1]  : hc;
        int hR = (depth[i + 1]  > 3) ? hCurr[i + 1]  : hc;
        int hU = (depth[i - 64] > 3) ? hCurr[i - 64] : hc;
        int hD = (depth[i + 64] > 3) ? hCurr[i + 64] : hc;
        int val = (((hL + hR + hU + hD) >> 1) - static_cast<int>(hPrev[i])) * damp256 >> 8;
        if (val > 4200) val = 4200; else if (val < -4200) val = -4200;
        hNext[i] = static_cast<int16_t>(val);
      }
    }
    memcpy(hPrev, hCurr, sizeof(hCurr));
    memcpy(hCurr, hNext, sizeof(hNext));
  }

  void buildClockMask(const TimeInfo& t, uint32_t ms) {
    memset(clockMask, 0, sizeof(clockMask));
    char timeStr[8];
    if (t.valid) sprintf(timeStr, "%02d:%02d", t.hour, t.minute);
    else strcpy(timeStr, "--:--");
    bool colonOn = (!t.valid) || ((ms % 1000U) < 560U);

    int cx = (64 - largeTextWidth(timeStr, 1)) / 2;
    int cy = 22;
    for (const char* p = timeStr; *p; ++p) {
      if (*p == ':') {
        if (colonOn) {
          static const int COLON_ROWS[4] = {2, 3, 6, 7};
          for (int ci = 0; ci < 4; ++ci) {
            int ry = COLON_ROWS[ci];
            for (int rx = 0; rx < 2; ++rx) {
              int px = cx + rx, py = cy + ry;
              if (px + 1 < 64 && py + 1 < 64 && !clockMask[(py + 1) * 64 + (px + 1)]) clockMask[(py + 1) * 64 + (px + 1)] = 1;
              if (px < 64 && py < 64) clockMask[py * 64 + px] = 2;
            }
          }
        }
        cx += 3;
      } else {
        if (*p >= '0' && *p <= '9') {
          int d = *p - '0';
          for (int r = 0; r < 10; ++r) {
            for (int c = 0; c < 6; ++c) {
              if (LARGE_DIGITS[d][r][c] == '#') {
                int px = cx + c, py = cy + r;
                if (px + 1 < 64 && py + 1 < 64 && !clockMask[(py + 1) * 64 + (px + 1)]) clockMask[(py + 1) * 64 + (px + 1)] = 1;
                if (px < 64 && py < 64) clockMask[py * 64 + px] = 2;
              }
            }
          }
        } else if (*p == '-') {
          for (int c = 0; c < 6; ++c) {
            int px = cx + c, py = cy + 4;
            if (px + 1 < 64 && py + 1 < 64 && !clockMask[(py + 1) * 64 + (px + 1)]) clockMask[(py + 1) * 64 + (px + 1)] = 1;
            if (px < 64 && py < 64) clockMask[py * 64 + px] = 2;
          }
        }
        cx += 7;
      }
    }

    if (t.valid) {
      char dateStr[12];
      sprintf(dateStr, "%02d.%02d", t.month, t.day);
      int dx = (64 - smallTextWidth(dateStr, 1)) / 2;
      int dy = 35;
      for (const char* p = dateStr; *p; ++p) {
        int gw = 3;
        const uint8_t* g = smallGlyph(*p, &gw);
        for (int r = 0; r < 5; ++r) {
          for (int c = 0; c < gw; ++c) {
            if (g[r] & (1U << (gw - 1 - c))) {
              int px = dx + c, py = dy + r;
              if (px + 1 < 64 && py + 1 < 64 && !clockMask[(py + 1) * 64 + (px + 1)]) clockMask[(py + 1) * 64 + (px + 1)] = 1;
              if (px < 64 && py < 64) clockMask[py * 64 + px] = 3;
            }
          }
        }
        dx += gw + 1;
      }
    }
  }
};

static PuddleState g_pd;

} // namespace

void renderPuddle(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  if (!g_pd.inited) g_pd.init(ms);
  float dt = static_cast<float>(ms - g_pd.lastMs) * 0.001f;
  if (dt < 0.0f || dt > 0.12f) dt = 0.04f;
  g_pd.lastMs = ms;

  // Rebuild sky reflection if daytime/nighttime weather state changed
  bool wantDay = (g_rainCtrl.mode == 0 && g_rainCtrl.weatherValid && g_rainCtrl.isDay);
  if (wantDay != g_pd.skyBuiltForDay) g_pd.buildSkyRef(wantDay);

  uint8_t level = 2;
  bool storm = false;
  resolveRainParams(level, storm);

  // Drop rate, splash amplitude & wave damping per rain intensity
  static const float RATES[4]   = {0.65f, 2.5f, 6.2f, 12.8f};
  static const int   AMPS[4]    = {2000,  2500, 3000, 3550};
  static const int   DAMPS[4]   = {244,   242,  240,  237};

  // Lightning flash reflected in the puddle!
  if (g_rainCtrl.boltNonce != g_pd.lastBoltNonce) {
    g_pd.lastBoltNonce = g_rainCtrl.boltNonce;
    if (g_rainCtrl.lightning) { g_pd.boltActive = true; g_pd.boltTimerMs = 0.0f; }
  }
  if (!g_rainCtrl.lightning) {
    g_pd.boltActive = false;
    g_pd.flash = 0.0f;
  } else {
    if (!g_pd.boltActive && (storm || level >= 2)) {
      g_pd.nextBoltMs -= dt * 1000.0f;
      if (g_pd.nextBoltMs <= 0.0f) {
        g_pd.boltActive = true;
        g_pd.boltTimerMs = 0.0f;
        g_pd.nextBoltMs = storm ? (4800.0f + g_pd.rng.f01() * 5500.0f)
                                : (14000.0f + g_pd.rng.f01() * 12000.0f);
      }
    }
    if (g_pd.boltActive) {
      g_pd.boltTimerMs += dt * 1000.0f;
      float bt = g_pd.boltTimerMs;
      if (bt < 45.0f) g_pd.flash = 0.90f;
      else if (bt < 110.0f) g_pd.flash = 0.18f;
      else if (bt < 175.0f) g_pd.flash = 1.00f;
      else if (bt < 460.0f) g_pd.flash = expf(-(bt - 175.0f) / 90.0f);
      else { g_pd.flash = 0.0f; g_pd.boltActive = false; }
    } else {
      g_pd.flash = 0.0f;
    }
  }
  const float flash = g_pd.flash;

  // Spawn stochastic raindrops
  g_pd.dropAcc += dt * RATES[level];
  while (g_pd.dropAcc >= 1.0f) {
    g_pd.dropAcc -= 1.0f;
    float tx = 2.0f + g_pd.rng.f01() * 60.0f;
    float ty = 2.0f + g_pd.rng.f01() * 60.0f;
    if (g_pd.streakCount < PuddleState::MAX_STREAK) {
      g_pd.streaks[g_pd.streakCount++] = {tx + 1.5f, ty - 3.5f, tx, ty, 0.0f};
    } else {
      g_pd.injectDrop(static_cast<int>(tx), static_cast<int>(ty), AMPS[level]);
    }
  }

  // Advance plunging streaks -> impact
  for (int i = g_pd.streakCount - 1; i >= 0; --i) {
    PdStreak& st = g_pd.streaks[i];
    st.t += dt * 16.0f;
    st.x = st.tx + 1.5f * (1.0f - st.t);
    st.y = st.ty - 3.5f * (1.0f - st.t);
    if (st.t >= 1.0f) {
      int amp = static_cast<int>(AMPS[level] * (0.75f + g_pd.rng.f01() * 0.45f));
      g_pd.injectDrop(static_cast<int>(st.tx), static_cast<int>(st.ty), amp);
      g_pd.streaks[i] = g_pd.streaks[--g_pd.streakCount];
    }
  }

  // Decay splash crowns
  int dec = static_cast<int>(dt * 1900.0f);
  if (dec < 16) dec = 16;
  for (int i = g_pd.splashCount - 1; i >= 0; --i) {
    if (g_pd.splashes[i].life <= dec) {
      g_pd.splashes[i] = g_pd.splashes[--g_pd.splashCount];
    } else {
      g_pd.splashes[i].life = static_cast<uint8_t>(g_pd.splashes[i].life - dec);
    }
  }

  // Step real 2D wave physics!
  g_pd.stepWaves(DAMPS[level]);

  // Build clock glyph mask
  g_pd.buildClockMask(t, ms);
  const bool waveTxt = g_rainCtrl.rippleText;

  // Render composite frame
  for (int y = 0; y < 64; ++y) {
    int row = y * 64;
    for (int x = 0; x < 64; ++x) {
      int i = row + x;
      uint8_t dp = g_pd.depth[i];
      int r, g, b;

      if (dp <= 3) {
        RGB cc = from565(g_pd.concrete[i]);
        r = cc.r + static_cast<int>(flash * 26.0f);
        g = cc.g + static_cast<int>(flash * 30.0f);
        b = cc.b + static_cast<int>(flash * 40.0f);
      } else {
        int hL = (x > 0)  ? g_pd.hCurr[i - 1]  : g_pd.hCurr[i];
        int hR = (x < 63) ? g_pd.hCurr[i + 1]  : g_pd.hCurr[i];
        int hU = (y > 0)  ? g_pd.hCurr[i - 64] : g_pd.hCurr[i];
        int hD = (y < 63) ? g_pd.hCurr[i + 64] : g_pd.hCurr[i];
        int gx = hL - hR;
        int gy = hU - hD;

        int sx = x + (gx >> 8);
        int sy = y + (gy >> 8);
        if (sx < 0) sx = 0; else if (sx > 63) sx = 63;
        if (sy < 0) sy = 0; else if (sy > 63) sy = 63;

        RGB cc = from565(g_pd.concrete[i]);
        RGB sr = from565(g_pd.skyRef[sy * 64 + sx]);
        int refl256 = 82 + ((static_cast<int>(dp) * 144) >> 8); // 0.32 .. 0.88
        int uR = (cc.r * 115) >> 8, uG = (cc.g * 123) >> 8, uB = (cc.b * 138) >> 8;
        r = uR + (((sr.r - uR) * refl256) >> 8);
        g = uG + (((sr.g - uG) * refl256) >> 8);
        b = uB + (((sr.b - uB) * refl256) >> 8);

        // Lightning brightens sky reflection inside puddle!
        if (flash > 0.02f) {
          r += static_cast<int>(flash * 105.0f);
          g += static_cast<int>(flash * 120.0f);
          b += static_cast<int>(flash * 155.0f);
        }

        // Specular glint on circular ripple crests + subtle trough shading
        int slope = (gx + gy) >> 4; // approx +-200
        if (slope > 10) {
          int spec = slope * 2;
          if (spec > 220) spec = 220;
          bool nearLamp = (!g_pd.skyBuiltForDay) && (abs(x - 19) < 12 && abs(y - 22) < 12);
          r += (spec * (nearLamp ? 235 : 165)) >> 8;
          g += (spec * (nearLamp ? 205 : 188)) >> 8;
          b += (spec * (nearLamp ? 155 : 225)) >> 8;
        } else if (slope < -14) {
          int sh = 256 + (slope >> 1);
          if (sh < 145) sh = 145;
          r = (r * sh) >> 8;
          g = (g * sh) >> 8;
          b = (b * sh) >> 8;
        }
        // Subtle meniscus rim highlight right at shoreline
        if (dp < 36) { r += 10; g += 14; b += 18; }
      }

      // Clock overlay (water-wave distorted or crisp steady!)
      int mx = x, my = y;
      if (waveTxt && dp > 12) {
        int hL = (x > 0)  ? g_pd.hCurr[i - 1]  : 0;
        int hR = (x < 63) ? g_pd.hCurr[i + 1]  : 0;
        int hU = (y > 0)  ? g_pd.hCurr[i - 64] : 0;
        int hD = (y < 63) ? g_pd.hCurr[i + 64] : 0;
        mx = x + ((hL - hR) >> 9);
        my = y + ((hU - hD) >> 9);
        if (mx < 0) mx = 0; else if (mx > 63) mx = 63;
        if (my < 0) my = 0; else if (my > 63) my = 63;
      }
      uint8_t cm = g_pd.clockMask[my * 64 + mx];
      if (cm == 1) {
        r = (r * 82) >> 8; g = (g * 86) >> 8; b = (b * 102) >> 8;
      } else if (cm == 2) {
        int a = waveTxt ? 226 : 246;
        r = r + (((236 - r) * a) >> 8);
        g = g + (((246 - g) * a) >> 8);
        b = b + (((255 - b) * a) >> 8);
      } else if (cm == 3) {
        int a = waveTxt ? 184 : 210;
        r = r + (((175 - r) * a) >> 8);
        g = g + (((212 - g) * a) >> 8);
        b = b + (((238 - b) * a) >> 8);
      }

      if (r > 255) r = 255; else if (r < 0) r = 0;
      if (g > 255) g = 255; else if (g < 0) g = 0;
      if (b > 255) b = 255; else if (b < 0) b = 0;
      buf[i] = to565(RGB{static_cast<uint8_t>(r), static_cast<uint8_t>(g), static_cast<uint8_t>(b)});
    }
  }

  // Impact crown dots & overhead plunging raindrops
  for (int i = 0; i < g_pd.splashCount; ++i) {
    const PdSplash& sp = g_pd.splashes[i];
    int idx = sp.y * 64 + sp.x;
    RGB cur = from565(buf[idx]);
    int a = (static_cast<int>(sp.life) * (sp.onWater ? 185 : 120)) >> 8;
    buf[idx] = to565(RGB{
      clampU8(cur.r + ((215 * a) >> 8)),
      clampU8(cur.g + ((230 * a) >> 8)),
      clampU8(cur.b + ((250 * a) >> 8))
    });
  }
  for (int i = 0; i < g_pd.streakCount; ++i) {
    int ix = static_cast<int>(roundf(g_pd.streaks[i].x));
    int iy = static_cast<int>(roundf(g_pd.streaks[i].y));
    if (static_cast<unsigned>(ix) < 64U && static_cast<unsigned>(iy) < 64U) {
      RGB cur = from565(buf[iy * 64 + ix]);
      buf[iy * 64 + ix] = to565(RGB{clampU8(cur.r + 90), clampU8(cur.g + 115), clampU8(cur.b + 145)});
    }
  }
}

} // namespace ogfx
