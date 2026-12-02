#include "original_gfx.h"

namespace ogfx {

namespace {

static inline RGB getPixelRGB(const uint16_t* buf, int x, int y) {
  if ((unsigned)x >= 64U || (unsigned)y >= 64U) return rgb(0, 0, 0);
  return from565(buf[y * 64 + x]);
}

static uint32_t g2Rand(uint32_t& state) {
  state = state * 1664525U + 1013904223U;
  return state;
}

// ============================================================================
// Cat Face (FUN_42009330, FUN_420093f0, FUN_42009414, FUN_4200a500, FUN_4200ac04)
// ============================================================================

static const char* const CAT_STRETCH[10] = {
  "....................K.",
  "...................KOK",
  "..............KKKK.KOK",
  ".............KOOOOKKOK",
  "K.K.........KOoOOoOOK.",
  "KOKK......KKOOOOOOOOK.",
  "KOEOKKKKKKOOoOOoOOOK..",
  "KOOPOOOOOOOOOOOOOWK...",
  "KWWKWWWWWWKKKKKKWWK...",
  ".KK.KKKKKKK....KKK...."
};

static const char* const CAT_GROOM_A[13] = {
  ".............",
  "..K...K......",
  ".KOK.KOK.....",
  ".KOOKOOK.....",
  "KOOOOOOOK....",
  "KOkOOOkOK....",
  "KOOOPOOOK....",
  ".KWWWWKWK....",
  ".KOWWWKWK..KK",
  ".KOoWWKWK.KOK",
  ".KOOWWKWKKOK.",
  ".KOoOOoOOOK..",
  ".KWKKKKWKK..."
};

static const char* const CAT_GROOM_B[13] = {
  ".............",
  "..K...K......",
  ".KOK.KOK.....",
  ".KOOKOOK.....",
  "KOOOOOOOK....",
  "KOkOOOkOK....",
  "KOOOPOKWK....",
  ".KWWWPKWK....",
  ".KOWWWKWK..KK",
  ".KOoWWKWK.KOK",
  ".KOOWWOOKKOK.",
  ".KOoOOoOOOK..",
  ".KWKKKKWKK..."
};

static const char* const CAT_SIT[13] = {
  "..K...K......",
  ".KOK.KOK.....",
  ".KOOKOOK.....",
  "KOOOOOOOK....",
  "KOEOOOEOK....",
  "KOOOPOOOK....",
  ".KWWWWWK.....",
  "..KOWWOK.....",
  ".KOOWWOOK..KK",
  ".KOoWWoOK.KOK",
  ".KOOWWOOKKOK.",
  ".KOoOOoOOOK..",
  ".KWKKKKWKK..."
};

static const char* const CAT_SLEEP[8] = {
  "......KKKKKK....",
  "..K.KKOOoOOOKK..",
  ".KOKOOOOOOoOOOK.",
  ".KOOOOKOOOOOOOOK",
  "KOkOkOOKOoOOoOOK",
  "KOOPOOKWWOOOOOK.",
  ".KKWWKOOOOOOOKK.",
  "..KKKKKKKKKKKK.."
};

static void buildCatBg(uint16_t* bg, int minutesOfDay, float& outNight, uint8_t skyMask[512]) {
  Daylight dl = daylight(minutesOfDay);
  outNight = dl.night;

  fillScreen(bg, rgb(0, 0, 0));

  for (int y = 3; y < 41; ++y) {
    RGB col = lerpRGB(dl.skyTop, dl.skyBot, float(y - 3) / 24.0f);
    for (int x = 4; x < 60; ++x) {
      setPixel(bg, x, y, col);
    }
  }

  for (int i = 0; i < 14; ++i) {
    uint32_t h1 = hash3(i, 1, 3);
    uint32_t h2 = hash3(i, 2, 3);
    blendPixel(bg, 4 + int(h1 % 56U), 3 + int(h2 % 12U), bgr(0xffebeb), dl.night * 0.8f);
  }

  if (dl.night < 0.5f) {
    RGB sunCol = lerpRGB(bgr(0xb4f0ff), bgr(0x5096ff), dl.warm);
    fillCircleAA(bg, 52.0f, 8.0f, 2.5f, sunCol);
  } else {
    fillCircleAA(bg, 52.0f, 8.0f, 2.3f, bgr(0xcde8ec));
    fillCircleAA(bg, 53.4f, 7.2f, 2.0f, dl.skyTop);
  }

  float dim = 1.0f - dl.night * 0.65f;
  auto tint = [&](RGB c) -> RGB {
    return scaleRGB(lerpRGB(c, bgr(0x78aaff), dl.warm * 0.2f), dim);
  };

  static const float TREES[4][3] = {
    { 8.0f, 17.0f, 5.0f },
    { 13.0f, 15.0f, 4.0f },
    { 55.0f, 14.0f, 6.0f },
    { 50.0f, 18.0f, 4.0f }
  };
  for (int i = 0; i < 4; ++i) {
    float cx = TREES[i][0];
    float cy = TREES[i][1];
    float r = TREES[i][2];
    int y0 = int(cy - r);
    int y1 = int(cy + r);
    int x0 = int(cx - r);
    int x1 = int(cx + r);
    for (int y = y0; y <= y1; ++y) {
      for (int x = x0; x <= x1; ++x) {
        float dy = float(y) - cy;
        float dx = float(x) - cx;
        float dist = sqrtf(dy * dy + dx * dx);
        if (dist < (r - 0.5f) + hashFloat(x, y, 6) * 1.2f) {
          RGB c = (hashFloat(x, y, 7) > 0.6f) ? rgb(70, 140, 70) : rgb(48, 112, 56);
          setPixel(bg, x, y, tint(c));
        }
      }
    }
  }

  struct House {
    int x, w, roofTop, wallTop;
  };
  static const House HOUSES[3] = {
    {  5, 17, 18, 22 },
    { 24, 19, 13, 18 },
    { 45, 15, 19, 23 }
  };
  for (int i = 0; i < 3; ++i) {
    const House& h = HOUSES[i];
    fillRect(bg, h.x, h.wallTop, h.w, 31 - h.wallTop, tint(bgr(0xd2e2e8)));
    int roofH = h.wallTop - h.roofTop;
    for (int r = 0; r < roofH; ++r) {
      int inset = (roofH - 1) - r;
      RGB rc = ((r & 1) == 0) ? rgb(56, 62, 80) : rgb(70, 78, 96);
      fillRect(bg, h.x - 2 + inset, h.roofTop + r, (h.w + 4) - inset * 2, 1, tint(rc));
    }
    fillRect(bg, h.x - 2, h.wallTop - 1, h.w + 4, 1, tint(bgr(0x3a2c28)));
    fillRect(bg, h.x, h.wallTop, 1, 31 - h.wallTop, tint(bgr(0x3c5678)));
    fillRect(bg, h.x + h.w - 1, h.wallTop, 1, 31 - h.wallTop, tint(bgr(0x3c5678)));
    for (int wx = h.x + 2; wx < h.x + h.w - 4; wx += 6) {
      RGB winCol;
      if (dl.night <= 0.35f || (hash3(wx, h.wallTop, minutesOfDay / 30) % 3U) == 0U) {
        winCol = tint(bgr(0xbeaa96));
      } else {
        winCol = bgr(0x78c8ff);
      }
      fillRect(bg, wx, h.wallTop + 2, 4, 4, winCol);
      fillRect(bg, wx + 2, h.wallTop + 2, 1, 4, tint(bgr(0x38506e)));
      fillRect(bg, wx, h.wallTop + 4, 4, 1, tint(bgr(0x38506e)));
    }
  }

  // Balcony railing
  fillRect(bg, 25, 24, 17, 1, tint(bgr(0x38506e)));
  for (int x = 25; x < 43; x += 2) {
    setPixel(bg, x, 25, tint(bgr(0x38506e)));
  }

  // Utility pole and sagging wires
  fillRect(bg, 44, 5, 1, 26, tint(bgr(0x565050)));
  fillRect(bg, 42, 8, 5, 1, tint(bgr(0x565050)));
  for (int x = 4; x < 60; ++x) {
    float d = float(x - 44) * 0.0625f;
    float d2 = d * d;
    blendPixel(bg, x, int(8.0f + d2 * 3.0f), bgr(0x241e1e), 0.7f);
    blendPixel(bg, x, int(10.0f + d2 * 4.0f), bgr(0x241e1e), 0.5f);
  }
  if (dl.night > 0.35f) {
    bg[11 * 64 + 45] = 0xff34;
    blendPixel(bg, 46, 11, bgr(0xa0e6ff), 0.5f);
  }

  // Stone embankment with joints and moss
  for (int y = 31; y < 36; ++y) {
    int row = y - 31;
    for (int x = 4; x < 60; ++x) {
      RGB c = (y == 31) ? rgb(180, 178, 168) : rgb(146, 144, 136);
      if ((x % 9) == 0) {
        c = scaleRGB(c, 0.85f);
      }
      float m = hashFloat(x >> 1, y, 11) + float(row) * 0.08f;
      if (m > 0.82f) {
        c = bgr(0x3c7654);
      } else if (m > 0.72f) {
        c = lerpRGB(c, bgr(0x3c7654), 0.5f);
      }
      setPixel(bg, x, y, tint(c));
    }
  }

  // Grass tufts along top of embankment
  for (int x = 4; x < 60; ++x) {
    if (hashFloat(x, 1, 21) > 0.55f) {
      int h = int(hash3(x, 2, 21) % 3U) + 1;
      for (int j = 1; j <= h; ++j) {
        RGB gc = (hashFloat(x, j, 22) <= 0.5f) ? rgb(60, 130, 60) : rgb(90, 160, 70);
        setPixel(bg, x, 31 - j, tint(gc));
      }
    }
  }

  // Drain pipe
  fillCircleAA(bg, 19.5f, 33.0f, 1.8f, tint(bgr(0x484646)));
  fillCircleAA(bg, 19.5f, 33.0f, 1.0f, bgr(0x181414));

  // Canal water
  for (int y = 36; y < 41; ++y) {
    float t = float(y - 36) / 5.0f;
    RGB wc = tint(lerpRGB(bgr(0x8c8246), bgr(0x6e5a28), t));
    for (int x = 4; x < 60; ++x) {
      setPixel(bg, x, y, wc);
    }
  }

  // Interior wall surrounding window
  RGB wallCol = scaleRGB(bgr(0xb2d0e2), 1.0f - dl.night * 0.45f);
  for (int y = 0; y < 64; ++y) {
    for (int x = 0; x < 64; ++x) {
      if (x < 2 || x >= 62 || y < 1 || y >= 45) {
        setPixel(bg, x, y, wallCol);
      }
    }
  }

  // Window frame, sill, and potted plant
  float frameDim = 1.0f - dl.night * 0.4f;
  RGB frameCol = scaleRGB(bgr(0x34527a), frameDim);
  fillRect(bg, 2, 1, 60, 2, frameCol);
  fillRect(bg, 2, 3, 2, 38, frameCol);
  fillRect(bg, 60, 3, 2, 38, frameCol);
  fillRect(bg, 31, 3, 2, 38, frameCol);
  fillRect(bg, 1, 41, 62, 4, scaleRGB(bgr(0x4e7cb0), frameDim));
  fillRect(bg, 1, 41, 62, 1, scaleRGB(bgr(0x6ea0d2), frameDim));
  fillRect(bg, 6, 37, 5, 4, scaleRGB(bgr(0x3c64be), frameDim));

  static const int LEAVES[8][2] = {
    { 7, 37 }, { 8, 35 }, { 9, 36 }, { 6, 35 },
    { 10, 34 }, { 8, 33 }, { 5, 34 }, { 11, 36 }
  };
  RGB leafCol = scaleRGB(bgr(0x50a046), frameDim);
  for (int i = 0; i < 8; ++i) {
    setPixel(bg, LEAVES[i][0], LEAVES[i][1], leafCol);
  }

  // Sky pixel bitmask for cloud clipping (y = 3..20, x = 4..59)
  memset(skyMask, 0, 512);
  for (int dy = 0; dy < 18; ++dy) {
    uint16_t sky565 = to565(lerpRGB(dl.skyTop, dl.skyBot, float(dy) / 24.0f));
    for (int x = 4; x < 60; ++x) {
      int idx = (dy + 3) * 64 + x;
      if (bg[idx] == sky565) {
        skyMask[idx >> 3] |= uint8_t(1U << (x & 7));
      }
    }
  }
}

// ============================================================================
// City Face (FUN_4200ac24, FUN_4200acb8, FUN_4200ace8, FUN_4200b714, FUN_4200bac4)
// ============================================================================

static void buildCityBg(uint16_t* bg, int minutesOfDay, float& outNight) {
  Daylight dl = daylight(minutesOfDay);
  outNight = dl.night;

  for (int y = 0; y < 64; ++y) {
    float t = fminf(1.0f, float(y) / 50.0f);
    RGB col = lerpRGB(dl.skyTop, dl.skyBot, t);
    for (int x = 0; x < 64; ++x) {
      setPixel(bg, x, y, col);
    }
  }

  // Stars
  for (int i = 0; i < 30; ++i) {
    uint32_t h1 = hash3(i, 1, 3);
    uint32_t h2 = hash3(i, 2, 3);
    float r = float(hash3(i, 3, 3) & 0xffffU) / 65535.0f;
    int sx = int(h1 & 0x3fU);
    int sy;
    bool draw = true;
    if (r <= 0.5f) {
      sy = 21 + int(h2 % 14U);
    } else {
      sy = int(hash3(i, 4, 3) % 36U);
      if (sx >= 7 && sx <= 57 && sy <= 20) draw = false;
    }
    if (draw) {
      float b = float(hash3(i, 5, 3) & 0xffffU) / 65535.0f;
      blendPixel(bg, sx, sy, bgr(0xfff0f0), (0.4f + b * 0.6f) * dl.night);
    }
  }

  // Sun / Moon arc
  uint32_t dayOff = uint32_t(minutesOfDay - 360);
  bool isDay = (dayOff < 720U);
  float angle;
  if (isDay) {
    angle = (float(int(dayOff)) / 720.0f) * 3.14159f;
  } else {
    int nm = (minutesOfDay + 360) % 1440;
    angle = (float(nm) / 720.0f) * 3.14159f;
  }
  float cx = 4.0f + (angle / 3.14159f) * 56.0f;
  float cy = 46.0f - sinf(angle) * 22.0f;
  int icx = int(cx);
  int icy = int(cy);
  if (isDay) {
    RGB sunCol = lerpRGB(bgr(0xaaeeff), bgr(0x5096ff), dl.warm);
    RGB skyAtSun = getPixelRGB(bg, icx, icy);
    fillCircleAA(bg, cx, cy, 6.0f, lerpRGB(skyAtSun, sunCol, 0.2f));
    fillCircleAA(bg, cx, cy, 3.0f, sunCol);
  } else {
    fillCircleAA(bg, cx, cy, 3.0f, bgr(0xd4eaec));
    RGB skyAtMoon = getPixelRGB(bg, icx + 4, icy - 4);
    fillCircleAA(bg, cx + 1.5f, cy - 1.0f, 2.5f, skyAtMoon);
  }

  // Daytime clouds
  float dayFactor = 1.0f - dl.night;
  if (dayFactor > 0.05f) {
    RGB cloudCol = lerpRGB(bgr(0xfffcfa), bgr(0xb4c8ff), dl.warm);
    static const float CLOUDS[6][3] = {
      { 14.0f, 27.0f, 3.0f },
      { 19.0f, 26.0f, 4.0f },
      { 24.0f, 27.5f, 3.0f },
      { 46.0f, 31.0f, 2.5f },
      { 50.0f, 30.0f, 3.5f },
      { 54.0f, 31.0f, 2.5f }
    };
    float alpha = dayFactor * 0.75f;
    for (int i = 0; i < 6; ++i) {
      RGB skyC = getPixelRGB(bg, int(CLOUDS[i][0]), int(CLOUDS[i][1]));
      fillCircleAA(bg, CLOUDS[i][0], CLOUDS[i][1], CLOUDS[i][2], lerpRGB(skyC, cloudCol, alpha));
    }
  }

  // Two-layer city skyline
  struct Building {
    int8_t x, w, h, layer;
  };
  static const Building BUILDINGS[14] = {
    { -2, 10, 27, 0 }, {  7,  8, 33, 0 }, { 14,  9, 24, 0 }, { 25,  7, 36, 0 },
    { 33, 10, 28, 0 }, { 44,  8, 31, 0 }, { 53, 12, 25, 0 },
    {  0,  8, 14, 1 }, {  9, 11, 19, 1 }, { 21,  6, 12, 1 }, { 28,  9, 22, 1 },
    { 38,  7, 15, 1 }, { 46, 10, 20, 1 }, { 57,  8, 13, 1 }
  };

  for (int i = 0; i < 14; ++i) {
    const Building& b = BUILDINGS[i];
    RGB baseDay = (b.layer == 0) ? rgb(120, 140, 175) : rgb(72, 82, 112);
    RGB baseNight = (b.layer == 0) ? rgb(30, 32, 60) : rgb(16, 17, 32);
    RGB col = lerpRGB(baseDay, baseNight, dl.night);
    col = lerpRGB(col, bgr(0x78a0ff), dl.warm * 0.15f);

    int top = 58 - b.h;
    fillRect(bg, b.x, top, b.w, b.h, col);
    fillRect(bg, b.x, top, 1, b.h, scaleRGB(col, 1.15f));
    fillRect(bg, b.x + b.w - 1, top, 1, b.h, scaleRGB(col, 0.85f));
    if (b.layer == 0 && b.w > 8) {
      fillRect(bg, b.x + (b.w >> 1), 55 - b.h, 1, 3, col);
    }

    for (int wy = 60 - b.h; wy < 56; wy += 3) {
      for (int wx = b.x + 2; wx < b.x + b.w - 2; wx += 2) {
        uint32_t hcol = hash3(wx, wy, b.layer);
        float litProb = float(hash3(wx, wy, b.layer * 7 + (minutesOfDay / 20)) & 0xffffU) / 65535.0f;
        RGB litCol = ((hcol % 5U) == 0U) ? rgb(170, 215, 255) : rgb(255, 196, 104);
        RGB dayWin = lerpRGB(scaleRGB(dl.skyTop, 1.3f), bgr(0xe6cdbe), 0.5f);
        RGB nightWin = (litProb < 0.5f) ? litCol : scaleRGB(col, 0.7f);
        RGB winCol = lerpRGB(dayWin, nightWin, dl.night);
        if (b.layer == 0) {
          winCol = lerpRGB(winCol, col, 0.35f);
        }
        setPixel(bg, wx, wy, winCol);
      }
    }
  }

  // Road and lane markings
  RGB roadCol = lerpRGB(bgr(0x524846), bgr(0x1e1616), dl.night);
  fillRect(bg, 0, 58, 64, 6, roadCol);
  fillRect(bg, 0, 58, 64, 1, scaleRGB(roadCol, 1.4f));
  RGB dashCol = lerpRGB(bgr(0x96dce6), bgr(0x5a8c96), dl.night);
  for (int x = 1; x < 67; x += 6) {
    fillRect(bg, x, 61, 3, 1, dashCol);
  }
}

} // namespace

void renderCat(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  static int s_lastMin = -1;
  static float s_night = 0.0f;
  static uint8_t s_skyMask[512];
  static uint32_t s_seenB = 0;
  static uint32_t s_playStartMs = 0;
  static bool s_playing = false;

  if (consumeFaceAction(s_seenB, 12)) {
    s_playStartMs = ms;
    s_playing = true;
  }

  bool switched = false;
  uint16_t* bg = sharedBgBuf(14, &switched);
  int minutesOfDay = t.hour * 60 + t.minute;
  if (switched || s_lastMin != minutesOfDay) {
    buildCatBg(bg, minutesOfDay, s_night, s_skyMask);
    s_lastMin = minutesOfDay;
  }

  memcpy(buf, bg, 4096 * sizeof(uint16_t));

  float sec = float(ms) / 1000.0f;
  float dim = 1.0f - s_night * 0.65f;

  // Drifting clouds masked to sky pixels
  if (s_night < 0.6f) {
    for (int i = 0; i < 3; ++i) {
      float cx = fmodf(float(i * 23) + (0.8f + float(i) * 0.3f) * sec, 74.0f) + 4.0f - 10.0f;
      float cy = float(i * 3 + 6);
      int icy = int(cy);
      int icx = int(cx);
      for (int u = icy - 6; u < icy; ++u) {
        int y = u + 3;
        for (int x = icx - 6; x <= icx + 6; ++x) {
          if (x >= 4 && x < 60 && u >= 0 && u < 18) {
            int idx = y * 64 + x;
            if (s_skyMask[idx >> 3] & (1U << (x & 7))) {
              float nx = (float(x) - cx) / 6.0f;
              float ny = (float(y) - cy) / 2.6f;
              if (ny * ny + nx * nx < 1.0f + sinf(float(x) * 1.3f) * 0.3f) {
                blendPixel(buf, x, y, scaleRGB(rgb(255, 255, 255), dim + 0.1f), 0.85f);
              }
            }
          }
        }
      }
    }
  }

  // Drain water stream & expanding micro-ripple
  int flowT = int(sec * 18.0f);
  for (int y = 34; y < 37; ++y) {
    int x = (y == 36) ? 20 : 19;
    float alpha = ((y * 3 + flowT) % 5 < 3) ? (0.1f + dim * 0.8f) : 0.35f;
    blendPixel(buf, x, y, bgr(0xfff0dc), alpha);
  }
  int rip = int(fmodf(sec * 6.0f, 5.0f));
  blendPixel(buf, 19 - rip, 37, rgb(225, 245, 255), (1.0f - rip * 0.2f) * 0.55f);
  blendPixel(buf, 20 + rip, 37, rgb(225, 245, 255), (1.0f - rip * 0.2f) * 0.55f);

  // Water sparkles
  int waveT = int(sec * 4.0f);
  for (int x = 4; x < 60; ++x) {
    for (int y = 36; y < 42; y += 2) {
      if (hashFloat(x + waveT, y, 31) > 0.86f) {
        blendPixel(buf, x, y, bgr(0xf5ebc8), 0.1f + dim * 0.5f);
      }
    }
  }

  // Drain splash
  blendPixel(buf, 18, 36, rgb(255, 255, 255), 0.6f);
  uint32_t sp = uint32_t(int(sec * 6.0f));
  blendPixel(buf, 21, 36, rgb(255, 255, 255), (sp & 1U) ? 0.6f : 0.2f);

  // Cozy potted tulip flower on left ledge (x=7..10, y=30..35)
  fillRect(buf, 7, 33, 4, 3, scaleRGB(rgb(186, 92, 54), dim + 0.15f));
  setPixel(buf, 8, 32, scaleRGB(rgb(64, 165, 68), dim + 0.15f));
  setPixel(buf, 9, 31, scaleRGB(rgb(64, 165, 68), dim + 0.15f));
  fillRect(buf, 8, 29, 2, 2, scaleRGB(rgb(255, 96, 134), dim + 0.2f));
  setPixel(buf, 9, 29, scaleRGB(rgb(255, 215, 110), dim + 0.2f));

  // Daytime fluttering golden butterfly OR nighttime warm fireflies!
  if (s_night < 0.45f) {
    float bx = 12.0f + fmodf(sec * 7.5f, 38.0f);
    float by = 18.0f + sinf(sec * 4.2f) * 4.5f;
    bool flap = ((ms / 130U) & 1U) == 0U;
    setPixel(buf, int(bx), int(by), rgb(255, 215, 58));
    setPixel(buf, int(bx) - 1, int(by) - (flap ? 1 : 0), rgb(255, 240, 128));
    setPixel(buf, int(bx) + 1, int(by) - (flap ? 1 : 0), rgb(255, 240, 128));
  } else {
    for (int i = 0; i < 4; ++i) {
      float fx = 10.0f + float(i * 13) + sinf(sec * 1.1f + float(i) * 1.8f) * 4.0f;
      float fy = 20.0f + float((i & 1) * 7) + cosf(sec * 1.4f + float(i)) * 3.0f;
      float glow = 0.45f + 0.55f * sinf(sec * 3.0f + float(i) * 2.1f);
      blendPixel(buf, int(fx), int(fy), rgb(232, 255, 115), glow);
    }
  }

  // Cat palette
  SpritePal pal[7] = {
    { 'K', rgb(70, 40, 28) },
    { 'O', rgb(250, 162, 62) },
    { 'o', rgb(206, 112, 36) },
    { 'W', rgb(255, 244, 228) },
    { 'E', rgb(40, 40, 40) },
    { 'P', rgb(255, 140, 160) },
    { 'k', rgb(60, 34, 26) }
  };
  float catDim = 1.0f - s_night * 0.35f;
  for (int i = 0; i < 7; ++i) {
    if (pal[i].key != 'E' && pal[i].key != 'k') pal[i].col = scaleRGB(pal[i].col, catDim);
  }

  // B-key playful reaction (4.5s): cat perks up, bouncing red yarn ball + floating pink hearts!
  uint32_t playElapsed = ms - s_playStartMs;
  if (s_playing && playElapsed >= 4500U) s_playing = false;

  int phase = int(fmodf(sec, 64.0f));
  if (s_playing) {
    if (playElapsed < 900U) {
      drawSprite(buf, 36, 31, CAT_STRETCH, 10, pal, 7, false);
    } else if (playElapsed < 2800U) {
      uint32_t gStep = uint32_t(int(sec * 5.0f));
      const char* const* spr = ((gStep & 1U) == 0U) ? CAT_GROOM_A : CAT_GROOM_B;
      drawSprite(buf, 42, 28, spr, 13, pal, 7, false);
    } else {
      drawSprite(buf, 42, 28, CAT_SIT, 13, pal, 7, false);
    }
    // Bouncing red yarn ball hopping playfully toward the cat
    float p = float(playElapsed) / 4500.0f;
    int yx = 24 + int(sinf(p * 6.28318f * 1.5f) * 9.0f);
    int yy = 38 - int(fabsf(sinf(p * 3.14159f * 6.0f)) * 7.0f);
    fillCircleAA(buf, float(yx), float(yy), 1.8f, rgb(245, 72, 118));
    setPixel(buf, yx - 1, yy - 1, rgb(255, 175, 200));
    // 3 floating pink pixel hearts (♥) rising above the cat!
    for (int i = 0; i < 3; ++i) {
      float hp = float(playElapsed) / 2200.0f - float(i) * 0.25f;
      if (hp > 0.0f && hp < 1.0f) {
        int hx = 46 + (i - 1) * 5 + int(sinf(hp * 6.0f + float(i)) * 1.5f);
        int hy = 25 - int(hp * 15.0f);
        float ha = 1.0f - hp;
        RGB hc = rgb(255, 96, 152);
        blendPixel(buf, hx - 1, hy, hc, ha);
        blendPixel(buf, hx + 1, hy, hc, ha);
        blendPixel(buf, hx - 1, hy + 1, hc, ha);
        blendPixel(buf, hx, hy + 1, hc, ha);
        blendPixel(buf, hx + 1, hy + 1, hc, ha);
        blendPixel(buf, hx, hy + 2, hc, ha);
      }
    }
  } else if (t.hour >= 7 && t.hour < 22 && phase >= 30) {
    if (phase < 35) {
      drawSprite(buf, 36, 31, CAT_STRETCH, 10, pal, 7, false);
    } else if (phase < 46) {
      uint32_t gStep = uint32_t(int(sec * 3.3f));
      const char* const* spr = ((gStep & 1U) == 0U) ? CAT_GROOM_A : CAT_GROOM_B;
      drawSprite(buf, 42, 28, spr, 13, pal, 7, false);
    } else {
      if (fmodf(sec, 3.7f) < 0.15f) pal[4].col = pal[1].col; // blink
      drawSprite(buf, 42, 28, CAT_SIT, 13, pal, 7, false);
    }
  } else {
    int sleepY = (sinf(sec * 1.4f) > 0.6f) ? 32 : 33;
    drawSprite(buf, 40, sleepY, CAT_SLEEP, 8, pal, 7, false);
    for (int i = 0; i < 2; ++i) {
      float p = fmodf(sec * 0.3f + float(i) * 0.5f, 1.0f);
      int zx = 54 + int(p * 5.0f);
      int zy = 30 - int(p * 10.0f);
      drawSmallTextShadow(buf, zx, zy, "Z", bgr(0xffdcd2), 1, nullptr);
    }
  }

  // Time & date on bottom wall
  char str[20];
  formatTime(str, t.hour, t.minute, true);
  RGB timeCol = lerpRGB(bgr(0x283c5a), bgr(0xaad2ec), s_night);
  drawLargeTextShadow(buf, (64 - largeTextWidth(str, 1)) / 2, 47, str, timeCol, 1, nullptr);

  sprintf(str, "%s %02d.%02d", weekdayStr(t.wday), t.month, t.day);
  RGB dateCol = lerpRGB(bgr(0x607896), bgr(0x82a0be), s_night);
  drawSmallTextShadow(buf, (64 - smallTextWidth(str, 1)) / 2, 59, str, dateCol, 1, nullptr);
}

void renderCity(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  static int s_lastMin = -1;
  static float s_night = 0.0f;
  static bool s_carActive = false;
  static bool s_carDirLeft = false;
  static uint32_t s_carStartMs = 0;
  static uint32_t s_nextCarMs = 0;
  static uint32_t s_rng = 0x13579bdfU;
  static uint32_t s_seenB = 0;
  struct CityFw { float cx, cy; uint32_t startMs; RGB col; bool active; };
  static CityFw s_fw[3];

  bool switched = false;
  uint16_t* bg = sharedBgBuf(8, &switched);
  if (switched) {
    s_lastMin = -1;
    s_carActive = false;
    s_nextCarMs = ms + 3000U;
    s_rng ^= ms + 0x9e3779b9U;
    for (int i = 0; i < 3; ++i) s_fw[i].active = false;
  }

  // B-key interaction: launch 3 colorful rooftop fireworks + express speeding car!
  if (consumeFaceAction(s_seenB, 6)) {
    static const RGB FW_COLS[3] = { {255,212,68}, {72,238,255}, {255,86,178} };
    for (int i = 0; i < 3; ++i) {
      s_fw[i] = {float(14 + i * 18 + int(g2Rand(s_rng) % 7) - 3), float(18 + (i & 1) * 7), ms + uint32_t(i * 220), FW_COLS[i], true};
    }
    s_carActive = true;
    s_carStartMs = ms;
    s_carDirLeft = (g2Rand(s_rng) & 1U) != 0U;
  }

  int minutesOfDay = t.hour * 60 + t.minute;
  if (s_lastMin != minutesOfDay) {
    buildCityBg(bg, minutesOfDay, s_night);
    s_lastMin = minutesOfDay;
  }

  memcpy(buf, bg, 4096 * sizeof(uint16_t));
  float sec = float(ms) / 1000.0f;

  // High-altitude blinking plane / drone gliding gently across sky
  int planeX = int(fmodf(sec * 5.2f, 84.0f)) - 10;
  int planeY = 20 + int(sinf(sec * 0.4f) * 2.0f);
  if (planeX >= 0 && planeX < 64) {
    blendPixel(buf, planeX, planeY, rgb(210, 225, 245), 0.55f);
    if (((ms / 380U) & 1U) == 0U) setPixel(buf, planeX + 1, planeY, rgb(255, 58, 58));
  }

  // Blinking red aviation beacons on skyscraper spires
  if (fmodf(sec, 1.5f) < 0.55f) {
    setPixel(buf, 11, 25, rgb(255, 46, 46));
    setPixel(buf, 33, 21, rgb(255, 46, 46));
    setPixel(buf, 52, 24, rgb(255, 46, 46));
  }

  // 2nd lane steady ambient traffic (crimson taillights moving left)
  int lane2X = 70 - int(fmodf(sec * 13.0f, 80.0f));
  if (lane2X >= -4 && lane2X < 64) {
    fillRect(buf, lane2X, 57, 4, 1, rgb(85, 95, 128));
    blendPixel(buf, lane2X + 4, 57, rgb(255, 52, 52), 0.75f);
    blendPixel(buf, lane2X - 1, 57, rgb(255, 240, 180), 0.45f + s_night * 0.45f);
  }

  // Passing car state machine
  if (!s_carActive && int32_t(ms - s_nextCarMs) >= 0) {
    s_carActive = true;
    s_carStartMs = ms;
    s_carDirLeft = (g2Rand(s_rng) & 1U) != 0U;
  }
  if (s_carActive) {
    float elapsed = float(uint32_t(ms - s_carStartMs)) / 1000.0f;
    float carX = -8.0f + elapsed * 24.0f;
    if (s_carDirLeft) carX = 64.0f - carX;
    int ix = int(carX);

    RGB bodyCol = bgr(0x3c46dc);
    fillRect(buf, ix, 59, 7, 2, bodyCol);
    fillRect(buf, ix + 2, 58, 3, 1, scaleRGB(bodyCol, 0.8f));
    setPixel(buf, ix + 1, 61, bgr(0x0f0f0f));
    setPixel(buf, ix + 5, 61, bgr(0x0f0f0f));

    int headX = s_carDirLeft ? (ix - 1) : (ix + 7);
    int headDir = s_carDirLeft ? -1 : 1;
    blendPixel(buf, headX, 59, bgr(0xaaf0ff), 0.35f + s_night * 0.65f);
    blendPixel(buf, headX + headDir, 59, bgr(0xaaf0ff), s_night * 0.45f);
    // Warm crimson brake/taillight
    int tailX = s_carDirLeft ? (ix + 6) : ix;
    setPixel(buf, tailX, 59, rgb(255, 48, 48));

    if (carX > 72.0f || carX < -9.0f) {
      s_carActive = false;
      s_nextCarMs = ms + 7000U + (g2Rand(s_rng) % 10000U);
    }
  }

  // B-key rooftop fireworks bursts
  for (int i = 0; i < 3; ++i) {
    if (!s_fw[i].active) continue;
    int32_t fe = int32_t(ms - s_fw[i].startMs);
    if (fe < 0) continue;
    float p = float(fe) / 950.0f;
    if (p >= 1.0f) { s_fw[i].active = false; continue; }
    float a = 1.0f - p;
    for (int k = 0; k < 12; ++k) {
      float ang = float(k) * 0.5236f;
      float r = p * 10.5f;
      int fx = int(s_fw[i].cx + cosf(ang) * r);
      int fy = int(s_fw[i].cy + sinf(ang) * r + p * p * 4.0f);
      blendPixel(buf, fx, fy, s_fw[i].col, a);
    }
    if (p < 0.25f) fillCircleAA(buf, s_fw[i].cx, s_fw[i].cy, 2.0f * (1.0f - p * 4.0f), rgb(255, 255, 240));
  }

  // Time & date at top
  char str[20];
  formatTime(str, t.hour, t.minute, true);
  RGB shadowCol = lerpRGB(bgr(0x783c28), bgr(0x140505), s_night);
  drawLargeTextShadow(buf, (64 - largeTextWidth(str, 1)) / 2, 3, str, rgb(255, 255, 255), 1, &shadowCol);

  sprintf(str, "%s %02d.%02d", weekdayStr(t.wday), t.month, t.day);
  drawSmallTextShadow(buf, (64 - smallTextWidth(str, 1)) / 2, 15, str, bgr(0xfff0eb), 1, &shadowCol);
}

} // namespace ogfx
