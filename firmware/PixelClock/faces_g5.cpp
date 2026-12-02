#include "original_gfx.h"

namespace ogfx {
namespace {

static const uint8_t BAYER4[16] = {
  0, 8, 2, 10,
  12, 4, 14, 6,
  3, 11, 1, 9,
  15, 7, 13, 5
};

static inline RGB getPixel(const uint16_t* buf, int x, int y) {
  if ((unsigned)x >= 64U || (unsigned)y >= 64U) return rgb(0, 0, 0);
  return from565(buf[y * 64 + x]);
}

static RGB ditherPalette(const RGB* pal, int count, float t, int x, int y) {
  if (t < 0.0f) t = 0.0f;
  else if (t > 1.0f) t = 1.0f;
  float pos = float(count - 1) * t;
  int idx = int(pos);
  if (idx < count - 1) {
    float frac = 0.5f + ((pos - float(idx)) - 0.5f) * 4.0f;
    if (frac >= 0.0f) {
      if (frac > 1.0f) frac = 1.0f;
      if (float(BAYER4[(x & 3) + (y & 3) * 4]) + 0.5f < frac * 16.0f) {
        idx += 1;
      }
    }
    return pal[idx];
  }
  return pal[count - 1];
}

static float valueNoise(float x, float y, int seed) {
  int ix = int(floorf(x));
  int iy = int(floorf(y));
  float fx = x - float(ix);
  float fy = y - float(iy);
  float u = fx * fx * (3.0f - 2.0f * fx);
  float v = fy * fy * (3.0f - 2.0f * fy);
  float a = hashFloat(ix, iy, seed);
  float b = hashFloat(ix + 1, iy, seed);
  float c = hashFloat(ix, iy + 1, seed);
  float d = hashFloat(ix + 1, iy + 1, seed);
  return a + (b - a) * u + (c - a) * v + ((a - b - c) + d) * u * v;
}

struct CloudPuff {
  float x, y, r;
};

static void drawClouds(uint16_t* buf, const CloudPuff* puffs, int count,
                       RGB cLight, RGB cMid, RGB cDark, float maxY, int seed) {
  for (int y = 0; y < 64; ++y) {
    float fy = float(y);
    if (fy > maxY) continue;
    for (int x = 0; x < 64; ++x) {
      float fx = float(x);
      float nx = fx * 0.35f;
      float ny = fy * 0.35f;
      float minD = 9.0f;
      float minSD = 9.0f;
      for (int i = 0; i < count; ++i) {
        float r = (0.85f + valueNoise(nx, ny, seed) * 0.3f) * puffs[i].r;
        float dx = fx - puffs[i].x;
        float dy = fy - puffs[i].y;
        float d = sqrtf(dy * dy + dx * dx) / r;
        minD = fminf(minD, d);
        float sdx = dx + r * 0.35f;
        float sdy = dy + r * 0.45f;
        float sd = sqrtf(sdy * sdy + sdx * sdx) / r;
        minSD = fminf(minSD, sd);
      }
      if (minD < 1.0f) {
        RGB col = cLight;
        if (minSD >= 0.78f) {
          col = (minSD < 1.0f) ? cMid : cDark;
        }
        if (fy > maxY - 3.0f && col.r == cLight.r && col.g == cLight.g) {
          col = cMid;
        }
        setPixel(buf, x, y, col);
      }
    }
  }
}

static void drawSceneTime(uint16_t* buf, const TimeInfo& t, int x, int y, RGB fg, RGB outline) {
  char s[16];
  formatTime(s, t.hour, t.minute, true);
  if (x < 0) {
    int w = largeTextWidth(s, 1);
    x = (64 - w) / 2;
  }
  static const int OFF[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  for (int i = 0; i < 4; ++i) {
    drawLargeText(buf, x + OFF[i][0], y + OFF[i][1], s, outline, 1);
  }
  drawLargeText(buf, x + 1, y + 1, s, outline, 1);
  drawLargeText(buf, x, y, s, fg, 1);
}

// ============================= Rooftop (42011608 / 420142e4) =============================

static void buildRooftopBg(uint16_t* bg) {
  static const RGB SKY_PAL[6] = {
    {0x5c, 0x46, 0x80},
    {0x74, 0x4e, 0x88},
    {0x92, 0x58, 0x8c},
    {0xb0, 0x62, 0x8a},
    {0xcc, 0x70, 0x84},
    {0xe2, 0x84, 0x80}
  };
  for (int y = 0; y < 64; ++y) {
    float t = float(y) / 56.0f;
    for (int x = 0; x < 64; ++x) {
      setPixel(bg, x, y, ditherPalette(SKY_PAL, 6, t, x, y));
    }
  }
  fillCircleAA(bg, 25.0f, 22.0f, 3.6f, bgr(0x8c84e8));
  fillCircleAA(bg, 26.2f, 23.0f, 2.4f, bgr(0x7e6cd4));
  bg[0x517] = 0xf514;

  // Left building
  fillRect(bg, 4, 40, 16, 24, bgr(0x342646));
  fillRect(bg, 20, 38, 9, 26, bgr(0x2c5cf6));
  fillRect(bg, 20, 38, 9, 2, bgr(0x4680ff));
  fillRect(bg, 4, 39, 16, 1, bgr(0x463c6e));
  for (int y = 43; y < 68; y += 5) {
    for (int x = 6; x < 21; x += 3) {
      fillRect(bg, x, y, 1, 3, bgr(0x221428));
      setPixel(bg, x + 1, y, bgr(0x3e325a));
    }
  }
  for (int y = 42; y < 67; y += 5) {
    fillRect(bg, 23, y, 1, 3, bgr(0x1e2896));
    fillRect(bg, 26, y, 1, 3, bgr(0x1e2896));
  }

  // Right building
  fillRect(bg, 34, 28, 13, 36, bgr(0x342646));
  fillRect(bg, 47, 26, 17, 38, bgr(0x2c5cf6));
  fillRect(bg, 47, 26, 17, 2, bgr(0x4680ff));
  fillRect(bg, 34, 27, 13, 1, bgr(0x463c6e));
  for (int y = 31; y < 66; y += 5) {
    for (int x = 36; x < 48; x += 3) {
      fillRect(bg, x, y, 1, 3, bgr(0x221428));
      setPixel(bg, x + 1, y, bgr(0x3e325a));
    }
  }
  for (int y = 31; y < 66; y += 5) {
    for (int x = 50; x < 66; x += 4) {
      fillRect(bg, x, y, 2, 3, bgr(0x2030a8));
    }
  }

  // Foreground rooftop & parapet
  fillRect(bg, 0, 54, 34, 10, bgr(0x2a1c34));
  for (int x = 2; x < 34; x += 4) {
    fillRect(bg, x, 57, 2, 2, bgr(0x1e1224));
  }

  // Railing posts & bar
  for (int x = 4; x < 30; x += 2) {
    setPixel(bg, x, (x < 20) ? 39 : 37, bgr(0x2e203c));
  }
  fillRect(bg, 4, 38, 25, 1, bgr(0x2e203c));

  // Left antenna
  fillRect(bg, 14, 30, 1, 9, bgr(0x2a1c34));
  fillRect(bg, 11, 31, 7, 1, bgr(0x2a1c34));
  fillRect(bg, 12, 33, 5, 1, bgr(0x2a1c34));
  fillRect(bg, 10, 29, 2, 1, bgr(0x2a1c34));

  // Right antennas
  fillRect(bg, 56, 12, 1, 14, bgr(0x2a1c34));
  fillRect(bg, 53, 14, 7, 1, bgr(0x2a1c34));
  fillRect(bg, 54, 17, 5, 1, bgr(0x2a1c34));
  fillRect(bg, 52, 20, 9, 1, bgr(0x2a1c34));
  fillRect(bg, 60, 18, 1, 8, bgr(0x2a1c34));
  fillRect(bg, 59, 18, 3, 1, bgr(0x2a1c34));
}

// ============================= Gulls (42013df4 / 4201463c) =============================

static void buildGullsBg(uint16_t* bg) {
  static const RGB SKY_PAL[7] = {
    {0x56, 0x60, 0xa4},
    {0x66, 0x74, 0xb2},
    {0x78, 0x8a, 0xbe},
    {0x8e, 0xa2, 0xca},
    {0xa6, 0xba, 0xd4},
    {0xbe, 0xce, 0xdc},
    {0xd4, 0xde, 0xe2}
  };
  for (int y = 0; y < 45; ++y) {
    float t = float(y) / 44.0f;
    for (int x = 0; x < 64; ++x) {
      setPixel(bg, x, y, ditherPalette(SKY_PAL, 7, t, x, y));
    }
  }
  for (int x = 4; x < 30; ++x) {
    if (valueNoise(float(x) * 0.2f, 0.0f, 4) > 0.35f) {
      setPixel(bg, x, 38, bgr(0xeeece8));
    }
  }
  for (int x = 8; x < 22; ++x) {
    setPixel(bg, x, 39, bgr(0xe8e2dc));
  }
  static const CloudPuff PUFFS[6] = {
    {46.0f, 36.0f, 7.0f},
    {54.0f, 33.0f, 7.0f},
    {61.0f, 37.0f, 6.0f},
    {40.0f, 40.0f, 5.0f},
    {50.0f, 39.0f, 6.0f},
    {57.0f, 30.0f, 4.0f}
  };
  drawClouds(bg, PUFFS, 6, bgr(0xfcfcfa), bgr(0xeee6de), bgr(0xdcc6ba), 43.0f, 11);

  for (int y = 45; y < 64; ++y) {
    float t = float(y - 45) / 18.0f;
    for (int x = 0; x < 64; ++x) {
      RGB c = lerpRGB(bgr(0x462e2a), bgr(0x221412), t);
      if ((y % 3 == 0) && hashFloat(x >> 2, y, 6) > 0.6f) {
        c = lerpRGB(c, bgr(0x6e4c46), 0.5f);
      }
      setPixel(bg, x, y, c);
    }
  }
  for (int x = 0; x < 64; ++x) {
    setPixel(bg, x, 45, bgr(0x84625a));
  }
}

// ============================= Station (420138f8 / 420149f4) =============================

static void buildStationBg(uint16_t* bg) {
  for (int y = 0; y < 48; ++y) {
    float t = float(y) / 47.0f;
    RGB c = lerpRGB(bgr(0xeca846), bgr(0xf4d296), t);
    for (int x = 0; x < 64; ++x) {
      setPixel(bg, x, y, c);
    }
  }
  static const CloudPuff PUFFS[10] = {
    {14.0f, 28.0f, 11.0f},
    {26.0f, 18.0f, 12.0f},
    {40.0f, 24.0f, 10.0f},
    {10.0f, 14.0f, 8.0f},
    {36.0f, 8.0f, 9.0f},
    {52.0f, 30.0f, 8.0f},
    {22.0f, 34.0f, 8.0f},
    {48.0f, 14.0f, 7.0f},
    {6.0f, 36.0f, 6.0f},
    {60.0f, 36.0f, 5.0f}
  };
  drawClouds(bg, PUFFS, 10, bgr(0xffffff), bgr(0xfceede), bgr(0xf0d0aa), 41.0f, 21);

  fillRect(bg, 54, 6, 3, 1, bgr(0xffffff));
  fillRect(bg, 53, 7, 6, 1, bgr(0xfcf2e6));
  fillRect(bg, 2, 4, 2, 1, bgr(0xffffff));

  for (int x = 0; x < 64; ++x) {
    setPixel(bg, x, 42, bgr(0xdeb06e));
    setPixel(bg, x, 43, bgr(0xd2964e));
    setPixel(bg, x, 44, bgr(0xc88840));
    setPixel(bg, x, 45, bgr(0xbe7c38));
  }

  fillRect(bg, 0, 46, 64, 4, bgr(0x707478));
  fillRect(bg, 0, 49, 64, 1, bgr(0x54565a));
  fillRect(bg, 0, 50, 64, 14, bgr(0xc8cece));
  fillRect(bg, 0, 50, 64, 1, bgr(0xe6ecec));
  fillRect(bg, 0, 52, 64, 1, bgr(0x50c8e8));

  for (int x = 0; x < 64; ++x) {
    for (int y = 56; y < 64; ++y) {
      if (hashFloat(x, y, 3) > 0.9f) {
        setPixel(bg, x, y, bgr(0xb6baba));
      }
    }
  }

  fillRect(bg, 16, 36, 24, 2, bgr(0x8a8480));
  fillRect(bg, 16, 38, 24, 1, bgr(0x6c6460));
  fillRect(bg, 18, 39, 1, 13, bgr(0x78726e));
  fillRect(bg, 37, 39, 1, 13, bgr(0x78726e));
  fillRect(bg, 22, 47, 12, 1, bgr(0x506e96));
  fillRect(bg, 23, 48, 1, 3, bgr(0x465a78));
  fillRect(bg, 32, 48, 1, 3, bgr(0x465a78));
  fillRect(bg, 6, 33, 1, 19, bgr(0x605a5a));
  fillRect(bg, 4, 35, 5, 1, bgr(0x605a5a));

  for (int x = 0; x < 64; ++x) {
    float wy = 36.5f + sinf(((float(x) - 6.0f) / 58.0f) * 3.14159f) * 3.0f;
    setPixel(bg, x, int(wy), bgr(0x564a46));
    setPixel(bg, x, int(wy + 2.5f), bgr(0x645854));
  }
}

// ============================= Windows (42011b24 / 42014d54) =============================

static void buildWindowsBg(uint16_t* bg) {
  for (int y = 0; y < 64; ++y) {
    float f = float(y) / 40.0f;
    RGB c = lerpRGB(bgr(0x301e0e), bgr(0x684614), f * f);
    for (int x = 0; x < 64; ++x) {
      setPixel(bg, x, y, c);
    }
  }
  for (int i = 0; i < 26; ++i) {
    int sx = int(hash3(i, 1, 3) & 63U);
    int sy = int(hash3(i, 2, 3) % 24U);
    setPixel(bg, sx, sy, bgr(0xb4a496));
  }
  fillCircleAA(bg, 31.5f, 5.5f, 2.7f, bgr(0xcec0aa));
  bg[0x15f] = 0xcedc;
  bg[0x120] = 0xd73d;
  bg[0x1a0] = 0x8d36;
}

// ============================= Arch (42011c44 / 4201528c) =============================

static bool inArch(float x, float y) {
  if (x < 17.0f || x > 47.0f) return false;
  if (y < 22.0f) {
    float dx = x - 32.0f;
    float dy = y - 22.0f;
    return (dy * dy + dx * dx) < 240.25f;
  }
  return true;
}

static void buildArchBg(uint16_t* bg) {
  static const RGB SEA_PAL[3] = {
    {0x3c, 0x96, 0xdc},
    {0x24, 0x78, 0xc8},
    {0x1a, 0x64, 0xb4}
  };
  for (int y = 0; y < 64; ++y) {
    for (int x = 0; x < 64; ++x) {
      RGB c;
      if (!inArch(float(x), float(y))) {
        c = (x < 32) ? rgb(0xde, 0xe4, 0xf2) : rgb(0xf2, 0xf2, 0xf8);
        float dx = float(x - 32);
        float dy = float(y - 22);
        if (y < 22 && sqrtf(dy * dy + dx * dx) < 17.5f) {
          c = rgb(0xcc, 0xd6, 0xec);
        }
      } else {
        if (y < 36) {
          c = lerpRGB(bgr(0xe6b076), bgr(0xf4e0c0), float(y - 6) / 30.0f);
        } else if (y < 44) {
          c = ditherPalette(SEA_PAL, 3, float(y - 36) / 7.0f, x, y);
        } else {
          c = bgr(0xf6e4d6);
        }
        if (x < 20 && y > 22) {
          c = rgb(0xc4, 0xd4, 0xee);
        }
      }
      setPixel(bg, x, y, c);
    }
  }
  for (int x = 17; x < 48; ++x) {
    if (inArch(float(x), 36.0f)) {
      setPixel(bg, x, 36, bgr(0xf0d6aa));
    }
  }

  // Whitewashed buildings inside the arch
  fillRect(bg, 20, 28, 5, 18, bgr(0xfcf6f4));
  fillRect(bg, 20, 28, 1, 18, bgr(0xf0dace));
  fillRect(bg, 19, 31, 7, 1, bgr(0xb4a096));
  fillRect(bg, 20, 32, 6, 1, bgr(0x88685a));
  fillRect(bg, 22, 34, 1, 4, bgr(0xaa5a28));
  fillRect(bg, 23, 40, 1, 6, bgr(0xa05024));
  fillRect(bg, 42, 39, 6, 7, bgr(0xfcf6f4));
  fillRect(bg, 42, 39, 1, 7, bgr(0xf0dace));
  fillRect(bg, 45, 41, 1, 2, bgr(0xb46432));
  fillRect(bg, 38, 44, 4, 1, bgr(0xf8eae2));
  fillRect(bg, 37, 45, 5, 1, bgr(0xf0d6c8));

  // Cobblestone ground
  for (int y = 44; y < 64; ++y) {
    float fy = float(y);
    for (int x = 0; x < 64; ++x) {
      float fx = float(x);
      if (y > 55 || inArch(fx, fy)) {
        float n = valueNoise(fx * 0.35f, fy * 0.5f, 53);
        RGB c;
        if (n > 0.55f) c = rgb(0xe2, 0xec, 0xfa);
        else if (n <= 0.38f) c = rgb(0x78, 0x9c, 0xd6);
        else c = rgb(0xb0, 0xc6, 0xec);
        if (y > 55 && !inArch(fx, fy)) {
          c = scaleRGB(c, 0.85f);
        }
        setPixel(bg, x, y, c);
      }
    }
  }
  for (int i = 44; i < 50; i += 2) {
    fillRect(bg, i, i + 14, 20, 1, bgr(0xc48246));
  }

  // Left vine stem
  for (int y = 24; y < 58; ++y) {
    int dx = int(sinf(float(y) * 0.15f) * 1.5f);
    fillRect(bg, dx + 2, y, 2, 1, bgr(0x344060));
    setPixel(bg, dx + 4, y, bgr(0x282e46));
  }

  // Bougainvillea canopy (Voronoi petals)
  static const RGB FLOWERS[5] = {
    {0x78, 0x08, 0x46},
    {0xb2, 0x10, 0x68},
    {0xe0, 0x1e, 0x86},
    {0xf8, 0x4e, 0xb0},
    {0xff, 0x9c, 0xd6}
  };
  for (int y = 0; y < 64; ++y) {
    float fy = float(y);
    float ny = fy * 0.3f;
    int gy = y / 5;
    for (int x = 0; x < 64; ++x) {
      float fx = float(x);
      float n = valueNoise(fx * 0.3f, ny, 51) * 4.0f;
      bool inCanopy = false;
      if (fy < 2.0f + n * 0.8f) {
        inCanopy = true;
      } else {
        float leftEdge = 0.0f;
        if (y < 10) leftEdge = 21.0f - ny;
        else if (y < 24) leftEdge = 18.0f - float(y - 10) * 0.5f;
        else if (y <= 31) leftEdge = 11.0f - float(y - 24) * 1.2f;
        if (fx < (n + leftEdge) - 2.0f) {
          inCanopy = true;
        } else {
          float n2 = valueNoise(fx * 0.4f, 1.0f, 52);
          if (x >= 35 && x < 50) {
            float taper = (x < 40) ? float(40 - x) * 0.8f : 0.0f;
            if (fy < (5.0f + n2 * 4.0f + n * 0.5f) - taper) {
              inCanopy = true;
            }
          }
          if (!inCanopy && y >= 7 && y < 60) {
            float rightEdge = (y > 46) ? (55.0f + float(y - 46) * 0.6f) : 55.0f;
            if (fx > rightEdge - n) {
              inCanopy = true;
            }
          }
        }
      }
      if (!inCanopy) continue;

      int gx = x / 5;
      float minD = 9.0f;
      float bestDx = 0.0f;
      float bestDy = 0.0f;
      for (int cy = gy - 1; cy <= gy + 1; ++cy) {
        for (int cx = gx - 1; cx <= gx + 1; ++cx) {
          float px = float(cx * 5) + hashFloat(cx, cy, 54) * 5.0f;
          float py = float(cy * 5) + hashFloat(cx, cy, 55) * 5.0f;
          float dx = fx - px;
          float dy = fy - py;
          float d = sqrtf(dy * dy + dx * dx);
          if (d < minD) {
            minD = d;
            bestDx = dx;
            bestDy = dy;
          }
        }
      }
      float shade = (hashFloat(x, y, 56) - 0.5f) * 0.4f - (bestDx + bestDy) * 0.25f;
      int idx = 4;
      if (shade <= 0.7f) {
        idx = 3;
        if (shade <= 0.15f) {
          idx = 2;
          if (shade <= -0.4f) {
            idx = (shade > -0.9f) ? 1 : 0;
          }
        }
      }
      RGB col = FLOWERS[idx];
      if (minD > 3.4f) {
        col = (hashFloat(x, y, 57) > 0.5f) ? rgb(0x28, 0x46, 0x2e) : FLOWERS[0];
      }
      if (x > 50 && minD > 2.6f && hashFloat(x, y, 58) > 0.7f) {
        col = bgr(0x40a064);
      }
      setPixel(bg, x, y, col);
    }
  }

  // Potted plant at bottom-left
  fillRect(bg, 4, 55, 7, 7, bgr(0x3478b8));
  fillRect(bg, 5, 62, 5, 1, bgr(0x24548c));
  fillRect(bg, 4, 55, 2, 7, bgr(0x4a98d6));
  for (int i = 0; i < 16; ++i) {
    int px = int(hash3(i, 1, 9) % 11U) + 2;
    int py = int(hash3(i, 2, 9) % 5U) + 50;
    RGB pc = ((i & 3) == 0) ? rgb(0x3c, 0x82, 0x3c) : FLOWERS[(i % 3) + 2];
    setPixel(bg, px, py, pc);
  }
}

// ============================= Pole (420127b4 / 420157a8) =============================

static int polePeriod(int hour24) {
  if ((unsigned)(hour24 - 7) <= 9U) return 0; // 7..16: day
  if ((unsigned)(hour24 - 17) < 2U || (unsigned)(hour24 - 5) < 2U) return 1; // 5..6, 17..18: dawn/dusk
  return 2; // 19..4: night
}

static void extendWireEnd(float* px, float* py) {
  float x = *px;
  if (x <= 0.0f) {
    *px = x - 12.0f;
  } else if (x >= 64.0f) {
    *px = x - 12.0f;
  } else if (*py >= 64.0f) {
    *py = *py + 6.0f;
  }
}

static inline void polePixel(uint16_t* buf, uint8_t* skyMask, int x, int y, RGB c) {
  int sx = x + 12;
  int sy = y - 6;
  if ((unsigned)sx < 64U && (unsigned)sy < 64U) {
    setPixel(buf, sx, sy, c);
    skyMask[sy * 64 + sx] = 0;
  }
}

static void poleWire(uint16_t* buf, uint8_t* skyMask, float x0, float y0, float x1, float y1, float sag, RGB c) {
  extendWireEnd(&x0, &y0);
  extendWireEnd(&x1, &y1);
  int steps = (int(fabsf(x1 - x0) + fabsf(y1 - y0)) + 1) * 2;
  float sag4 = sag * 4.0f;
  for (int i = 0; i <= steps; ++i) {
    float t = float(i) / float(steps);
    int px = int(floorf(x0 + (x1 - x0) * t + 0.5f));
    int py = int(floorf(y0 + (y1 - y0) * t + sag4 * t * (1.0f - t) + 0.5f));
    polePixel(buf, skyMask, px, py, c);
  }
}

static void buildPoleBg(uint16_t* bg, uint8_t* skyMask, int period) {
  memset(skyMask, 1, 4096);
  RGB skyTop, skyBot;
  if (period == 0) {
    skyTop = rgb(0x28, 0x54, 0x82);
    skyBot = rgb(0x68, 0x94, 0xb6);
  } else if (period == 1) {
    skyTop = rgb(0x46, 0x4a, 0x80);
    skyBot = rgb(0xec, 0x96, 0x6e);
  } else {
    skyTop = rgb(0x0a, 0x10, 0x24);
    skyBot = rgb(0x1e, 0x2a, 0x4a);
  }
  RGB skyPal[4] = {
    skyTop,
    lerpRGB(skyTop, skyBot, 0.33f),
    lerpRGB(skyTop, skyBot, 0.66f),
    skyBot
  };
  for (int y = 0; y < 64; ++y) {
    float t = float(y) / 63.0f;
    for (int x = 0; x < 64; ++x) {
      setPixel(bg, x, y, ditherPalette(skyPal, 4, t, x, y));
    }
  }
  if (period == 2) {
    for (int i = 0; i < 24; ++i) {
      int sx = int(hash3(i, 1, 2) & 63U);
      int sy = int(hash3(i, 2, 2) % 40U);
      setPixel(bg, sx, sy, bgr(0xd2b4aa));
    }
  }

  float lit = (period == 0) ? 1.0f : ((period == 1) ? 0.75f : 0.4f);
  RGB wireDark = (period == 2) ? rgb(4, 6, 12) : rgb(14, 16, 24);
  RGB wireMid = (period == 2) ? rgb(16, 20, 34) : rgb(40, 44, 56);
  RGB wireLight = scaleRGB(rgb(0xc4, 0xce, 0xdc), lit);

  // Background wires
  poleWire(bg, skyMask, 0.0f, 2.0f, 40.0f, 36.0f, 2.0f, wireDark);
  poleWire(bg, skyMask, 0.0f, 12.0f, 30.0f, 9.0f, -1.0f, wireMid);
  poleWire(bg, skyMask, 26.0f, 12.0f, 0.0f, 50.0f, 3.0f, wireDark);
  poleWire(bg, skyMask, 30.0f, 12.0f, 4.0f, 64.0f, 2.0f, wireDark);
  poleWire(bg, skyMask, 36.0f, 12.0f, 14.0f, 64.0f, 2.0f, wireMid);
  poleWire(bg, skyMask, 0.0f, 31.0f, 64.0f, 30.0f, 1.5f, wireDark);
  poleWire(bg, skyMask, 0.0f, 32.0f, 64.0f, 31.0f, 1.5f, wireDark);
  poleWire(bg, skyMask, 0.0f, 33.0f, 64.0f, 32.0f, 1.5f, wireMid);
  poleWire(bg, skyMask, 0.0f, 26.0f, 64.0f, 22.0f, 2.0f, wireMid);
  poleWire(bg, skyMask, 64.0f, 6.0f, 44.0f, 30.0f, 2.0f, wireDark);
  poleWire(bg, skyMask, 64.0f, 16.0f, 44.0f, 34.0f, 1.0f, wireDark);
  poleWire(bg, skyMask, 64.0f, 40.0f, 44.0f, 37.0f, 2.0f, wireDark);
  poleWire(bg, skyMask, 0.0f, 44.0f, 64.0f, 52.0f, 3.0f, wireDark);
  poleWire(bg, skyMask, 10.0f, 64.0f, 64.0f, 46.0f, -2.0f, wireMid);
  poleWire(bg, skyMask, 64.0f, 58.0f, 30.0f, 50.0f, 2.0f, wireDark);
  poleWire(bg, skyMask, 0.0f, 20.0f, 34.0f, 28.0f, 2.0f, wireLight);
  poleWire(bg, skyMask, 64.0f, 27.0f, 46.0f, 26.0f, 1.0f, wireLight);

  // Main pole shaft
  for (int y = 6; y < 64; ++y) {
    polePixel(bg, skyMask, 40, y, scaleRGB(rgb(0xde, 0xcc, 0xb8), lit));
    polePixel(bg, skyMask, 41, y, scaleRGB(rgb(0xc4, 0xb2, 0xa0), lit));
    polePixel(bg, skyMask, 42, y, scaleRGB(rgb(0xa6, 0x94, 0x84), lit));
    polePixel(bg, skyMask, 43, y, scaleRGB(rgb(0x7e, 0x6e, 100), lit));
  }
  for (int y = 50; y < 64; y += 2) {
    polePixel(bg, skyMask, 40, y, scaleRGB(rgb(0x50, 100, 0x96), lit));
    polePixel(bg, skyMask, 41, y, scaleRGB(rgb(0x3c, 0x50, 0x82), lit));
    polePixel(bg, skyMask, 42, y, scaleRGB(rgb(0x32, 0x46, 0x78), lit));
  }

  // Top bracket
  for (int y = 1; y < 9; ++y) {
    polePixel(bg, skyMask, 44, y, scaleRGB(rgb(0xaa, 0x6e, 0x46), lit));
    polePixel(bg, skyMask, 47, y, scaleRGB(rgb(0x96, 0x60, 0x3c), lit));
  }
  for (int x = 44; x < 48; ++x) {
    polePixel(bg, skyMask, x, 1, scaleRGB(rgb(0xbe, 0x82, 0x50), lit));
  }

  // Upper & lower crossarms
  for (int x = 22; x < 48; ++x) {
    polePixel(bg, skyMask, x, 10, scaleRGB(rgb(0xe0, 0xd2, 0xc4), lit));
    polePixel(bg, skyMask, x, 11, scaleRGB(rgb(0x96, 0x78, 100), lit));
  }
  for (int x = 24; x < 46; ++x) {
    polePixel(bg, skyMask, x, 14, scaleRGB(rgb(0xd2, 0xc2, 0xb2), lit));
    polePixel(bg, skyMask, x, 15, scaleRGB(rgb(0x82, 0x68, 0x5a), lit));
  }

  // Insulators
  static const int INS[5][2] = {{24, 9}, {30, 9}, {35, 9}, {26, 17}, {33, 17}};
  for (int i = 0; i < 5; ++i) {
    int ix = INS[i][0];
    int iy = INS[i][1];
    for (int k = 0; k < 5; ++k) {
      int dx = (iy > 11) ? -(k / 2) : (k / 2);
      int dy = (iy < 12) ? -k : k;
      RGB c = ((k & 1) == 0) ? scaleRGB(rgb(0x46, 0x4a, 0x56), lit)
                             : scaleRGB(rgb(0x1e, 0x20, 0x28), lit);
      polePixel(bg, skyMask, ix + dx, iy + dy, c);
      polePixel(bg, skyMask, ix + dx + 1, iy + dy, scaleRGB(rgb(0x14, 0x16, 0x1e), lit));
    }
  }

  // Diagonal brace
  for (int x = 21; x < 24; ++x) {
    polePixel(bg, skyMask, x, x - 9, scaleRGB(rgb(0xf0, 0xf0, 0xec), lit));
  }

  // Cylindrical transformer
  for (int y = 36; y < 46; ++y) {
    for (int x = 31; x < 39; ++x) {
      RGB c = lerpRGB(scaleRGB(rgb(0xec, 0xee, 0xf0), lit),
                      scaleRGB(rgb(0x82, 0x88, 0x92), lit),
                      float(x - 31) / 7.0f);
      if ((y - 36) % 3 == 2) c = scaleRGB(c, 0.85f);
      polePixel(bg, skyMask, x, y, c);
    }
  }
  for (int x = 30; x < 40; ++x) {
    polePixel(bg, skyMask, x, 35, scaleRGB(rgb(200, 0xcc, 0xd2), lit));
  }
  for (int y = 32; y < 36; ++y) {
    polePixel(bg, skyMask, 32, y, scaleRGB(rgb(0x28, 0x28, 0x30), lit));
    polePixel(bg, skyMask, 36, y, scaleRGB(rgb(0x28, 0x28, 0x30), lit));
  }

  // Side junction box
  for (int y = 39; y < 44; ++y) {
    polePixel(bg, skyMask, 27, y, scaleRGB(rgb(0xec, 0xe6, 0xdc), lit));
    polePixel(bg, skyMask, 28, y, scaleRGB(rgb(0xaa, 0xa0, 0x96), lit));
  }
  polePixel(bg, skyMask, 27, 38, scaleRGB(rgb(200, 0x50, 0x28), lit));

  // Support bars
  for (int x = 18; x < 44; ++x) {
    int y = (x < 30) ? (47 + ((30 - x) >> 2)) : 47;
    polePixel(bg, skyMask, x, y, scaleRGB(rgb(200, 0x96, 0x78), lit));
  }
  for (int x = 22; x < 40; ++x) {
    polePixel(bg, skyMask, x, 52, scaleRGB(rgb(0x3c, 0x6e, 0xaa), lit));
  }
  for (int x = 16; x < 40; ++x) {
    polePixel(bg, skyMask, x, 55, scaleRGB(rgb(0x38, 100, 0xa0), lit));
    polePixel(bg, skyMask, x, 56, scaleRGB(rgb(0x24, 0x46, 0x78), lit));
  }
  for (int x = 12; x < 40; ++x) {
    polePixel(bg, skyMask, x, 59, scaleRGB(rgb(0x3c, 0x6c, 0xa8), lit));
    polePixel(bg, skyMask, x, 60, scaleRGB(rgb(0x26, 0x4a, 0x7e), lit));
  }

  // Foreground wires & coiled cable loops
  poleWire(bg, skyMask, 25.0f, 5.0f, 22.0f, 30.0f, 0.0f, wireDark);
  poleWire(bg, skyMask, 31.0f, 5.0f, 28.0f, 38.0f, 1.0f, wireDark);
  poleWire(bg, skyMask, 36.0f, 5.0f, 40.0f, 20.0f, 1.0f, wireMid);
  poleWire(bg, skyMask, 32.0f, 32.0f, 26.0f, 18.0f, -2.0f, wireDark);
  poleWire(bg, skyMask, 36.0f, 32.0f, 46.0f, 26.0f, -2.0f, wireDark);
  poleWire(bg, skyMask, 44.0f, 38.0f, 64.0f, 62.0f, 3.0f, wireDark);
  poleWire(bg, skyMask, 44.0f, 40.0f, 60.0f, 64.0f, 2.0f, wireDark);
  poleWire(bg, skyMask, 26.0f, 44.0f, 20.0f, 64.0f, 1.0f, wireDark);

  for (int i = 0; i < 24; ++i) {
    float a = float(i) * 0.26f;
    polePixel(bg, skyMask, int(cosf(a) * 3.5f) + 47, int(sinf(a) * 2.8f) + 24, wireDark);
  }
  for (int i = 0; i < 20; ++i) {
    float a = float(i) * 0.31f;
    polePixel(bg, skyMask, int(cosf(a) * 2.5f) + 38, int(sinf(a) * 2.5f) + 49, wireDark);
  }
}

} // namespace

// ============================= Public Entrypoints =============================

void renderRooftop(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  static uint32_t s_seenB = 0;
  static uint32_t s_lanternStartMs = 0;
  static bool s_lanternActive = false;

  if (consumeFaceAction(s_seenB, 13)) {
    s_lanternStartMs = ms;
    s_lanternActive = true;
  }

  bool switched = false;
  uint16_t* bg = sharedBgBuf(15, &switched);
  if (switched) buildRooftopBg(bg);
  memcpy(buf, bg, 4096 * sizeof(uint16_t));

  float sec = float(ms) / 1000.0f;

  // Early twilight twinkling stars in upper sky
  for (int i = 0; i < 8; ++i) {
    int sx = (i * 17 + 19) % 58 + 3;
    int sy = (i * 7 + 3) % 14 + 2;
    float tw = 0.35f + 0.65f * (0.5f + 0.5f * sinf(sec * 2.4f + float(i) * 1.5f));
    blendPixel(buf, sx, sy, rgb(255, 240, 232), tw * 0.65f);
  }

  struct RoofCloud {
    float x, y, w, spd;
    RGB col;
  };
  static const RoofCloud CLOUDS[5] = {
    { 0.0f,  9.0f, 30.0f, 0.6f, {170, 104, 150}},
    {40.0f, 12.0f, 22.0f, 0.5f, {184, 112, 150}},
    {10.0f, 30.0f, 26.0f, 0.8f, {214, 128, 142}},
    {50.0f, 34.0f, 18.0f, 0.7f, {222, 138, 140}},
    {24.0f, 18.0f, 14.0f, 0.4f, {150,  96, 146}}
  };
  for (int i = 0; i < 5; ++i) {
    float cx = fmodf(CLOUDS[i].x + CLOUDS[i].spd * sec, 100.0f) - 30.0f;
    int ix0 = int(cx);
    int iy0 = int(CLOUDS[i].y);
    int iw = int(CLOUDS[i].w);
    for (int dx = 0; dx < iw; ++dx) {
      float s = sinf((float(dx) / CLOUDS[i].w) * 3.14159f);
      int h = (s > 0.5f) ? 3 : ((s > 0.2f) ? 2 : 1);
      for (int dy = 0; dy < h; ++dy) {
        RGB p = getPixel(buf, ix0 + dx, iy0 + dy);
        if (p.r > 99 && p.g < 141 && (p.r < 231 || p.g > 99)) {
          RGB col = (dy == 0) ? lerpRGB(CLOUDS[i].col, bgr(0x96aaff), 0.35f) : CLOUDS[i].col;
          setPixel(buf, ix0 + dx, iy0 + dy, col);
        }
      }
    }
  }

  if (fmodf(sec, 2.0f) < 0.6f) buf[0x2f8] = 0xf9e7;

  for (int i = 0; i < 6; ++i) {
    uint32_t h1 = hash3(i, 1, 5);
    uint32_t h2 = hash3(i, 2, 5);
    if (sinf(float(i) * 1.9f + sec * 0.07f) > 0.2f) {
      fillRect(buf, int(h1 & 3U) * 3 + 36, int(h2 % 6U) * 5 + 31, 1, 3, bgr(0x5aaaff));
    }
  }

  // Cute tiny black rooftop cat silhouette wagging tail on foreground ledge
  fillRect(buf, 11, 56, 3, 3, rgb(20, 12, 24));
  setPixel(buf, 11, 55, rgb(20, 12, 24));
  setPixel(buf, 13, 55, rgb(20, 12, 24));
  setPixel(buf, 14, 58 - ((sinf(sec * 2.2f) > 0.0f) ? 1 : 0), rgb(20, 12, 24));

  // B-key interaction: 3 warm glowing Sky Lanterns (孔明灯) floating into the twilight + shooting star!
  if (s_lanternActive) {
    float p = float(ms - s_lanternStartMs) / 5500.0f;
    if (p >= 1.0f) { s_lanternActive = false; }
    else {
      for (int i = 0; i < 3; ++i) {
        float lp = p - float(i) * 0.12f;
        if (lp <= 0.0f || lp >= 1.0f) continue;
        int lx = 18 + i * 16 + int(sinf(lp * 7.0f + float(i) * 1.8f) * 3.5f);
        int ly = 48 - int(lp * 46.0f);
        float a = 1.0f - lp * 0.7f;
        blendPixel(buf, lx, ly - 1, rgb(255, 165, 62), a);
        blendPixel(buf, lx - 1, ly, rgb(255, 145, 48), a * 0.85f);
        blendPixel(buf, lx, ly, rgb(255, 244, 152), a);
        blendPixel(buf, lx + 1, ly, rgb(255, 145, 48), a * 0.85f);
        blendPixel(buf, lx, ly + 1, rgb(255, 112, 36), a * 0.7f);
      }
      if (p < 0.18f) {
        float sp = p / 0.18f;
        for (int k = 0; k < 6; ++k) {
          blendPixel(buf, int(56.0f - sp * 34.0f) + k, int(6.0f + sp * 12.0f) - k / 2, rgb(255, 246, 224), (1.0f - k * 0.16f) * (1.0f - sp));
        }
      }
    }
  }

  int bx = int(fmodf(sec * 6.0f, 120.0f) - 20.0f);
  int by = int(16.0f + sinf(sec * 0.5f) * 2.0f);
  int wingUp = (fmodf(sec * 3.0f, 1.0f) < 0.5f) ? 1 : 0;
  setPixel(buf, bx, by, bgr(0x38223c));
  setPixel(buf, bx - 1, by - wingUp, bgr(0x38223c));
  setPixel(buf, bx + 1, by - wingUp, bgr(0x38223c));

  drawSceneTime(buf, t, 3, 3, bgr(0xd2e2ff), bgr(0x683454));
}

void renderGulls(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  static uint32_t s_seenB = 0;
  static uint32_t s_dolphinMs = 0;
  static bool s_dolphinActive = false;

  if (consumeFaceAction(s_seenB, 14)) {
    s_dolphinMs = ms;
    s_dolphinActive = true;
  }

  bool switched = false;
  uint16_t* bg = sharedBgBuf(16, &switched);
  if (switched) buildGullsBg(bg);
  memcpy(buf, bg, 4096 * sizeof(uint16_t));

  float sec = float(ms) / 1000.0f;

  // Distant white sailboat gliding peacefully along the horizon
  int boatX = int(fmodf(sec * 1.4f, 76.0f)) - 6;
  if (boatX >= 0 && boatX < 62) {
    fillRect(buf, boatX, 45, 5, 1, rgb(92, 62, 54));
    setPixel(buf, boatX + 2, 44, rgb(255, 252, 246));
    setPixel(buf, boatX + 2, 43, rgb(255, 252, 246));
    setPixel(buf, boatX + 3, 44, rgb(235, 240, 252));
  }

  // Sea shimmer
  for (int y = 46; y < 64; ++y) {
    float base = 0.965f - float(y - 46) * 0.004f;
    for (int x = 0; x < 64; ++x) {
      float dist = fabsf(float(x - 32)) * 0.0008f;
      float h8 = hashFloat(x, y, 8);
      float h9 = hashFloat(x, y, 9);
      float h7 = hashFloat(x, y, 7);
      if (h7 > base + dist && sinf((2.5f + h8 * 3.0f) * sec + h9 * 6.28f) > 0.6f) {
        RGB c = (hashFloat(x, y, 10) > 0.5f) ? rgb(0xf0, 0xf4, 0xff) : rgb(0xa0, 0xaa, 0xd2);
        setPixel(buf, x, y, c);
      }
    }
  }

  // B-key interaction: playful leaping dolphin arcing out of the sea with white splash droplets!
  if (s_dolphinActive) {
    float p = float(ms - s_dolphinMs) / 1400.0f;
    if (p >= 1.0f) { s_dolphinActive = false; }
    else {
      int dx = 18 + int(p * 28.0f);
      int dy = 52 - int(sinf(p * 3.14159f) * 11.0f);
      RGB dBody = rgb(72, 118, 168);
      RGB dBelly = rgb(210, 232, 250);
      fillRect(buf, dx - 2, dy, 5, 2, dBody);
      setPixel(buf, dx, dy - 1, dBody);
      setPixel(buf, dx + 3, dy + 1, dBody);
      setPixel(buf, dx - 1, dy + 1, dBelly);
      setPixel(buf, dx + 1, dy + 1, dBelly);
      // Splash rings on jump & re-entry
      if (p < 0.25f || p > 0.75f) {
        int sx = (p < 0.25f) ? 20 : 44;
        blendPixel(buf, sx - 2, 51, rgb(255, 255, 255), 0.85f);
        blendPixel(buf, sx + 2, 51, rgb(255, 255, 255), 0.85f);
        blendPixel(buf, sx, 49, rgb(230, 248, 255), 0.8f);
      }
    }
  }

  // 6 large gulls (swoop faster during B-key excitement!)
  static const char* const SPR_DOWN[3] = {".......", "..wwws.", ".w...w."};
  static const char* const SPR_MID[3]  = {".......", "ww...ww", ".swwws."};
  static const char* const SPR_UP[3]   = {"w.....w", ".w...w.", "..wwws."};
  static const SpritePal GULL_PAL[2] = {
    {'w', {0xfa, 0xfa, 0xfc}},
    {'s', {0xb0, 0xb6, 0xd6}}
  };

  float gullBoost = s_dolphinActive ? 1.8f : 1.0f;
  for (int i = 0; i < 6; ++i) {
    float gx = fmodf(float(i * 23) + sec * (3.0f + float(i % 3) * 1.5f) * gullBoost, 90.0f) - 13.0f;
    float gy = (12.0f + float(i) * 4.5f + sinf(float(i) + sec * 0.7f) * 2.0f) - gx * 0.1f;
    int ix = int(gx), iy = int(gy);
    if ((unsigned)(ix - 11) > 38U || iy > 17) {
      float glide = sinf(float(i * 2) + sec * 0.5f);
      const char* const* spr = SPR_MID;
      if (glide <= 0.3f) {
        float flap = sinf(float(i) + float(i + 5) * sec);
        if (flap > 0.3f) spr = SPR_UP;
        else if (flap < -0.3f) spr = SPR_DOWN;
        else spr = SPR_MID;
      }
      drawSprite(buf, ix - 3, iy - 1, spr, 3, GULL_PAL, 2, false);
    }
  }

  // 4 distant birds
  for (int i = 0; i < 4; ++i) {
    int bx = int(fmodf(float(i * 5 + 40) + sec * 1.2f, 80.0f) - 8.0f);
    int by = (i & 1) * 2 + 41;
    int wingUp = (fmodf(float(i) * 0.3f + sec * 2.0f, 1.0f) < 0.5f) ? 1 : 0;
    setPixel(buf, bx, by, bgr(0x60423c));
    setPixel(buf, bx - 1, by - wingUp, bgr(0x60423c));
    setPixel(buf, bx + 1, by - wingUp, bgr(0x60423c));
  }

  drawSceneTime(buf, t, -1, 4, bgr(0xffffff), bgr(0x8c4840));
}

void renderStation(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  static uint32_t s_seenB = 0;
  static uint32_t s_expressMs = 0;
  static bool s_expressActive = false;

  // B-key interaction: Immediately summon a Coastal Express Train with flashing crossing signal!
  if (consumeFaceAction(s_seenB, 15)) {
    s_expressMs = ms;
    s_expressActive = true;
  }

  bool switched = false;
  uint16_t* bg = sharedBgBuf(17, &switched);
  if (switched) buildStationBg(bg);
  memcpy(buf, bg, 4096 * sizeof(uint16_t));

  float sec = float(ms) / 1000.0f;

  // Sea sparkles
  for (int x = 0; x < 64; ++x) {
    for (int y = 43; y < 46; ++y) {
      if (hashFloat(x, y, 4) > 0.8f &&
          sinf(hashFloat(x, y, 5) * 6.28f + sec * 3.0f) > 0.7f) {
        setPixel(buf, x, y, bgr(0xfffaf0));
      }
    }
  }

  // Waiting passenger silhouette under station shelter
  fillRect(buf, 27, 44, 2, 5, rgb(42, 46, 62));
  fillRect(buf, 27, 42, 2, 2, rgb(235, 198, 175));
  setPixel(buf, 28, 46, rgb(215, 72, 72));

  // Passing train (either scheduled every 45s OR instant Express Train from B key!)
  float phase = fmodf(sec, 45.0f);
  bool trainNow = (phase < 9.0f);
  float trainPhase = phase;
  float speedMul = 15.5f;
  if (s_expressActive) {
    float ep = float(ms - s_expressMs) / 1000.0f;
    if (ep < 6.5f) {
      trainNow = true;
      trainPhase = ep;
      speedMul = 22.0f;
    } else {
      s_expressActive = false;
    }
  }

  if (trainNow) {
    float tx0 = 66.0f - trainPhase * speedMul;
    for (int car = 0; car < 72; car += 36) {
      int cx = int(tx0) + car;
      fillRect(buf, cx, 40, 34, 10, bgr(0xeaeeee));
      fillRect(buf, cx, 40, 34, 1, bgr(0xcccac8));
      fillRect(buf, cx, 46, 34, 2, s_expressActive ? rgb(235, 62, 52) : bgr(0x2828d6));
      fillRect(buf, cx, 48, 34, 1, bgr(0x281e96));
      for (int wx = cx + 3; wx < cx + 33; wx += 5) {
        fillRect(buf, wx, 42, 3, 3, rgb(255, 224, 148));
      }
      fillRect(buf, cx + 33, 40, 1, 10, bgr(0x7c7878));
      fillRect(buf, cx + 4, 49, 4, 1, bgr(0x363232));
      fillRect(buf, cx + 26, 49, 4, 1, bgr(0x363232));
    }
    // Redraw foreground station shelter & pole occluding the train
    fillRect(buf, 6, 33, 1, 19, bgr(0x605a5a));
    fillRect(buf, 18, 39, 1, 13, bgr(0x78726e));
    fillRect(buf, 37, 39, 1, 13, bgr(0x78726e));
    fillRect(buf, 16, 36, 24, 2, bgr(0x8a8480));
    fillRect(buf, 16, 38, 24, 1, bgr(0x6c6460));
  }

  // Alternating flashing red railway crossing lights on left pole whenever train is approaching/passing!
  if (trainNow) {
    bool blink = ((ms / 220U) & 1U) == 0U;
    setPixel(buf, 5, 34, blink ? rgb(255, 38, 38) : rgb(65, 20, 20));
    setPixel(buf, 7, 34, blink ? rgb(65, 20, 20) : rgb(255, 38, 38));
    if (blink) blendPixel(buf, 5, 33, rgb(255, 96, 96), 0.45f);
    else blendPixel(buf, 7, 33, rgb(255, 96, 96), 0.45f);
  } else {
    setPixel(buf, 6, 34, rgb(48, 210, 96)); // calm green clear signal
  }

  // Drifting small clouds
  int clx = int(fmodf(sec * 1.5f, 90.0f) - 12.0f);
  fillRect(buf, clx, 10, 6, 1, bgr(0xffffff));
  fillRect(buf, clx + 2, 9, 3, 1, bgr(0xffffff));
  fillRect(buf, clx + 1, 11, 7, 1, bgr(0xfaecdc));

  drawSceneTime(buf, t, -1, 3, bgr(0xffffff), bgr(0xbe6e28));
}

void renderWindows(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  static uint32_t s_seenB = 0;
  static uint32_t s_showMs = 0;
  static bool s_showActive = false;

  // B-key interaction: midnight skyscraper light-wave show + skyline fireworks!
  if (consumeFaceAction(s_seenB, 16)) {
    s_showMs = ms;
    s_showActive = true;
  }

  bool switched = false;
  uint16_t* bg = sharedBgBuf(18, &switched);
  if (switched) buildWindowsBg(bg);
  memcpy(buf, bg, 4096 * sizeof(uint16_t));

  float sec = float(ms) / 1000.0f;
  float showP = s_showActive ? (float(ms - s_showMs) / 2800.0f) : 2.0f;
  if (showP >= 1.0f) s_showActive = false;

  // Distant patrolling helicopter / airplane with blinking beacon in night sky
  int hx = int(fmodf(sec * 6.5f, 84.0f)) - 10;
  if (hx >= 0 && hx < 64) {
    setPixel(buf, hx, 4, rgb(180, 210, 240));
    if (((ms / 300U) & 1U) == 0U) setPixel(buf, hx + 1, 4, rgb(255, 52, 72));
  }

  struct Bldg { int8_t x0, x1, topY, layer; };
  static const Bldg BLDGS[14] = {
    { 0, 11, 14, 0}, {40, 51,  6, 0}, {59, 64,  7, 0}, {14, 22, 20, 0},
    { 8, 20, 16, 1}, {22, 37, 13, 1}, {36, 43,  9, 1}, {42, 47, 15, 1}, {49, 61,  5, 1},
    { 0, 14, 25, 2}, {56, 64, 34, 2},
    { 0, 12, 57, 3}, {20, 46, 54, 3}, {48, 58, 55, 3}
  };
  static const RGB BODY[4] = {
    {0x16, 0x24, 0x3e}, {0x24, 0x36, 0x5c}, {0x28, 0x3c, 0x66}, {0x20, 0x32, 0x58}
  };
  static const RGB EDGE[4] = {
    {0x1e, 0x2e, 0x4c}, {0x3a, 0x52, 0x80}, {0x3e, 0x58, 0x88}, {0x34, 0x4c, 0x78}
  };

  for (int i = 0; i < 14; ++i) {
    const Bldg& b = BLDGS[i];
    int layer = b.layer;
    int botY = (layer == 2 || layer == 3) ? 64 : 47;
    for (int y = b.topY; y < botY; ++y) {
      int x0 = b.x0;
      if (layer == 3 && i == 12) x0 += int(fmaxf(0.0f, float((b.topY - y) + 6)));
      fillRect(buf, x0, y, b.x1 - x0, 1, BODY[layer]);
    }
    fillRect(buf, b.x0, b.topY, b.x1 - b.x0, 1, EDGE[layer]);
    fillRect(buf, b.x1 - 1, b.topY, 1, botY - b.topY, EDGE[layer]);
    if (layer == 1 && i == 5) {
      for (int x = b.x0; x < b.x1; x += 2) setPixel(buf, x, b.topY - 1, EDGE[1]);
    }

    float thresh = (layer == 0) ? 0.5f : 0.38f;
    for (int wy = b.topY + 2; wy < botY - 1; wy += 2) {
      for (int wx = b.x0 + 1; wx < b.x1 - 2; wx += 2) {
        if (layer == 3 && i == 12 && wx < (b.x0 + 6) - (wy - b.topY)) continue;
        // City-wide sweeping colorful light wave during B-key show!
        if (s_showActive) {
          float wave = sinf(float(wx) * 0.22f + float(wy) * 0.14f - showP * 14.0f);
          if (wave > 0.45f) {
            RGB showC = ((wx + wy) & 2) ? rgb(72, 238, 255) : rgb(255, 112, 210);
            setPixel(buf, wx, wy, showC);
            continue;
          }
        }
        float period = 25.0f + hashFloat(wx, wy, 31) * 70.0f;
        float phase = hashFloat(wx, wy, 32);
        int step = int((sec + period * phase) / period);
        float v = hashFloat(wx, wy, step + 33);
        if (v >= thresh) {
          float wide = hashFloat(wx, wy, 34);
          RGB wc = (v > 0.86f) ? rgb(0x78, 0xdc, 0xf2) : rgb(0xf0, 0xe0, 0x70);
          if (layer == 0) wc = (v > 0.8f) ? rgb(0x46, 0x78, 0x80) : rgb(0x78, 0x78, 0x46);
          else if (layer == 3) wc = scaleRGB(wc, 0.9f);
          setPixel(buf, wx, wy, wc);
          if (wide > 0.45f && wx + 1 < b.x1 - 1) setPixel(buf, wx + 1, wy, wc);
        }
      }
    }

    if (i == 10) {
      // Highway overpass & multi-car moving headlights/taillights
      fillRect(buf, 0, 47, 64, 7, bgr(0x4e2c1c));
      fillRect(buf, 0, 47, 64, 1, bgr(0x68402c));
      for (int rx = 1; rx < 66; rx += 5) fillRect(buf, rx, 49, 3, 1, bgr(0x5c3624));
      for (int c = 0; c < 2; ++c) {
        int cx1 = int(fmodf(sec * (9.0f + float(c * 4)) + float(c * 38), 90.0f) - 10.0f);
        setPixel(buf, cx1, 51, bgr(0xb4ecff));
        setPixel(buf, cx1 + 1, 51, bgr(0xb4ecff));
        int cx2 = int(70.0f - fmodf(40.0f + sec * (7.0f + float(c * 3)) + float(c * 33), 90.0f));
        setPixel(buf, cx2, 52, bgr(0x3232e6));
        setPixel(buf, cx2 + 2, 52, bgr(0x3232e6));
      }
    }
  }

  // Skyline celebration firework burst during B-key show
  if (s_showActive && showP < 0.65f) {
    float fp = showP / 0.65f;
    for (int k = 0; k < 10; ++k) {
      float ang = float(k) * 0.6283f;
      int fx = int(32.0f + cosf(ang) * fp * 11.0f);
      int fy = int(12.0f + sinf(ang) * fp * 8.0f);
      blendPixel(buf, fx, fy, (k & 1) ? rgb(255, 224, 92) : rgb(92, 242, 255), 1.0f - fp);
    }
  }

  if (fmodf(sec, 1.6f) < 0.5f) {
    buf[0x137] = 0xf186;
    buf[0x227] = 0xf186;
    buf[0x3cc] = 0xf186;
    buf[0x87e] = 0xf186;
  }

  drawSceneTime(buf, t, 2, 2, bgr(0xfff2ec), bgr(0x241208));
}

void renderArch(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  static uint32_t s_seenB = 0;
  static uint32_t s_purrMs = 0;
  static bool s_purring = false;

  // B-key interaction: Arch cat hops joyfully with floating hearts & extra bougainvillea gust!
  if (consumeFaceAction(s_seenB, 17)) {
    s_purrMs = ms;
    s_purring = true;
  }

  bool switched = false;
  uint16_t* bg = sharedBgBuf(19, &switched);
  if (switched) buildArchBg(bg);
  memcpy(buf, bg, 4096 * sizeof(uint16_t));

  float sec = float(ms) / 1000.0f;

  // Sea sparkles + tiny white Mediterranean sailboat framed inside the sunlit arch!
  int boatX = 18 + int(fmodf(sec * 1.1f, 28.0f));
  if (boatX >= 18 && boatX <= 45) {
    RGB p = getPixel(buf, boatX, 39);
    if (p.b > 140) {
      setPixel(buf, boatX, 39, rgb(120, 74, 52));
      setPixel(buf, boatX + 1, 39, rgb(120, 74, 52));
      setPixel(buf, boatX + 1, 38, rgb(255, 252, 246));
      setPixel(buf, boatX + 1, 37, rgb(255, 252, 246));
    }
  }

  for (int y = 37; y < 44; ++y) {
    for (int x = 17; x < 48; ++x) {
      RGB p = getPixel(buf, x, y);
      if (p.b > 170 && p.r < 70 && hashFloat(x, y, 5) > 0.82f) {
        if (sinf(hashFloat(x, y, 6) * 6.28f + sec * 2.5f) > 0.75f) setPixel(buf, x, y, bgr(0xfff0dc));
      }
    }
  }

  // Arch cat (walks out 0..8s, sits 8..24s, walks back 24..40s; hops happily on B key!)
  float phase = fmodf(sec, 40.0f);
  bool sitting = false;
  float catX;
  int hopY = 0;
  float purrP = s_purring ? (float(ms - s_purrMs) / 2600.0f) : 2.0f;
  if (purrP >= 1.0f) s_purring = false;

  if (s_purring) {
    catX = 32.0f;
    sitting = true;
    hopY = (purrP < 0.35f) ? int(sinf((purrP / 0.35f) * 3.14159f) * 4.0f) : 0;
  } else if (phase < 8.0f) {
    catX = 26.0f + phase * 0.8f;
  } else if (phase < 24.0f) {
    catX = 32.4f;
    sitting = true;
  } else {
    catX = 32.4f - (phase - 24.0f) * 0.8f;
  }

  if (sitting || catX > 22.0f) {
    int cx = int(catX);
    int dir = (phase < 8.0f) ? 1 : -1;
    RGB catCol = bgr(0x281a1c);
    if (sitting) {
      fillRect(buf, cx, 44 - hopY, 3, 3, catCol);
      fillRect(buf, cx, 42 - hopY, 3, 2, catCol);
      setPixel(buf, cx, 41 - hopY, catCol);
      setPixel(buf, cx + 2, 41 - hopY, catCol);
      setPixel(buf, cx + 3, 46 - hopY, catCol);
      int tailY = 46 - hopY - ((sinf(sec * (s_purring ? 6.0f : 1.5f)) > 0.3f) ? 1 : 0);
      setPixel(buf, cx + 4, tailY, catCol);
    } else {
      int step = (fmodf(sec * 4.0f, 1.0f) < 0.5f) ? 1 : 0;
      fillRect(buf, cx, 45, 4, 2, catCol);
      int hx = (phase < 8.0f) ? (cx + 4) : (cx - 2);
      fillRect(buf, hx, 44, 2, 2, catCol);
      setPixel(buf, hx, 43, catCol);
      setPixel(buf, hx + 1, 43, catCol);
      setPixel(buf, cx + step, 47, catCol);
      setPixel(buf, cx + 3 - step, 47, catCol);
      int tx = (phase < 8.0f) ? (cx - 1) : (cx + 4);
      setPixel(buf, tx, 44, catCol);
      int tailY = 43 + ((sinf(sec * 3.0f) > 0.0f) ? 1 : 0);
      setPixel(buf, tx - dir, tailY, catCol);
    }
  }

  // Floating pink hearts rising from the arch cat on B key!
  if (s_purring) {
    for (int i = 0; i < 2; ++i) {
      float hp = purrP - float(i) * 0.25f;
      if (hp > 0.0f && hp < 0.8f) {
        int hx = 33 + (i == 0 ? -2 : 3);
        int hy = 38 - int(hp * 14.0f);
        float ha = 1.0f - hp / 0.8f;
        blendPixel(buf, hx - 1, hy, rgb(255, 92, 156), ha);
        blendPixel(buf, hx + 1, hy, rgb(255, 92, 156), ha);
        blendPixel(buf, hx, hy + 1, rgb(255, 92, 156), ha);
      }
    }
  }

  // Falling bougainvillea petals (more petals swirling when B pressed!)
  int petalN = s_purring ? 16 : 9;
  for (int i = 0; i < petalN; ++i) {
    int m = i % 3;
    float py = fmodf(float(i * 13) + float((m + 2) * (s_purring ? 3 : 2)) * sec, 70.0f) + 4.0f;
    float bx = ((i & 1) == 0) ? float((i % 8) + 48) : (8.0f + float(i % 8) * 2.5f);
    float drift = ((i & 1) == 0) ? -0.15f : 0.2f;
    float px = bx + sinf(float(i * 2) + sec * (s_purring ? 2.2f : 1.1f)) * 3.5f + drift * py;
    RGB pc = (m == 0) ? rgb(0xd6, 0x1e, 0x80) : rgb(0xfa, 0x5a, 0xb0);
    setPixel(buf, int(px), int(py), pc);
  }

  drawSceneTime(buf, t, 18, 13, bgr(0xffffff), bgr(0xbe783c));
}

void renderPole(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  static uint8_t s_skyMask[4096];
  static int s_cachedPeriod = -1;
  static uint32_t s_seenB = 0;
  static uint32_t s_flockMs = 0;
  static bool s_flockActive = false;

  // B-key interaction: Startle a flock of 5 sparrows taking wing across the sky + jet contrail!
  if (consumeFaceAction(s_seenB, 18)) {
    s_flockMs = ms;
    s_flockActive = true;
  }

  int period = polePeriod(t.hour);
  bool switched = false;
  uint16_t* bg = sharedBgBuf(20, &switched);
  if (switched || s_cachedPeriod != period) {
    buildPoleBg(bg, s_skyMask, period);
    s_cachedPeriod = period;
  }
  memcpy(buf, bg, 4096 * sizeof(uint16_t));

  float sec = float(ms) / 1000.0f;

  // Night twinkling stars masked strictly to open sky
  if (period == 2) {
    for (int i = 0; i < 16; ++i) {
      int sx = (i * 23 + 7) % 60 + 2;
      int sy = (i * 11 + 5) % 36 + 2;
      if (s_skyMask[sy * 64 + sx] != 0) {
        float tw = 0.4f + 0.6f * (0.5f + 0.5f * sinf(sec * 2.2f + float(i) * 1.3f));
        blendPixel(buf, sx, sy, rgb(225, 236, 255), tw);
      }
    }
  }

  // Drifting clouds masked behind the pole & wires
  RGB cloudCol = (period == 0) ? rgb(0xd6, 0xe2, 0xee)
               : ((period == 1) ? rgb(0xfa, 0xbe, 0xa0)
                                : rgb(0x2c, 0x36, 0x54));
  for (int i = 0; i < 3; ++i) {
    float cx = fmodf(float(i * 31) + (0.8f + float(i) * 0.3f) * sec, 100.0f) - 20.0f;
    float cy = float(i * 15 + 8);
    int icx = int(cx), icy = int(cy);
    for (int y = icy - 2; y < icy + 2; ++y) {
      for (int x = icx - 8; x < icx + 9; ++x) {
        if ((unsigned)x < 64U && (unsigned)y < 64U && s_skyMask[y * 64 + x] != 0) {
          float dy = fabsf(float(y) - cy + 0.5f) / 2.2f;
          float dx = fabsf(float(x) - cx) * 0.125f;
          float n = valueNoise(float(x) * 0.4f, float(y), 60 + i);
          if (dy + dx < 1.0f - n * 0.4f) {
            RGB c = (y == icy + 1) ? scaleRGB(cloudCol, 0.9f) : cloudCol;
            setPixel(buf, x, y, c);
          }
        }
      }
    }
  }

  RGB birdBody = (period == 2) ? bgr(0x181214) : bgr(0x324660);
  RGB birdWing = (period == 2) ? rgb(0x1e, 0x1a, 0x20) : rgb(0x96, 0x78, 0x5a);

  // B-key startled flock of 5 sparrows soaring into the sky + subtle contrail!
  if (s_flockActive) {
    float fp = float(ms - s_flockMs) / 3600.0f;
    if (fp >= 1.0f) { s_flockActive = false; }
    else {
      // High-altitude jet contrail streaking behind the pole
      int jx = int(fp * 74.0f) - 4;
      for (int k = 0; k < 18; ++k) {
        int tx = jx - k, ty = 12 + k / 6;
        if ((unsigned)tx < 64U && (unsigned)ty < 64U && s_skyMask[ty * 64 + tx] != 0) {
          blendPixel(buf, tx, ty, rgb(255, 246, 240), (1.0f - float(k) / 18.0f) * 0.55f);
        }
      }
      // 5 fluttering sparrows fanning upward & right from the wires
      for (int i = 0; i < 5; ++i) {
        float bpx = 14.0f + float(i * 4) + fp * (42.0f + float(i * 5));
        float bpy = 24.0f - fp * (18.0f + float((i & 1) * 7)) + sinf(sec * 7.0f + float(i)) * 1.5f;
        bool up = fmodf(sec * 10.0f + float(i) * 0.35f, 1.0f) < 0.5f;
        int ix = int(bpx), iy = int(bpy);
        fillRect(buf, ix, iy, 3, 1, birdBody);
        setPixel(buf, ix + 1, iy - (up ? 1 : -1), birdWing);
      }
    }
  } else {
    // Perching/flying bird (30s cycle) + 2nd companion sparrow chatting on the wire!
    float phase = fmodf(sec, 30.0f);
    bool flying;
    float bx, by;
    if (phase < 3.0f) { bx = -4.0f + phase * 6.0f; by = 10.0f + phase * 3.0f; flying = true; }
    else if (phase >= 22.0f) { bx = 15.0f + (phase - 22.0f) * 9.0f; by = 19.0f - (phase - 22.0f) * 4.0f; flying = (phase < 30.0f); }
    else { bx = (phase > 12.0f) ? 15.0f : 14.0f; by = 25.0f; flying = false; }

    int ix = int(bx), iy = int(by);
    if (flying) {
      bool up = fmodf(sec * 8.0f, 1.0f) < 0.5f;
      fillRect(buf, ix, iy, 3, 1, birdBody);
      setPixel(buf, ix + 3, iy - 1, birdBody);
      setPixel(buf, ix + 1, iy - (up ? 1 : -1), birdWing);
      setPixel(buf, ix, iy - (up ? 2 : -2), birdWing);
    } else {
      bool bob = fmodf(sec, 4.0f) < 0.4f;
      fillRect(buf, ix, iy - 3, 3, 2, birdBody);
      setPixel(buf, ix + 1, iy - 3, birdWing);
      int hy = iy - 4 + (bob ? 1 : 0);
      setPixel(buf, ix + 3, hy, birdBody);
      setPixel(buf, ix + 2, hy, birdBody);
      setPixel(buf, ix - 1, iy - 2, birdBody);
      setPixel(buf, ix, iy - 1, bgr(0x1e1e28));
      // 2nd cute companion sparrow perched nearby (facing left toward bird 1!)
      bool bob2 = fmodf(sec + 1.8f, 3.6f) < 0.35f;
      int cx2 = 22, cy2 = 25;
      fillRect(buf, cx2, cy2 - 3, 3, 2, birdBody);
      setPixel(buf, cx2 + 1, cy2 - 3, birdWing);
      setPixel(buf, cx2, cy2 - 4 + (bob2 ? 1 : 0), birdBody);
      setPixel(buf, cx2 + 3, cy2 - 2, birdBody);
    }
  }

  if (period == 2 && fmodf(sec, 3.0f) < 0.15f) buf[0x7e8] = 0x8e5f;

  RGB outline = (period == 2) ? rgb(0, 0, 0) : rgb(0x14, 0x28, 0x46);
  drawSceneTime(buf, t, 2, 2, bgr(0xffffff), outline);
}

} // namespace ogfx
