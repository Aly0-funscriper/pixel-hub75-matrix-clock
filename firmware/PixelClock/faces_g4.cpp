#include "original_gfx.h"

namespace ogfx {
namespace {

struct Rng32 {
  uint32_t state;
  explicit Rng32(uint32_t seed = 0x13579bdfu) : state(seed ? seed : 1u) {}
  uint32_t next() {
    uint32_t x = state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    state = x;
    return x;
  }
  int range(int lo, int hi) {
    if (hi <= lo) return lo;
    return lo + static_cast<int>(next() % static_cast<uint32_t>(hi - lo));
  }
};

// ============================================================================
// 1. Rain (雨夜城市玻璃水滴表盘)
// ============================================================================

struct RainBuilding {
  int x, w, y;
  RGB col;
};

struct RainStaticDrop {
  float x, y, r;
};

struct RainSlideDrop {
  float x, y, r;
  float vy, pause;
  bool active;
  float targetX;
  int8_t dir;
  int seed;
};

static void rainDrawDrop(uint16_t* buf, const uint16_t* wetBg, float cx, float cy, float r) {
  int y0 = static_cast<int>(cy - r - 1.0f);
  int y1 = static_cast<int>(cy + r + 1.0f);
  int x0 = static_cast<int>(cx - r - 1.0f);
  int x1 = static_cast<int>(cx + r + 1.0f);
  for (int y = y0; y <= y1; ++y) {
    if (static_cast<unsigned>(y) >= 64U) continue;
    for (int x = x0; x <= x1; ++x) {
      if (static_cast<unsigned>(x) >= 64U) continue;
      float dx = (static_cast<float>(x) + 0.5f) - cx;
      float dy = (static_cast<float>(y) + 0.5f) - cy;
      float d = sqrtf(dx * dx + dy * dy);
      float edge = r + 0.5f;
      if (d <= edge) {
        int sy = static_cast<int>(cy - dy * 3.0f);
        int sx = static_cast<int>(cx - dx * 3.0f);
        if (sy < 0) sy = 0; else if (sy > 63) sy = 63;
        if (sx < 0) sx = 0; else if (sx > 63) sx = 63;
        RGB col = scaleRGB(from565(wetBg[sy * 64 + sx]), 1.25f);
        if (d > r - 0.5f) {
          col = scaleRGB(col, 0.55f);
        }
        float alpha = fminf(1.0f, (edge - d) + 0.3f);
        blendPixel(buf, x, y, col, alpha);
      }
    }
  }
  int hx = static_cast<int>(cx - r * 0.4f);
  int hy = static_cast<int>(cy - r * 0.5f);
  blendPixel(buf, hx, hy, rgb(255, 255, 255), 0.7f);
}

static void rainBuildBackground(uint16_t* baseBg, uint16_t* wetBg) {
  // Sky gradient
  for (int y = 0; y < 64; ++y) {
    float f = static_cast<float>(y) / 50.0f;
    RGB col;
    if (f < 0.5f) {
      col = lerpRGB(bgr(0x280e0e), bgr(0x582638), f * 2.0f);
    } else {
      col = lerpRGB(bgr(0x582638), bgr(0x966096), fminf(1.0f, (f - 0.5f) * 2.0f));
    }
    uint16_t c565 = to565(col);
    uint16_t* row = baseBg + y * 64;
    for (int x = 0; x < 64; ++x) row[x] = c565;
  }

  // Far buildings (rodata 0x3c1a09a8)
  static const RainBuilding FAR_BUILDINGS[9] = {
    { 0,  7, 26, bgr(0xbe82aa)},
    { 6,  5, 20, bgr(0xc48cba)},
    {12,  8, 28, bgr(0xb278a0)},
    {22,  4, 14, bgr(0xc896c4)},
    {27,  9, 25, bgr(0xba84b0)},
    {35,  5, 19, bgr(0xc692be)},
    {42,  7, 27, bgr(0xb67ca6)},
    {50,  4, 16, bgr(0xc698c8)},
    {54, 10, 23, bgr(0xb880ac)},
  };
  for (int i = 0; i < 9; ++i) {
    const RainBuilding& b = FAR_BUILDINGS[i];
    fillRect(baseBg, b.x, b.y, b.w, 64 - b.y, b.col);
    for (int wy = b.y + 2; wy < 50; wy += 3) {
      for (int wx = b.x + 1; wx < b.x + b.w - 1; wx += 2) {
        if (hashFloat(wx, wy, 27) < 0.25f) {
          setPixel(baseBg, wx, wy, bgr(0xdcc8e8));
        }
      }
    }
  }

  // Rooftop warning beacons (offsets 0x6ae -> (23,13), 0x7e6 -> (51,15))
  baseBg[13 * 64 + 23] = 0xfa8a;
  baseBg[15 * 64 + 51] = 0xfa8a;

  // Near buildings (rodata 0x3c1a0a38)
  static const RainBuilding NEAR_BUILDINGS[7] = {
    {-2, 12, 30, bgr(0x361a1e)},
    { 9,  9, 36, bgr(0x3e1e26)},
    {17, 13, 28, bgr(0x32161a)},
    {29,  8, 40, bgr(0x402028)},
    {36, 12, 32, bgr(0x34181c)},
    {47,  9, 38, bgr(0x3c1e24)},
    {55, 11, 29, bgr(0x30161a)},
  };
  for (int i = 0; i < 7; ++i) {
    const RainBuilding& b = NEAR_BUILDINGS[i];
    fillRect(baseBg, b.x, b.y, b.w, 64 - b.y, b.col);
    for (int wy = b.y + 2; wy < 54; wy += 3) {
      for (int wx = b.x + 1; wx < b.x + b.w - 1; wx += 2) {
        if (hashFloat(wx, wy, 17) < 0.42f) {
          RGB winCol = (hashFloat(wx, wy, 18) >= 0.80f) ? bgr(0xffdcaa) : bgr(0x78cdff);
          setPixel(baseBg, wx, wy, winCol);
        }
      }
    }
  }

  // Neon signs
  fillRect(baseBg, 19, 32, 2, 7, bgr(0xa046ff));
  fillRect(baseBg, 38, 35, 6, 2, bgr(0xffe63c));
  fillRect(baseBg, 57, 31, 2, 6, bgr(0x3c78ff));

  // Road
  fillRect(baseBg, 0, 55, 64, 9, bgr(0x160e10));

  // Street lamps
  for (int x = 4; x < 64; x += 15) {
    fillRect(baseBg, x, 46, 1, 9, bgr(0x3c3232));
    setPixel(baseBg, x, 45, bgr(0xa0e6ff));
    setPixel(baseBg, x + 1, 45, bgr(0x82d2ff));
  }

  // Car tail lights (rodata 0x3c1a0aa8)
  static const int TAIL_LIGHTS[4][2] = {
    { 8, 59},
    {26, 60},
    {43, 58},
    {58, 60},
  };
  for (int i = 0; i < 4; ++i) {
    setPixel(baseBg, TAIL_LIGHTS[i][0], TAIL_LIGHTS[i][1], bgr(0x323cff));
    setPixel(baseBg, TAIL_LIGHTS[i][0] + 2, TAIL_LIGHTS[i][1], bgr(0x323cff));
  }

  // Car headlights (offsets 0x1ec2 -> (33,61), 0x1ec6 -> (35,61))
  baseBg[61 * 64 + 33] = 0xffdb;
  baseBg[61 * 64 + 35] = 0xffdb;

  // 7x7 box blur + 1.35x brightness + 0.12 mist tint -> wetBg
  for (int y = 0; y < 64; ++y) {
    for (int x = 0; x < 64; ++x) {
      int sumR = 0, sumG = 0, sumB = 0, cnt = 0;
      for (int dy = -3; dy <= 3; ++dy) {
        int yy = y + dy;
        if (static_cast<unsigned>(yy) >= 64U) continue;
        const uint16_t* row = baseBg + yy * 64;
        for (int dx = -3; dx <= 3; ++dx) {
          int xx = x + dx;
          if (static_cast<unsigned>(xx) >= 64U) continue;
          RGB c = from565(row[xx]);
          sumR += c.r;
          sumG += c.g;
          sumB += c.b;
          ++cnt;
        }
      }
      RGB avg = rgb(static_cast<uint8_t>(sumR / cnt),
                    static_cast<uint8_t>(sumG / cnt),
                    static_cast<uint8_t>(sumB / cnt));
      RGB scaled = scaleRGB(avg, 1.35f);
      RGB wet = lerpRGB(scaled, bgr(0x644846), 0.12f);
      wetBg[y * 64 + x] = to565(wet);
    }
  }
}

// ============================================================================
// 2. Sakura (樱花富士山昼夜表盘)
// ============================================================================

struct SakuraPetal {
  float x, y, vx, vy, phase;
  uint8_t type;
};

struct SakuraStar {
  uint8_t x, y;
  float phase;
};

static void sakuraSpawnPetal(Rng32& rng, SakuraPetal& p, bool initial) {
  p.x = static_cast<float>(rng.range(0, 36));
  p.y = static_cast<float>(initial ? rng.range(0, 60) : rng.range(4, 18));
  p.vx = static_cast<float>(rng.range(0, 400)) / 100.0f + 2.0f;
  p.vy = static_cast<float>(rng.range(0, 350)) / 100.0f + 3.5f;
  p.phase = static_cast<float>(rng.range(0, 628)) / 100.0f;
  p.type = static_cast<uint8_t>(rng.range(0, 3));
}

static void sakuraBuildBackground(uint16_t* bg, int minutesOfDay,
                                  float* outNight, SakuraStar* stars, int* outStarCount) {
  Daylight dl = daylight(minutesOfDay);
  *outNight = dl.night;

  // Sky gradient (y = 0..41)
  for (int y = 0; y < 42; ++y) {
    RGB c = lerpRGB(dl.skyTop, dl.skyBot, static_cast<float>(y) / 41.0f);
    uint16_t c565 = to565(c);
    uint16_t* row = bg + y * 64;
    for (int x = 0; x < 64; ++x) row[x] = c565;
  }

  // Sun or Moon
  if (dl.night < 0.55f) {
    float sunY = (dl.warm > 0.5f) ? 27.0f : 19.0f;
    RGB sunCol = lerpRGB(bgr(0xd2f5ff), bgr(0x5aa0ff), dl.warm);
    RGB skyAtSun = lerpRGB(dl.skyTop, dl.skyBot, static_cast<float>(static_cast<int>(sunY)) / 41.0f);
    RGB haloCol = lerpRGB(skyAtSun, sunCol, 0.25f);
    fillCircleAA(bg, 56.0f, sunY, 5.5f, haloCol);
    fillCircleAA(bg, 56.0f, sunY, 2.6f, sunCol);
  } else {
    fillCircleAA(bg, 55.0f, 18.0f, 3.0f, bgr(0xcde8eb));
    RGB skyAtMoon = lerpRGB(dl.skyTop, dl.skyBot, 18.0f / 41.0f);
    fillCircleAA(bg, 56.6f, 17.0f, 2.6f, skyAtMoon);
  }

  // Far hill silhouette
  RGB mtnBase = lerpRGB(lerpRGB(bgr(0xa56950), bgr(0x87557d), dl.warm), bgr(0x48241e), dl.night);
  RGB farHill = lerpRGB(mtnBase, dl.skyBot, 0.45f);
  for (int x = 0; x < 64; ++x) {
    float fy = 37.0f + sinf(static_cast<float>(x) * 0.35f) * 1.6f
             + sinf(2.0f + static_cast<float>(x) * 0.13f) * 1.2f;
    for (int y = static_cast<int>(fy); y < 42; ++y) {
      setPixel(bg, x, y, farHill);
    }
  }

  // Mount Fuji
  RGB snow = lerpRGB(lerpRGB(bgr(0xfff6f2), bgr(0xc4d0ff), dl.warm), bgr(0xbe968c), dl.night);
  RGB snowShade = scaleRGB(snow, 0.84f);
  for (int x = 0; x < 64; ++x) {
    float d = fabsf(static_cast<float>(x - 45)) - 2.0f;
    int topY = 42;
    if (d <= 0.0f) {
      topY = (x == 45) ? 24 : 23;
    } else {
      float halfW = (x > 44) ? 23.0f : 21.0f;
      float norm = d / (halfW - 2.0f);
      if (norm <= 1.0f) {
        topY = static_cast<int>(23.0f + (1.0f - powf(1.0f - norm, 1.8f)) * 18.0f + 0.5f);
      }
    }
    if (topY >= 42) continue;

    int snowY = 28 + static_cast<int>(hash3(x, 7, 0) % 3U) + ((x & 3) == 0 ? 1 : 0);
    for (int y = topY; y < 42; ++y) {
      RGB col;
      if (y < snowY && (y < snowY - 2 || (hash3(x, y, 3) % 3U) != 0U)) {
        col = (x < 46) ? snow : snowShade;
      } else {
        col = (x > 45) ? scaleRGB(mtnBase, 0.82f) : mtnBase;
        if ((hash3(x, y, 4) % 7U) == 0U) {
          col = scaleRGB(col, 0.9f);
        }
      }
      float fog = static_cast<float>(y - 33) * 0.125f;
      if (fog > 0.0f) {
        col = lerpRGB(col, dl.skyBot, fog * 0.35f);
      }
      setPixel(bg, x, y, col);
    }
  }

  // Lake reflection (y = 42..47 mirrors srcY = 40..35)
  RGB waterTint = lerpRGB(bgr(0x8c5028), bgr(0x2a100a), dl.night);
  for (int y = 42; y < 48; ++y) {
    int srcY = 40 - (y - 42);
    for (int x = 0; x < 64; ++x) {
      RGB ref = from565(bg[srcY * 64 + x]);
      RGB col = lerpRGB(ref, waterTint, 0.5f);
      if (y & 1) col = scaleRGB(col, 0.92f);
      setPixel(bg, x, y, col);
    }
  }

  // Grass & fallen petals (y = 48..63)
  RGB grass = lerpRGB(lerpRGB(bgr(0x38703c), bgr(0x346258), dl.warm), bgr(0x1a2010), dl.night);
  RGB fallenPetal = scaleRGB(bgr(0xc8acf0), 1.0f - dl.night * 0.5f);
  for (int y = 48; y < 64; ++y) {
    for (int x = 0; x < 64; ++x) {
      float h = hashFloat(x, y, 11);
      RGB col = (y == 48) ? scaleRGB(grass, 1.25f) : grass;
      if (h < 0.15f) {
        col = scaleRGB(col, 0.8f);
      } else if (h > 0.92f) {
        col = scaleRGB(col, 1.15f);
      }
      if (y > 49 && hashFloat(x, y, 21) > 0.955f) {
        col = fallenPetal;
      }
      setPixel(bg, x, y, col);
    }
  }

  // Cherry tree branches
  RGB bark = lerpRGB(bgr(0x282e4e), bgr(0x1c1622), dl.night);
  drawLineAA(bg, -4.0f, 22.0f,  9.0f, 13.0f, 3.4f, bark);
  drawLineAA(bg,  9.0f, 13.0f, 22.0f,  6.0f, 2.6f, bark);
  drawLineAA(bg, 22.0f,  6.0f, 34.0f,  4.0f, 2.0f, bark);
  drawLineAA(bg, 34.0f,  4.0f, 42.0f,  8.0f, 1.4f, bark);
  drawLineAA(bg, -4.0f,  6.0f, 11.0f,  1.0f, 2.2f, bark);
  drawLineAA(bg,  9.0f, 13.0f, 17.0f, 21.0f, 1.6f, bark);
  drawLineAA(bg, 22.0f,  6.0f, 27.0f, 14.0f, 1.3f, bark);
  drawLineAA(bg,  3.0f, 17.0f,  2.0f, 27.0f, 1.3f, bark);

  // Branch underside shadow
  for (int x = -4; x < 22; ++x) {
    int sy = static_cast<int>(22.0f - static_cast<float>(x + 4) * 0.62f);
    blendPixel(bg, x, sy + 1, rgb(0, 0, 0), 0.25f);
  }

  // Sakura blossom clusters (rodata 0x3c1a0ac8)
  static const int8_t CLUSTERS[12][3] = {
    { 2,  3, 7},
    {12,  1, 6},
    {22,  3, 6},
    {32,  2, 5},
    {41,  7, 4},
    { 5, 14, 6},
    {16, 11, 5},
    {27, 10, 4},
    {18, 20, 4},
    { 1, 25, 4},
    {35,  9, 3},
    { 9, 22, 3},
  };
  const RGB cLight = rgb(255, 222, 234);
  const RGB cMid   = rgb(250, 172, 202);
  const RGB cDark  = rgb(222, 118, 165);
  const float nightHalf = dl.night * 0.5f;

  for (int i = 0; i < 12; ++i) {
    int cx = CLUSTERS[i][0];
    int cy = CLUSTERS[i][1];
    int r  = CLUSTERS[i][2];
    for (int y = cy - r - 1; y <= cy + r + 1; ++y) {
      for (int x = cx - r - 1; x <= cx + r + 1; ++x) {
        int dx = x - cx;
        int dy = y - cy;
        float dist = sqrtf(static_cast<float>(dx * dx + dy * dy));
        if (dist < (static_cast<float>(r) - 0.9f) + hashFloat(x, y, 5) * 1.6f) {
          float v = static_cast<float>(dx + dy) / (static_cast<float>(r) * 3.0f) + hashFloat(x, y, 9);
          RGB col = (v > 0.85f) ? cDark : ((v >= 0.35f) ? cMid : cLight);
          col = lerpRGB(col, bgr(0x96acff), dl.warm * 0.3f);
          col = lerpRGB(col, bgr(0x783c46), nightHalf);
          setPixel(bg, x, y, col);
        }
      }
    }
  }

  // Night stars (only on unobstructed sky pixels outside date HUD)
  int starCount = 0;
  if (dl.night > 0.3f) {
    for (int i = 0; i < 400 && starCount < 18; ++i) {
      int sx = static_cast<int>(hash3(i, 1, 77) & 63U);
      int sy = static_cast<int>(hash3(i, 2, 77) % 34U);
      uint16_t sky565 = to565(lerpRGB(dl.skyTop, dl.skyBot, static_cast<float>(sy) / 41.0f));
      if (bg[sy * 64 + sx] == sky565 && (sx < 43 || sy > 14)) {
        stars[starCount].x = static_cast<uint8_t>(sx);
        stars[starCount].y = static_cast<uint8_t>(sy);
        stars[starCount].phase = hashFloat(i, 3, 77) * 6.28f;
        ++starCount;
      }
    }
  }
  *outStarCount = starCount;
}

// ============================================================================
// 3. Shooter (太空射击表盘)
// ============================================================================

struct ShooterEnemy {
  float x, y, vy, phase;
  bool isUfo;
  bool active;
};

struct ShooterBullet {
  float x, y;
  bool active;
};

struct ShooterExplosion {
  float x, y;
  uint32_t startMs;
  bool active;
  RGB col;
};

static const char* const SHOOTER_UFO_SPRITE[5] = {
  "..PPPP..",
  ".PCCCCP.",
  "PPPPPPPP",
  ".Y.Y.Y.Y",
  "........",
};

static const char* const SHOOTER_ASTEROID_SPRITE[6] = {
  ".GGGG.",
  "GgGGGG",
  "GGGgGG",
  "GGGGgG",
  "GgGGGG",
  ".GGGG.",
};

static const char* const SHOOTER_SHIP_SPRITE[8] = {
  "....W....",
  "...WCW...",
  "...WCW...",
  "..WWWWW..",
  ".RWBWBWR.",
  "RWWWWWWWR",
  "R.WW.WW.R",
  "..O...O..",
};

// ============================================================================
// 4. Snake (贪吃蛇自动寻路表盘)
// ============================================================================

struct SnakeState {
  bool wall[32][32];
  uint8_t sx[60];
  uint8_t sy[60];
  int len;
  int score;
  int foodX;
  int foodY;
  uint32_t deadUntilMs;
  uint32_t lastStepMs;
  uint32_t lastFrameMs;
  char lastTime[8];
  bool inited;
  Rng32 rng;
};

static const int SNAKE_DX[4] = {1, 0, -1, 0};
static const int SNAKE_DY[4] = {0, 1, 0, -1};

static bool snakeIsBlocked(const SnakeState& s, int x, int y, bool ignoreTail) {
  if (x < 0 || x >= 32 || y < 4 || y >= 32) return true;
  if (s.wall[y][x]) return true;
  int lim = s.len - (ignoreTail ? 1 : 0);
  for (int i = 0; i < lim; ++i) {
    if (s.sx[i] == x && s.sy[i] == y) return true;
  }
  return false;
}

static void snakeBuildWalls(SnakeState& s, uint16_t* scratchBuf, const char* timeStr) {
  fillScreen(scratchBuf, rgb(0, 0, 0));
  int tw = largeTextWidth(timeStr, 2);
  drawLargeTextShadow(scratchBuf, (64 - tw) / 2, 24, timeStr, bgr(0xffffff), 2, nullptr);
  for (int gy = 0; gy < 32; ++gy) {
    const uint16_t* r0 = scratchBuf + (gy * 2) * 64;
    const uint16_t* r1 = r0 + 64;
    for (int gx = 0; gx < 32; ++gx) {
      int px = gx * 2;
      int cnt = (r0[px] != 0) + (r0[px + 1] != 0) + (r1[px] != 0) + (r1[px + 1] != 0);
      s.wall[gy][gx] = (cnt >= 2);
    }
  }
}

static void snakeSpawnFood(SnakeState& s) {
  uint8_t vis[1024];
  int16_t queue[1024];
  memset(vis, 0, sizeof(vis));

  int startIdx = static_cast<int>(s.sy[0]) * 32 + static_cast<int>(s.sx[0]);
  vis[startIdx] = 1;
  queue[0] = static_cast<int16_t>(startIdx);
  int head = 0, tail = 1, freeCount = 0;

  while (head < tail) {
    int cur = queue[head++];
    int cx = cur & 31;
    int cy = cur >> 5;
    for (int d = 0; d < 4; ++d) {
      int nx = cx + SNAKE_DX[d];
      int ny = cy + SNAKE_DY[d];
      if (nx >= 0 && nx < 32 && ny >= 4 && ny < 32) {
        int idx = ny * 32 + nx;
        if (!s.wall[ny][nx] && !vis[idx]) {
          vis[idx] = 1;
          queue[tail++] = static_cast<int16_t>(idx);
          if (!snakeIsBlocked(s, nx, ny, false)) {
            ++freeCount;
          }
        }
      }
    }
  }

  if (freeCount > 0) {
    int pick = s.rng.range(0, freeCount);
    for (int i = 1; i < tail; ++i) {
      int idx = queue[i];
      int x = idx & 31;
      int y = idx >> 5;
      if (!snakeIsBlocked(s, x, y, false)) {
        if (pick == 0) {
          s.foodX = x;
          s.foodY = y;
          return;
        }
        --pick;
      }
    }
  }
}

static void snakeReset(SnakeState& s) {
  s.score = 0;
  s.len = 6;
  for (int i = 0; i < 6; ++i) {
    s.sx[i] = static_cast<uint8_t>(8 - i);
    s.sy[i] = 6;
  }
  snakeSpawnFood(s);
}

static int snakeChooseDir(const SnakeState& s) {
  int16_t dist[1024];
  int16_t queue[1024];
  for (int i = 0; i < 1024; ++i) dist[i] = -1;

  int foodIdx = s.foodY * 32 + s.foodX;
  dist[foodIdx] = 0;
  queue[0] = static_cast<int16_t>(foodIdx);
  int head = 0, tail = 1;

  int hx = s.sx[0];
  int hy = s.sy[0];

  while (head < tail) {
    int cur = queue[head++];
    int cx = cur & 31;
    int cy = cur >> 5;
    for (int d = 0; d < 4; ++d) {
      int nx = cx + SNAKE_DX[d];
      int ny = cy + SNAKE_DY[d];
      if ((nx != hx || ny != hy) && !snakeIsBlocked(s, nx, ny, true)) {
        int idx = ny * 32 + nx;
        if (dist[idx] < 0) {
          dist[idx] = static_cast<int16_t>(dist[cur] + 1);
          queue[tail++] = static_cast<int16_t>(idx);
        }
      }
    }
  }

  int bestDir = -1;
  int bestDist = 30000;
  for (int d = 0; d < 4; ++d) {
    int nx = hx + SNAKE_DX[d];
    int ny = hy + SNAKE_DY[d];
    if (!snakeIsBlocked(s, nx, ny, true)) {
      int dd = dist[ny * 32 + nx];
      if (dd >= 0 && dd < bestDist) {
        bestDist = dd;
        bestDir = d;
      }
    }
  }

  if (bestDir == -1) {
    int bestExits = -1;
    for (int d = 0; d < 4; ++d) {
      int nx = hx + SNAKE_DX[d];
      int ny = hy + SNAKE_DY[d];
      if (!snakeIsBlocked(s, nx, ny, true)) {
        int exits = 0;
        for (int k = 0; k < 4; ++k) {
          if (!snakeIsBlocked(s, nx + SNAKE_DX[k], ny + SNAKE_DY[k], true)) {
            ++exits;
          }
        }
        if (exits > bestExits) {
          bestExits = exits;
          bestDir = d;
        }
      }
    }
  }
  return bestDir;
}

static void snakeStep(SnakeState& s, uint32_t ms) {
  int dir = snakeChooseDir(s);
  if (dir < 0) {
    s.deadUntilMs = ms + 900U;
    return;
  }
  int nx = static_cast<int>(s.sx[0]) + SNAKE_DX[dir];
  int ny = static_cast<int>(s.sy[0]) + SNAKE_DY[dir];
  bool ate = (nx == s.foodX && ny == s.foodY);
  if (ate && s.len < 60) {
    ++s.len;
  }
  for (int i = s.len - 1; i > 0; --i) {
    s.sx[i] = s.sx[i - 1];
    s.sy[i] = s.sy[i - 1];
  }
  s.sx[0] = static_cast<uint8_t>(nx);
  s.sy[0] = static_cast<uint8_t>(ny);
  if (ate) {
    ++s.score;
    if (s.len >= 60) {
      s.len = 8;
    }
    snakeSpawnFood(s);
  }
}

} // namespace

// ============================================================================
// Public Renderers
// ============================================================================

void renderRain(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  static uint16_t s_wetBg[4096];
  static uint8_t s_trail[4096];
  static RainStaticDrop s_drops[34];
  static RainSlideDrop s_slides[4];
  static bool s_inited = false;
  static uint32_t s_lastFrameMs = 0;
  static uint32_t s_lastUpdateMs = 0;
  static uint32_t s_nextSlideMs = 0;
  static float s_trailAcc = 0.0f;
  static Rng32 s_rng(0x5241494eu);
  static uint32_t s_seenB = 0;
  static uint32_t s_flashUntil = 0;

  bool switched = false;
  uint16_t* baseBg = sharedBgBuf(13, &switched);

  if (!s_inited) {
    memset(s_trail, 0, sizeof(s_trail));
    for (int i = 0; i < 34; ++i) {
      s_drops[i].x = static_cast<float>(s_rng.range(1, 63));
      s_drops[i].y = static_cast<float>(s_rng.range(1, 63));
      s_drops[i].r = static_cast<float>(s_rng.range(0, 120)) / 100.0f + 0.8f;
    }
    for (int i = 0; i < 4; ++i) s_slides[i].active = false;
    s_nextSlideMs = ms + 800U;
    s_lastUpdateMs = ms;
    s_lastFrameMs = ms - 33U;
    s_trailAcc = 0.0f;
    rainBuildBackground(baseBg, s_wetBg);
    s_inited = true;
  } else if (switched) {
    rainBuildBackground(baseBg, s_wetBg);
  }

  // B-key interaction: sudden heavy raindrop squall (all 4 big droplets race down glass) + lightning flash!
  if (consumeFaceAction(s_seenB, 11)) {
    s_flashUntil = ms + 240U;
    for (int i = 0; i < 4; ++i) {
      RainSlideDrop& s = s_slides[i];
      s.x = float(10 + i * 14 + s_rng.range(-3, 4));
      s.y = float(4 + s_rng.range(0, 12));
      s.r = 2.0f + float(s_rng.range(0, 40)) * 0.01f;
      s.vy = 10.0f;
      s.pause = 0.0f;
      s.targetX = s.x;
      s.dir = (i & 1) ? 1 : -1;
      s.seed = s_rng.range(1, 100000);
      s.active = true;
    }
  }

  if (ms - s_lastFrameMs > 32U) {
    s_lastFrameMs = ms;
    float dt = fminf(static_cast<float>(ms - s_lastUpdateMs) / 1000.0f, 0.1f);
    s_lastUpdateMs = ms;

    if (s_trailAcc + dt <= 0.25f) {
      s_trailAcc += dt;
    } else {
      s_trailAcc = 0.0f;
      for (int i = 0; i < 4096; ++i) {
        if (s_trail[i] > 0) --s_trail[i];
      }
    }

    if (static_cast<int32_t>(ms - s_nextSlideMs) >= 0) {
      for (int i = 0; i < 4; ++i) {
        if (!s_slides[i].active) {
          int k = s_rng.range(0, 34);
          RainSlideDrop& s = s_slides[i];
          s.x = s_drops[k].x;
          s.y = s_drops[k].y;
          s.r = static_cast<float>(s_rng.range(0, 60)) / 100.0f + 1.5f;
          s.vy = 0.0f;
          s.pause = 0.0f;
          s.targetX = s_drops[k].x;
          s.dir = (s_rng.range(0, 2) != 0) ? 1 : -1;
          s.seed = s_rng.range(1, 100000);
          s.active = true;

          s_drops[k].x = static_cast<float>(s_rng.range(1, 63));
          s_drops[k].y = static_cast<float>(s_rng.range(1, 40));
          break;
        }
      }
      s_nextSlideMs = ms + 900U + static_cast<uint32_t>(s_rng.range(0, 1800));
    }

    for (int i = 0; i < 4; ++i) {
      RainSlideDrop& s = s_slides[i];
      if (!s.active) continue;
      if (s.pause > 0.0f) { s.pause -= dt; continue; }

      int rx = static_cast<int>(roundf(s.x));
      int iy = static_cast<int>(s.y);
      bool onWet = (static_cast<unsigned>(iy + 2) < 64U &&
                    static_cast<unsigned>(rx) < 64U &&
                    s_trail[(iy + 2) * 64 + rx] >= 121U);

      float accel = onWet ? 46.0f : 22.0f;
      float maxV = onWet ? 22.0f : 11.0f;
      s.vy = fminf(s.vy + accel * dt, maxV);
      s.y += s.vy * dt;
      int newIy = static_cast<int>(s.y);

      if (newIy != iy) {
        int ny = newIy + 2;
        int ny4 = ny / 4;
        int bestDx = 0;
        float bestCost = 1.0e9f;
        for (int dx = -2; dx <= 2; ++dx) {
          int nx = rx + dx;
          if (nx >= 1 && nx <= 62 && ny < 64) {
            float cost = hashFloat(nx >> 1, ny4, s.seed) * 0.6f
                       + hashFloat(nx, ny, s.seed + 1) * 0.4f;
            if (ny >= 0 && s_trail[ny * 64 + nx] > 80U) cost -= 0.6f;
            if (static_cast<int>(s.dir) * dx < 0) cost += 0.12f;
            cost += static_cast<float>(dx < 0 ? -dx : dx) * 0.1f;
            if (cost < bestCost) { bestCost = cost; bestDx = dx; }
          }
        }
        s.targetX = static_cast<float>(rx) + static_cast<float>(bestDx) * 0.9f;
        if (bestDx != 0) s.dir = static_cast<int8_t>(bestDx);

        if (!onWet && s_rng.range(0, 100) < 6) {
          s.vy = 0.0f;
          s.pause = static_cast<float>(s_rng.range(0, 50)) / 100.0f + 0.15f;
        }
      }

      s.x += (s.targetX - s.x) * fminf(1.0f, dt * 8.0f);

      for (int k = 0; k < 34; ++k) {
        RainStaticDrop& d = s_drops[k];
        if (fabsf(d.x - s.x) < s.r + d.r && d.y > s.y - 1.0f && d.y < s.y + 2.0f) {
          s.r = fminf(s.r + d.r * 0.15f, 2.4f);
          s.vy += 4.0f;
          d.x = static_cast<float>(s_rng.range(1, 63));
          d.y = static_cast<float>(s_rng.range(1, 40));
          d.r = static_cast<float>(s_rng.range(0, 100)) / 100.0f + 0.6f;
        }
      }

      int cx = static_cast<int>(roundf(s.x));
      int cy = static_cast<int>(s.y);
      for (int dy = -2; dy <= 1; ++dy) {
        int ty = cy + dy;
        if (static_cast<unsigned>(ty) >= 64U) continue;
        for (int dx = -2; dx <= 2; ++dx) {
          int tx = cx + dx;
          if (static_cast<unsigned>(tx) >= 64U) continue;
          int adx = (dx < 0) ? -dx : dx;
          if (adx == 2 && dy != 0) continue;
          uint8_t val = (adx == 2) ? 150U : 255U;
          uint8_t& cell = s_trail[ty * 64 + tx];
          if (cell < val) cell = val;
        }
      }

      if (s_rng.range(0, 100) < 3) {
        int k = s_rng.range(0, 34);
        s_drops[k].x = s.x;
        s_drops[k].y = s.y - 2.0f;
        s_drops[k].r = 0.6f;
      }

      if (s.y > 66.0f) s.active = false;
    }
  }

  // Composite baseBg + wetBg using trail mask
  for (int i = 0; i < 4096; ++i) {
    uint8_t tr = s_trail[i];
    if (tr == 0U) {
      buf[i] = baseBg[i];
    } else {
      RGB c = lerpRGB(from565(baseBg[i]), from565(s_wetBg[i]), static_cast<float>(tr) / 255.0f);
      buf[i] = to565(c);
    }
  }

  // Softly breathing distant warm streetlamp & neon bokeh behind foggy glass
  float sec = static_cast<float>(ms) / 1000.0f;
  float bPulse = 0.55f + 0.45f * sinf(sec * 1.4f);
  fillCircleAA(buf, 12.0f, 44.0f, 3.2f, scaleRGB(rgb(255, 162, 64), 0.25f * bPulse));
  fillCircleAA(buf, 52.0f, 38.0f, 2.8f, scaleRGB(rgb(64, 212, 255), 0.25f * (1.0f - bPulse * 0.4f)));

  // Lightning flash overlay from B key
  if (int32_t(s_flashUntil - ms) > 0) {
    float f = float(s_flashUntil - ms) / 240.0f;
    for (int i = 0; i < 4096; ++i) {
      buf[i] = to565(lerpRGB(from565(buf[i]), rgb(215, 232, 255), f * 0.48f));
    }
  }

  for (int i = 0; i < 34; ++i) {
    rainDrawDrop(buf, s_wetBg, s_drops[i].x, s_drops[i].y, s_drops[i].r);
  }
  for (int i = 0; i < 4; ++i) {
    if (s_slides[i].active) {
      rainDrawDrop(buf, s_wetBg, s_slides[i].x, s_slides[i].y, s_slides[i].r);
      rainDrawDrop(buf, s_wetBg, s_slides[i].x, s_slides[i].y + 1.0f, s_slides[i].r * 0.8f);
    }
  }

  char timeStr[16];
  formatTime(timeStr, t.hour, t.minute, true);
  int tw = largeTextWidth(timeStr, 1);
  RGB shadow = rgb(20, 12, 40);
  drawLargeTextShadow(buf, (64 - tw) / 2, 3, timeStr, bgr(0xfff2f0), 1, &shadow);
}

void renderSakura(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  static SakuraPetal s_petals[24];
  static SakuraStar s_stars[18];
  static int s_starCount = 0;
  static float s_night = 0.0f;
  static int s_lastCacheKey = -1;
  static uint32_t s_lastFrameMs = 0;
  static uint32_t s_lastUpdateMs = 0;
  static bool s_inited = false;
  static Rng32 s_rng(0x53414b55u);
  static uint32_t s_seenB = 0;
  static uint32_t s_gustUntil = 0;

  bool switched = false;
  uint16_t* bgBuf = sharedBgBuf(2, &switched);

  if (!s_inited) {
    for (int i = 0; i < 24; ++i) sakuraSpawnPetal(s_rng, s_petals[i], true);
    s_lastUpdateMs = ms;
    s_lastFrameMs = ms - 50U;
    s_lastCacheKey = -1;
    s_inited = true;
  }

  // B-key interaction: 4-second swirling Sakura Blizzard!
  if (consumeFaceAction(s_seenB, 0)) {
    s_gustUntil = ms + 4000U;
  }
  bool gust = int32_t(s_gustUntil - ms) > 0;

  int minutesOfDay = t.hour * 60 + t.minute;
  int cacheKey = t.day * 1440 + minutesOfDay;
  if (switched || cacheKey != s_lastCacheKey) {
    sakuraBuildBackground(bgBuf, minutesOfDay, &s_night, s_stars, &s_starCount);
    s_lastCacheKey = cacheKey;
  }

  int activeN = gust ? 24 : 16;
  if (ms - s_lastFrameMs > 39U) {
    s_lastFrameMs = ms;
    float dt = static_cast<float>(ms - s_lastUpdateMs) / 1000.0f;
    if (dt > 0.2f) dt = 0.2f;
    s_lastUpdateMs = ms;

    float tSec = static_cast<float>(ms) / 1000.0f;
    float gMul = gust ? 2.4f : 1.0f;
    for (int i = 0; i < 24; ++i) {
      SakuraPetal& p = s_petals[i];
      p.x += (p.vx * gMul + sinf(p.phase + tSec * (gust ? 3.2f : 1.7f)) * (gust ? 6.0f : 2.5f)) * dt;
      p.y += p.vy * (gust ? 1.35f : 1.0f) * dt;
      if (p.y > 63.0f || p.x > 64.0f) sakuraSpawnPetal(s_rng, p, false);
    }
  }

  memcpy(buf, bgBuf, 4096 * sizeof(uint16_t));

  float tSec = static_cast<float>(ms) / 1000.0f;
  for (int i = 0; i < s_starCount; ++i) {
    float twk = 0.5f + sinf(s_stars[i].phase + tSec * 2.1f) * 0.5f;
    float a = (0.45f + twk * 0.55f) * s_night;
    blendPixel(buf, s_stars[i].x, s_stars[i].y, bgr(0xfff0eb), a);
  }

  // Passing tiny swallow bird gliding across upper sky
  int swX = int(fmodf(tSec * 9.5f, 92.0f)) - 12;
  int swY = 14 + int(sinf(tSec * 2.1f) * 2.5f);
  int swWing = (fmodf(tSec * 4.0f, 1.0f) < 0.5f) ? 1 : 0;
  RGB swCol = lerpRGB(rgb(42, 46, 68), rgb(18, 20, 36), s_night);
  setPixel(buf, swX, swY, swCol);
  setPixel(buf, swX - 1, swY - swWing, swCol);
  setPixel(buf, swX + 1, swY - swWing, swCol);

  // Shimmering river + bobbing floating pink petals on water surface
  int shimmerShift = static_cast<int>(ms / 350U);
  float shimmerAlpha = (1.0f - s_night * 0.6f) * 0.35f;
  for (int y = 43; y < 49; y += 2) {
    for (int x = 0; x < 64; ++x) {
      if (hashFloat(x + shimmerShift, y, 31) > 0.86f) {
        blendPixel(buf, x, y, bgr(0xfff0e6), shimmerAlpha);
      }
    }
  }
  for (int i = 0; i < 4; ++i) {
    int rx = int(fmodf(float(i * 17) + tSec * 2.8f, 64.0f));
    int ry = 44 + (i & 1) * 2;
    blendPixel(buf, rx, ry, rgb(255, 186, 214), 0.78f);
  }

  for (int i = 0; i < activeN; ++i) {
    const SakuraPetal& p = s_petals[i];
    RGB base = (p.type == 0U) ? rgb(255, 226, 236) : rgb(255, 180, 206);
    RGB col = lerpRGB(base, bgr(0x8c5a78), s_night * 0.4f);
    int ix = static_cast<int>(p.x);
    int iy = static_cast<int>(p.y);
    setPixel(buf, ix, iy, col);
    setPixel(buf, ix + 1, iy, col);
    if (p.type != 1U) {
      setPixel(buf, ix, iy + 1, scaleRGB(col, 0.85f));
      if (p.type == 2U) setPixel(buf, ix + 1, iy + 1, scaleRGB(col, 0.75f));
    }
  }

  char textBuf[16];
  RGB topShadow = rgb(20, 24, 50);
  sprintf(textBuf, "%02d.%02d", t.month, t.day);
  drawSmallTextShadow(buf, 62 - smallTextWidth(textBuf, 1), 2, textBuf, bgr(0xfffafa), 1, &topShadow);

  const char* wd = weekdayStr(t.wday);
  drawSmallTextShadow(buf, 62 - smallTextWidth(wd, 1), 8, wd, bgr(0xfffafa), 1, &topShadow);

  formatTime(textBuf, t.hour, t.minute, true);
  RGB timeShadow = rgb(10, 26, 16);
  drawLargeTextShadow(buf, (64 - largeTextWidth(textBuf, 1)) / 2, 51,
                      textBuf, rgb(255, 246, 232), 1, &timeShadow);
}

void renderShooter(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  static float s_shipX = 28.0f;
  static float s_starScroll[3] = {0.0f, 0.0f, 0.0f};
  static ShooterEnemy s_enemies[6];
  static ShooterBullet s_bullets[8];
  static ShooterExplosion s_exps[6];
  static int s_score = 0;
  static uint32_t s_lastFrameMs = 0;
  static uint32_t s_lastUpdateMs = 0;
  static uint32_t s_nextSpawnMs = 0;
  static uint32_t s_nextFireMs = 0;
  static bool s_inited = false;
  static Rng32 s_rng(0x53484f54u);
  static uint32_t s_seenB = 0;
  static uint32_t s_shieldUntil = 0;

  if (!s_inited) {
    for (int i = 0; i < 6; ++i) s_enemies[i].active = false;
    for (int i = 0; i < 8; ++i) s_bullets[i].active = false;
    for (int i = 0; i < 6; ++i) s_exps[i].active = false;
    s_shipX = 28.0f;
    s_starScroll[0] = s_starScroll[1] = s_starScroll[2] = 0.0f;
    s_score = 0;
    s_lastUpdateMs = ms;
    s_lastFrameMs = ms - 30U;
    s_nextSpawnMs = ms + 500U;
    s_nextFireMs = ms;
    s_inited = true;
  }

  // B-key interaction: Triple-spread Mega Plasma Volley + Energy Shield Flash!
  if (consumeFaceAction(s_seenB, 8)) {
    s_shieldUntil = ms + 1200U;
    static const float OFFSETS[3] = {-3.0f, 0.0f, 3.0f};
    int fired = 0;
    for (int i = 0; i < 8 && fired < 3; ++i) {
      if (!s_bullets[i].active) {
        s_bullets[i].active = true;
        s_bullets[i].x = fmaxf(2.0f, fminf(61.0f, s_shipX + 4.0f + OFFSETS[fired]));
        s_bullets[i].y = 52.0f;
        fired++;
      }
    }
    // Also immediately spawn a juicy UFO target if screen is quiet
    bool anyActive = false;
    for (int i = 0; i < 6; ++i) if (s_enemies[i].active) anyActive = true;
    if (!anyActive) {
      s_enemies[0] = {true, true, s_shipX, 16.0f, 6.5f, 0.0f};
    }
  }

  static const float STAR_SPEEDS[3] = {4.0f, 9.0f, 18.0f};
  static const RGB STAR_COLS[3] = {
    rgb(60, 60, 90),
    rgb(130, 130, 170),
    rgb(230, 230, 255),
  };

  if (ms - s_lastFrameMs > 29U) {
    s_lastFrameMs = ms;
    float dt = fminf(static_cast<float>(ms - s_lastUpdateMs) / 1000.0f, 0.1f);
    s_lastUpdateMs = ms;

    for (int i = 0; i < 3; ++i) s_starScroll[i] = fmodf(s_starScroll[i] + STAR_SPEEDS[i] * dt, 64.0f);

    if (static_cast<int32_t>(ms - s_nextSpawnMs) >= 0) {
      for (int i = 0; i < 6; ++i) {
        if (!s_enemies[i].active) {
          ShooterEnemy& e = s_enemies[i];
          e.active = true;
          e.isUfo = (s_rng.range(0, 3) == 0);
          e.x = static_cast<float>(s_rng.range(2, 54));
          e.y = 9.0f;
          e.vy = static_cast<float>(s_rng.range(0, 50)) / 10.0f + 5.0f;
          e.phase = static_cast<float>(s_rng.range(0, 628)) / 100.0f;
          break;
        }
      }
      s_nextSpawnMs = ms + 600U + static_cast<uint32_t>(s_rng.range(0, 800));
    }

    const ShooterEnemy* target = nullptr;
    for (int i = 0; i < 6; ++i) {
      if (s_enemies[i].active && (!target || s_enemies[i].y > target->y)) target = &s_enemies[i];
    }

    float wantX;
    if (!target) {
      wantX = 28.0f + sinf(static_cast<float>(ms) / 1500.0f) * 14.0f;
    } else {
      float halfW = target->isUfo ? 4.0f : 3.0f;
      wantX = (target->x + halfW) - 4.0f;
    }

    float dx = wantX - s_shipX;
    float dir = (dx > 0.0f) ? 1.0f : -1.0f;
    float dist = fabsf(dx);
    s_shipX += fminf(dist, dt * 26.0f) * dir;
    if (s_shipX < 0.0f) s_shipX = 0.0f;
    else if (s_shipX > 55.0f) s_shipX = 55.0f;

    if (target && target->y > 24.0f && dist < 3.0f && static_cast<int32_t>(ms - s_nextFireMs) >= 0) {
      for (int i = 0; i < 8; ++i) {
        if (!s_bullets[i].active) {
          s_bullets[i].active = true;
          s_bullets[i].x = s_shipX + 4.0f;
          s_bullets[i].y = 53.0f;
          break;
        }
      }
      s_nextFireMs = ms + 420U;
    }

    for (int i = 0; i < 8; ++i) {
      if (s_bullets[i].active) {
        s_bullets[i].y -= dt * 60.0f;
        if (s_bullets[i].y < 13.0f) s_bullets[i].active = false;
      }
    }

    for (int i = 0; i < 6; ++i) {
      ShooterEnemy& e = s_enemies[i];
      if (!e.active) continue;
      e.y += e.vy * dt;
      if (e.isUfo) e.x += sinf(static_cast<float>(ms) / 400.0f + e.phase) * 10.0f * dt;
      if (e.y > 64.0f) { e.active = false; continue; }
      int ew = e.isUfo ? 8 : 6;
      int eh = e.isUfo ? 4 : 6;
      for (int j = 0; j < 8; ++j) {
        ShooterBullet& b = s_bullets[j];
        if (!b.active) continue;
        if (b.x >= e.x - 1.0f && b.x < e.x + static_cast<float>(ew) + 1.0f &&
            b.y >= e.y && b.y < e.y + static_cast<float>(eh)) {
          b.active = false;
          e.active = false;
          ++s_score;
          for (int k = 0; k < 6; ++k) {
            if (!s_exps[k].active) {
              s_exps[k].active = true;
              s_exps[k].startMs = ms;
              s_exps[k].x = e.x + static_cast<float>(ew) * 0.5f;
              s_exps[k].y = e.y + static_cast<float>(eh) * 0.5f;
              s_exps[k].col = e.isUfo ? rgb(255, 120, 230) : rgb(255, 180, 80);
              break;
            }
          }
          break;
        }
      }
    }

    for (int i = 0; i < 6; ++i) {
      if (s_exps[i].active && (ms - s_exps[i].startMs) > 450U) s_exps[i].active = false;
    }
  }

  // Deep space nebula wisps + parallax stars
  fillScreen(buf, bgr(0x0a0202));
  float nebY = fmodf(s_starScroll[0] * 0.5f, 64.0f);
  fillCircleAA(buf, 18.0f, fmodf(28.0f + nebY, 54.0f) + 10.0f, 11.0f, rgb(18, 8, 34));
  fillCircleAA(buf, 48.0f, fmodf(44.0f + nebY * 0.7f, 54.0f) + 10.0f, 9.0f, rgb(8, 22, 34));

  for (int layer = 0; layer < 3; ++layer) {
    int scroll = static_cast<int>(s_starScroll[layer]);
    for (int i = 0; i < 12; ++i) {
      int sx = static_cast<int>(hash3(i, layer, 21) & 63U);
      int sy = (static_cast<int>(hash3(i, layer, 22) & 63U) + scroll) & 63;
      if (sy > 12) setPixel(buf, sx, sy, STAR_COLS[layer]);
    }
  }

  // Render enemies
  static const SpritePal ASTEROID_PAL[2] = {
    {'G', rgb(150, 120, 100)},
    {'g', rgb(95, 75, 65)},
  };
  bool ufoBlink = (((ms / 200U) & 1U) != 0U);
  SpritePal ufoPal[3] = {
    {'P', rgb(200, 80, 220)},
    {'C', rgb(140, 230, 255)},
    {'Y', ufoBlink ? rgb(255, 120, 60) : rgb(255, 220, 80)},
  };
  for (int i = 0; i < 6; ++i) {
    const ShooterEnemy& e = s_enemies[i];
    if (!e.active) continue;
    int ix = static_cast<int>(e.x), iy = static_cast<int>(e.y);
    if (e.isUfo) drawSprite(buf, ix, iy, SHOOTER_UFO_SPRITE, 5, ufoPal, 3, false);
    else drawSprite(buf, ix, iy, SHOOTER_ASTEROID_SPRITE, 6, ASTEROID_PAL, 2, false);
  }

  // Render glowing plasma bullets
  bool shielded = int32_t(s_shieldUntil - ms) > 0;
  for (int i = 0; i < 8; ++i) {
    if (!s_bullets[i].active) continue;
    int bx = static_cast<int>(s_bullets[i].x), by = static_cast<int>(s_bullets[i].y);
    setPixel(buf, bx, by, shielded ? rgb(120, 255, 255) : bgr(0xa0ff78));
    setPixel(buf, bx, by + 1, shielded ? rgb(45, 180, 255) : bgr(0x50a028));
    blendPixel(buf, bx, by + 2, rgb(80, 210, 255), 0.45f);
  }

  // Render explosions with expanding shockwave
  for (int i = 0; i < 6; ++i) {
    const ShooterExplosion& ex = s_exps[i];
    if (!ex.active) continue;
    float p = static_cast<float>(ms - ex.startMs) / 450.0f;
    float a = 1.0f - p;
    for (int k = 0; k < 8; ++k) {
      float ang = 0.3f + static_cast<float>(k) * 0.785f;
      int px = static_cast<int>(ex.x + cosf(ang) * p * 7.5f);
      int py = static_cast<int>(ex.y + sinf(ang) * p * 7.5f);
      blendPixel(buf, px, py, ex.col, a);
    }
    if (p < 0.35f) fillCircleAA(buf, ex.x, ex.y, a * 2.8f, bgr(0xdcffff));
  }

  // Energy Shield bubble around ship on B key!
  if (shielded) {
    float sa = float(s_shieldUntil - ms) / 1200.0f;
    for (int k = 0; k < 16; ++k) {
      float ang = float(k) * 0.3927f + float(ms) * 0.008f;
      blendPixel(buf, int(s_shipX + 4.0f + cosf(ang) * 5.8f), int(57.5f + sinf(ang) * 4.8f), rgb(90, 238, 255), sa * 0.85f);
    }
  }

  // Render player ship + twin thruster spark
  bool thrustBright = (((ms / 80U) & 1U) != 0U);
  SpritePal shipPal[5] = {
    {'W', rgb(225, 230, 245)},
    {'C', rgb(90, 200, 255)},
    {'B', rgb(60, 90, 200)},
    {'R', rgb(230, 60, 60)},
    {'O', thrustBright ? rgb(255, 170, 40) : rgb(255, 90, 20)},
  };
  drawSprite(buf, static_cast<int>(s_shipX), 54, SHOOTER_SHIP_SPRITE, 8, shipPal, 5, false);
  blendPixel(buf, int(s_shipX) + 4, 62 + (thrustBright ? 1 : 0), rgb(255, 220, 96), 0.75f);

  // HUD bar
  fillRect(buf, 0, 0, 64, 13, rgb(0, 0, 0));
  fillRect(buf, 0, 12, 64, 1, bgr(0x783c32));

  char textBuf[16];
  formatTime(textBuf, t.hour, t.minute, true);
  drawLargeTextShadow(buf, 2, 1, textBuf, bgr(0xffffff), 1, nullptr);

  sprintf(textBuf, "%02d.%02d", t.month, t.day);
  drawSmallTextShadow(buf, 62 - smallTextWidth(textBuf, 1), 1, textBuf, bgr(0xffaa96), 1, nullptr);

  sprintf(textBuf, "%d", s_score % 1000);
  drawSmallTextShadow(buf, 62 - smallTextWidth(textBuf, 1), 7, textBuf, bgr(0x50d2ff), 1, nullptr);
}

void renderSnake(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  static SnakeState s;
  static uint32_t s_seenB = 0;
  static uint32_t s_rainbowUntil = 0;
  static int s_lastScore = 0;
  static uint32_t s_eatFlashMs = 0;
  static int s_eatX = 0, s_eatY = 0;

  if (!s.inited) {
    memset(s.wall, 0, sizeof(s.wall));
    s.len = 0; s.score = 0; s.foodX = 0; s.foodY = 0;
    s.deadUntilMs = 0; s.lastStepMs = ms; s.lastFrameMs = ms - 30U;
    s.lastTime[0] = '\0'; s.rng = Rng32(0x534e414bu);
    s.inited = true;
    s_lastScore = 0;
  }

  // B-key interaction: Activate 4.5-second Rainbow Turbo Boost & Golden Super Apple!
  if (consumeFaceAction(s_seenB, 4)) {
    s_rainbowUntil = ms + 4500U;
    if (s.deadUntilMs != 0U) { s.deadUntilMs = 0U; snakeReset(s); }
    snakeSpawnFood(s);
  }
  bool rainbow = int32_t(s_rainbowUntil - ms) > 0;

  if (ms - s.lastFrameMs >= 30U) {
    s.lastFrameMs = ms;

    char timeStr[8];
    formatTime(timeStr, t.hour, t.minute, true);
    if (strcmp(timeStr, s.lastTime) != 0) {
      strcpy(s.lastTime, timeStr);
      snakeBuildWalls(s, buf, timeStr);
      bool needReset = (s.len == 0);
      for (int i = 0; i < s.len && !needReset; ++i) {
        if (s.wall[s.sy[i]][s.sx[i]]) needReset = true;
      }
      if (needReset) snakeReset(s);
      else if (s.wall[s.foodY][s.foodX]) snakeSpawnFood(s);
    }

    bool dying = (s.deadUntilMs != 0U && static_cast<int32_t>(s.deadUntilMs - ms) > 0);
    if (!dying) {
      if (s.deadUntilMs != 0U && static_cast<int32_t>(ms - s.deadUntilMs) >= 0) {
        s.deadUntilMs = 0U;
        snakeReset(s);
      }
      uint32_t stepDelay = rainbow ? 52U : 89U;
      if (ms - s.lastStepMs > stepDelay) {
        s.lastStepMs = ms;
        int prevFx = s.foodX, prevFy = s.foodY;
        snakeStep(s, ms);
        if (s.score != s_lastScore) {
          s_lastScore = s.score;
          s_eatX = prevFx * 2 + 1;
          s_eatY = prevFy * 2 + 1;
          s_eatFlashMs = ms;
        }
      }
    }
  }

  // Background & checkerboard
  fillScreen(buf, bgr(0x060804));
  for (int gy = 4; gy < 32; ++gy) {
    for (int gx = (gy & 1); gx < 32; gx += 2) fillRect(buf, gx * 2, gy * 2, 2, 2, bgr(0x0b0f08));
  }

  // Time walls
  for (int gy = 0; gy < 32; ++gy) {
    for (int gx = 0; gx < 32; ++gx) {
      if (s.wall[gy][gx]) {
        fillRect(buf, gx * 2, gy * 2, 2, 2, bgr(0xaf9628));
        buf[(gy * 2) * 64 + (gx * 2)] = 0x6efd;
      }
    }
  }

  // Pulsing glow halo around apple (Golden Apple during Rainbow mode!)
  float pulse = 0.55f + 0.45f * sinf(float(ms) * 0.008f);
  RGB fGlow = rainbow ? rgb(255, 212, 68) : rgb(245, 72, 72);
  blendPixel(buf, s.foodX * 2 - 1, s.foodY * 2, fGlow, 0.35f * pulse);
  blendPixel(buf, s.foodX * 2 + 2, s.foodY * 2 + 1, fGlow, 0.35f * pulse);
  blendPixel(buf, s.foodX * 2, s.foodY * 2 - 1, fGlow, 0.35f * pulse);
  blendPixel(buf, s.foodX * 2 + 1, s.foodY * 2 + 2, fGlow, 0.35f * pulse);
  fillRect(buf, s.foodX * 2, s.foodY * 2, 2, 2, rainbow ? rgb(255, 224, 58) : bgr(0x3232f0));
  if (static_cast<unsigned>(s.foodY * 2) < 64U && static_cast<unsigned>(s.foodX * 2 + 1) < 64U) {
    setPixel(buf, s.foodX * 2 + 1, s.foodY * 2, rainbow ? rgb(255, 255, 210) : rgb(140, 245, 120));
  }

  // Bite sparkle burst when apple is eaten!
  if (ms - s_eatFlashMs < 360U) {
    float ep = float(ms - s_eatFlashMs) / 360.0f;
    int r = int(ep * 5.0f) + 1;
    RGB ec = rainbow ? rgb(255, 232, 95) : rgb(165, 255, 145);
    blendPixel(buf, s_eatX - r, s_eatY, ec, 1.0f - ep);
    blendPixel(buf, s_eatX + r, s_eatY, ec, 1.0f - ep);
    blendPixel(buf, s_eatX, s_eatY - r, ec, 1.0f - ep);
    blendPixel(buf, s_eatX, s_eatY + r, ec, 1.0f - ep);
  }

  // Snake body (tail to head, vibrant rainbow shimmer during B-key boost!)
  bool dying = (s.deadUntilMs != 0U && static_cast<int32_t>(s.deadUntilMs - ms) > 0);
  bool flashOn = (((ms / 120U) & 1U) != 0U);
  static const RGB RAINBOW_PAL[6] = {
    {255,80,80}, {255,196,64}, {112,255,96}, {64,238,255}, {128,136,255}, {255,96,216}
  };
  for (int i = s.len - 1; i >= 0; --i) {
    RGB col;
    if (dying) {
      col = flashOn ? rgb(255, 80, 80) : rgb(60, 20, 20);
    } else if (rainbow) {
      col = RAINBOW_PAL[(i + int(ms / 90U)) % 6];
    } else {
      float f = static_cast<float>(i) / static_cast<float>(s.len + 4);
      col = lerpRGB(bgr(0x37781e), bgr(0x78ff96), 1.0f - f);
    }
    fillRect(buf, static_cast<int>(s.sx[i]) * 2, static_cast<int>(s.sy[i]) * 2, 2, 2, col);
  }

  // Cute snake eye + flicking red pixel tongue!
  if (s.len > 0) {
    int hx = static_cast<int>(s.sx[0]) * 2;
    int hy = static_cast<int>(s.sy[0]) * 2;
    setPixel(buf, hx + 1, hy, rgb(12, 24, 14));
    if (!dying && s.len > 1 && ((ms / 240U) % 3U) == 0U) {
      int dx = static_cast<int>(s.sx[0]) - static_cast<int>(s.sx[1]);
      int dy = static_cast<int>(s.sy[0]) - static_cast<int>(s.sy[1]);
      if (dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1) {
        setPixel(buf, hx + (dx > 0 ? 2 : (dx < 0 ? -1 : 0)), hy + (dy > 0 ? 2 : (dy < 0 ? -1 : 1)), rgb(255, 62, 82));
      }
    }
  }

  // Top HUD
  char textBuf[16];
  sprintf(textBuf, "%s %02d.%02d", weekdayStr(t.wday), t.month, t.day);
  drawSmallTextShadow(buf, 1, 1, textBuf, bgr(0xa0c896), 1, nullptr);

  sprintf(textBuf, "%d", s.score);
  drawSmallTextShadow(buf, 63 - smallTextWidth(textBuf, 1), 1, textBuf, rainbow ? rgb(255, 224, 72) : bgr(0x5a5af0), 1, nullptr);
}

} // namespace ogfx
