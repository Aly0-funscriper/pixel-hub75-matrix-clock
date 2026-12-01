#include "original_gfx.h"

namespace ogfx {

namespace {

static uint32_t g_rngState = 0x12345678U;

static inline uint32_t nextRand() {
  uint32_t x = g_rngState;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  g_rngState = x;
  return x;
}

static inline int randRange(int lo, int hi) {
  if (hi <= lo) return lo;
  return lo + int(nextRand() % uint32_t(hi - lo));
}

// ============================================================================
// 1. Analog (FUN_42007b64 / FUN_42007ba4)
// ============================================================================
static inline void analogPolar(float angle, float radius, float& outX, float& outY) {
  outX = 32.0f + sinf(angle) * radius;
  outY = 32.0f - cosf(angle) * radius;
}

// ============================================================================
// 2. Aquarium (FUN_42008024 / FUN_4200813c / FUN_42008234 / FUN_42008ad4)
// ============================================================================
struct AqFish {
  float x;
  float y;
  float vx;
  float phase;
  uint8_t kind;
};

struct AqBubble {
  float x;
  float y;
  float vy;
};

struct AquariumState {
  bool inited = false;
  uint32_t lastTickMs = 0;
  uint32_t lastUpdateMs = 0;
  AqFish fish[5];
  AqBubble bubbles[8];
};

static const int AQ_ROCKS[3][3] = {
  {44, 57, 3},
  {50, 58, 2},
  {20, 58, 2}
};

static const int AQ_SEAWEED[6][2] = {
  { 3, 22},
  { 6, 16},
  {27, 18},
  {31, 13},
  {57, 24},
  {60, 17}
};

static const RGB AQ_FISH_COLORS[3] = {
  {255, 130,  30},
  {250, 210,  40},
  { 60, 120, 245}
};

static const char* const AQ_FISH2_SPRITE[4] = {
  "..BBB.",
  "Y.BBEB",
  "YYBBBB",
  "..BB.."
};

static const char* const AQ_FISH01_SPRITE[5] = {
  "...OOO..",
  "T.OWOOO.",
  "TTOWOEOO",
  "T.OWOOO.",
  "...OOO.."
};

static void aquariumInit(AquariumState& st, uint32_t ms) {
  g_rngState ^= (ms + 0x9e3779b9U);
  if (g_rngState == 0) g_rngState = 0x12345678U;
  for (int i = 0; i < 5; ++i) {
    AqFish& f = st.fish[i];
    f.kind = uint8_t(i % 3);
    f.x = float(randRange(0, 56));
    f.y = float(i * 6 + 24 + randRange(0, 3));
    float dir = (randRange(0, 2) == 0) ? -1.0f : 1.0f;
    f.vx = (float(randRange(0, 70)) / 10.0f + 5.0f) * dir;
    f.phase = float(randRange(0, 628)) / 100.0f;
  }
  for (int i = 0; i < 8; ++i) {
    AqBubble& b = st.bubbles[i];
    b.x = float(randRange(0, 3) + 8);
    b.y = float(randRange(20, 56));
    b.vy = float(randRange(0, 60)) / 10.0f + 6.0f;
  }
  st.lastTickMs = ms;
  st.lastUpdateMs = ms;
  st.inited = true;
}

static void aquariumUpdate(AquariumState& st, float dt, uint32_t ms) {
  for (int i = 0; i < 5; ++i) {
    AqFish& f = st.fish[i];
    f.x += f.vx * dt;
    if (f.x > 60.0f && f.vx > 0.0f) {
      f.vx = -f.vx;
    }
    if (f.x < -4.0f && f.vx < 0.0f) {
      f.vx = -f.vx;
    }
    if (randRange(0, 400) == 0) {
      f.vx = -f.vx;
    }
  }
  for (int i = 0; i < 8; ++i) {
    AqBubble& b = st.bubbles[i];
    b.y -= b.vy * dt;
    b.x += sinf(float(ms) / 300.0f + b.vy) * 0.08f;
    if (b.y < 21.0f) {
      b.y = 54.0f;
      b.x = float(randRange(0, 3) + 8);
    }
  }
}

// ============================================================================
// 3. Blocks (FUN_42008b1c .. FUN_4200925c)
// ============================================================================
static const uint8_t BLOCKS_NEXT_SHAPES[7][2] = {
  {0x0f, 0x00},
  {0x06, 0x06},
  {0x04, 0x0e},
  {0x06, 0x0c},
  {0x0c, 0x06},
  {0x08, 0x0e},
  {0x02, 0x0e}
};

static const RGB BLOCKS_PALETTE[7] = {
  {  0, 220, 230},
  {250, 214,   0},
  {170,  70, 235},
  { 60, 210,  80},
  {235,  55,  55},
  { 50, 100, 245},
  {250, 140,  25}
};

static const uint8_t BLOCKS_DIGITS[10][5] = {
  {7, 5, 5, 5, 7},
  {2, 6, 2, 2, 7},
  {7, 1, 7, 4, 7},
  {7, 1, 7, 1, 7},
  {5, 5, 7, 1, 1},
  {7, 4, 7, 1, 7},
  {7, 4, 7, 5, 7},
  {7, 1, 1, 1, 1},
  {7, 5, 7, 5, 7},
  {7, 5, 7, 1, 7}
};

static const int BLOCKS_DIGIT_Y[4] = {7, 7, 35, 35};
static const int BLOCKS_DIGIT_X[4] = {8, 24, 8, 24};

struct BlockCell {
  int8_t gx;
  int8_t gy;
  float y;
  float vy;
  uint8_t colorIdx;
  uint8_t active;
};

struct BlockSlot {
  int curDigit;
  int targetDigit;
  uint8_t state; // 0: idle, 1: flash/clear, 2: falling
  uint32_t stateMs;
  BlockCell cells[15];
  int cellCount;
  int spawnedCount;
};

struct BlocksState {
  bool inited = false;
  uint32_t lastTickMs = 0;
  uint32_t lastUpdateMs = 0;
  BlockSlot slots[4];
  uint8_t nextPiece = 0;
};

static void drawBlockBevel(uint16_t* buf, int x, int y, int sz, RGB col) {
  fillRect(buf, x, y, sz, sz, col);
  RGB hi = addRGB(col, rgb(70, 70, 70));
  RGB lo = scaleRGB(col, 0.55f);
  for (int i = 0; i < sz; ++i) {
    setPixel(buf, x + i, y, hi);
    setPixel(buf, x, y + i, hi);
  }
  for (int i = 1; i < sz; ++i) {
    setPixel(buf, x + i, y + sz - 1, lo);
    setPixel(buf, x + sz - 1, y + i, lo);
  }
}

static void blocksInit(BlocksState& st, uint32_t ms) {
  for (int i = 0; i < 4; ++i) {
    st.slots[i].curDigit = -1;
    st.slots[i].targetDigit = -1;
    st.slots[i].state = 0;
    st.slots[i].stateMs = 0;
    st.slots[i].cellCount = 0;
    st.slots[i].spawnedCount = 0;
  }
  st.nextPiece = 0;
  st.lastTickMs = ms;
  st.lastUpdateMs = ms;
  st.inited = true;
}

static void blocksSpawnDigit(BlocksState& st, int slotIdx, uint32_t startMs) {
  BlockSlot& s = st.slots[slotIdx];
  s.state = 2;
  s.curDigit = s.targetDigit;
  s.stateMs = startMs;
  s.cellCount = 0;
  s.spawnedCount = 0;
  if (s.targetDigit < 0 || s.targetDigit > 9) {
    s.state = 0;
    return;
  }
  uint32_t minSeed = startMs / 60000U;
  for (int gy = 4; gy >= 0; --gy) {
    for (int gx = 0; gx < 3; ++gx) {
      if ((BLOCKS_DIGITS[s.curDigit][gy] & (4U >> gx)) != 0) {
        BlockCell& c = s.cells[s.cellCount++];
        c.gx = int8_t(gx);
        c.gy = int8_t(gy);
        c.y = -2.0f;
        c.vy = 30.0f;
        c.active = 0;
        uint32_t h = hash3(gx + slotIdx * 31, s.curDigit + gy * 7, int(minSeed));
        c.colorIdx = uint8_t(h % 7U);
      }
    }
  }
  st.nextPiece = uint8_t(hash3(int(startMs), slotIdx, 0) % 7U);
}

static void blocksSetTarget(BlocksState& st, int slotIdx, int digit, uint32_t ms) {
  BlockSlot& s = st.slots[slotIdx];
  if ((s.curDigit != digit || s.state == 1) && (s.targetDigit != digit || s.state == 0)) {
    s.targetDigit = digit;
    if (s.curDigit < 0 || s.cellCount == 0) {
      blocksSpawnDigit(st, slotIdx, ms + uint32_t(slotIdx * 120));
    } else {
      s.state = 1;
      s.stateMs = ms;
    }
  }
}

static void blocksUpdate(BlocksState& st, float dt, uint32_t ms) {
  for (int i = 0; i < 4; ++i) {
    BlockSlot& s = st.slots[i];
    if (s.state == 1) {
      if (uint32_t(ms - s.stateMs) > 480U) {
        blocksSpawnDigit(st, i, ms);
      }
    }
    if (s.state == 2) {
      int32_t elapsed = int32_t(ms - s.stateMs);
      if (elapsed >= 0) {
        int wantSpawn = (elapsed / 70) + 1;
        while (s.spawnedCount < s.cellCount && s.spawnedCount < wantSpawn) {
          s.cells[s.spawnedCount].active = 1;
          s.spawnedCount++;
        }
        bool allSettled = (s.spawnedCount == s.cellCount);
        for (int j = 0; j < s.spawnedCount; ++j) {
          BlockCell& c = s.cells[j];
          float targetY = float(c.gy * 4 + BLOCKS_DIGIT_Y[i]);
          if (c.y < targetY) {
            c.vy += dt * 380.0f;
            float ny = c.y + c.vy * dt;
            if (ny >= targetY) {
              c.y = targetY;
            } else {
              c.y = ny;
              allSettled = false;
            }
          }
        }
        if (allSettled) {
          s.state = 0;
        }
      }
    }
  }
}

// ============================================================================
// 4. Pong (FUN_4200db90 .. FUN_4200e104)
// ============================================================================
struct PongState {
  bool inited = false;
  uint32_t lastTickMs = 0;
  uint32_t lastUpdateMs = 0;
  uint32_t serveAtMs = 0;
  float ballX = 32.0f;
  float ballY = 39.0f;
  float ballVx = 0.0f;
  float ballVy = 0.0f;
  float leftY = 39.0f;
  float rightY = 39.0f;
  int dispHour = 0;
  int dispMin = 0;
  int8_t missSide = 0; // 0: none, 1: right misses (hour changed), -1: left misses (min changed)
  bool active = false;
  uint32_t flashUntilMs = 0;
};

static void pongServe(PongState& st, int dir, uint32_t ms) {
  st.ballX = 32.0f;
  st.ballY = 39.0f;
  float ang = (float(randRange(0, 100)) / 100.0f - 0.5f) * 1.1f;
  st.ballVx = float(dir) * 34.0f * cosf(ang);
  float nudge = (randRange(0, 2) == 0) ? -6.0f : 6.0f;
  st.ballVy = sinf(ang) * 34.0f + nudge;
  st.serveAtMs = ms + 600U;
  st.active = false;
}

static void pongInit(PongState& st, const TimeInfo& t, uint32_t ms) {
  g_rngState ^= (ms + 0x517cc1b7U);
  if (g_rngState == 0) g_rngState = 0x12345678U;
  st.dispHour = t.hour;
  st.dispMin = t.minute;
  st.leftY = 39.0f;
  st.rightY = 39.0f;
  st.missSide = 0;
  st.flashUntilMs = 0;
  pongServe(st, randRange(0, 2) != 0 ? 1 : -1, ms);
  st.lastTickMs = ms;
  st.lastUpdateMs = ms;
  st.inited = true;
}

static void pongUpdatePaddle(float& paddleY, float ballY, bool shouldHit, bool ballComing, float dt) {
  float target = ballComing ? ballY : 39.0f;
  if (!shouldHit) {
    target = ballY + ((ballY <= 39.0f) ? 16.0f : -16.0f);
  }
  float diff = target - paddleY;
  float maxStep = dt * 38.0f;
  if (diff > maxStep) diff = maxStep;
  else if (diff < -maxStep) diff = -maxStep;
  paddleY += diff;
  if (paddleY < 19.5f) paddleY = 19.5f;
  if (paddleY > 57.5f) paddleY = 57.5f;
}

static void pongUpdate(PongState& st, const TimeInfo& t, float dt, uint32_t ms) {
  if (st.missSide == 0) {
    if (st.dispHour != t.hour) {
      st.missSide = 1;
    } else if (st.dispMin != t.minute) {
      st.missSide = -1;
    }
  }
  if (!st.active) {
    if (int32_t(ms - st.serveAtMs) >= 0) {
      st.active = true;
    }
  } else {
    st.ballX += dt * st.ballVx;
    float ny = st.ballY + dt * st.ballVy;
    if (ny < 16.0f) {
      st.ballY = 16.0f;
      st.ballVy = fabsf(st.ballVy);
    } else if (ny > 61.0f) {
      st.ballY = 61.0f;
      st.ballVy = -fabsf(st.ballVy);
    } else {
      st.ballY = ny;
    }
  }

  pongUpdatePaddle(st.leftY, st.ballY, st.missSide != -1, st.ballVx < 0.0f, dt);
  pongUpdatePaddle(st.rightY, st.ballY, st.missSide != 1, st.ballVx > 0.0f, dt);

  if (st.ballVx < 0.0f && st.ballX <= 4.0f && st.ballX > 1.0f) {
    float dy = st.ballY - st.leftY;
    if (fabsf(dy) <= 5.5f && st.missSide != -1) {
      st.ballVx = fabsf(st.ballVx);
      st.ballX = 4.0f;
      st.ballVy += dy * 3.0f;
    }
  }
  if (st.ballVx > 0.0f && st.ballX >= 59.0f && st.ballX < 62.0f) {
    float dy = st.ballY - st.rightY;
    if (fabsf(dy) <= 5.5f && st.missSide != 1) {
      st.ballVx = -fabsf(st.ballVx);
      st.ballX = 59.0f;
      st.ballVy += dy * 3.0f;
    }
  }

  if (st.ballVy > 40.0f) {
    st.ballVy = 40.0f;
  } else if (st.ballVy < -40.0f) {
    st.ballVy = -40.0f;
  }

  if (st.ballX < -3.0f || st.ballX > 66.0f) {
    st.dispHour = t.hour;
    st.dispMin = t.minute;
    st.missSide = 0;
    st.flashUntilMs = ms + 700U;
    pongServe(st, (st.ballX >= 0.0f) ? -1 : 1, ms);
  }
}

} // namespace

// ============================================================================
// Public face renderers
// ============================================================================

void renderAnalog(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  static int s_lastSec = -1;
  static uint32_t s_secStartMs = 0;

  fillScreen(buf, bgr(0x0a0504));
  fillCircleAA(buf, 32.0f, 32.0f, 30.5f, bgr(0x1c1210));
  fillCircleAA(buf, 32.0f, 32.0f, 29.0f, bgr(0x120b0a));

  for (int i = 0; i < 60; ++i) {
    if (i % 5 != 0) {
      float ang = (float(i) * 6.28318548f) / 60.0f;
      float px = 0.0f, py = 0.0f;
      analogPolar(ang, 27.5f, px, py);
      blendPixel(buf, int(px), int(py), bgr(0x735f5a), 0.9f);
    }
  }

  const RGB accentCol = rgb(255, 128, 52);
  const RGB minorTickCol = rgb(200, 202, 215);
  const RGB handCol = rgb(236, 238, 245);

  for (int i = 0; i < 12; ++i) {
    float ang = (float(i) * 6.28318548f) / 12.0f;
    bool major = (i % 3 == 0);
    float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
    analogPolar(ang, major ? 21.5f : 24.0f, x0, y0);
    analogPolar(ang, 28.0f, x1, y1);
    drawLineAA(buf, x0, y0, x1, y1, major ? 2.4f : 1.3f, major ? accentCol : minorTickCol);
  }

  char dayBuf[8];
  sprintf(dayBuf, "%02d", t.day);
  fillRect(buf, 40, 29, 10, 7, bgr(0x2c201e));
  drawSmallTextShadow(buf, 42, 30, dayBuf, bgr(0xf0ebeb), 1, nullptr);

  const char* wd = weekdayStr(t.wday);
  int wdW = smallTextWidth(wd, 1);
  drawSmallTextShadow(buf, 32 - wdW / 2, 41, wd, bgr(0x9b8782), 1, nullptr);

  if (s_lastSec != t.second) {
    s_lastSec = t.second;
    s_secStartMs = ms;
  }
  float subSec = fminf(float(ms - s_secStartMs) / 1000.0f, 0.999f);
  float secFrac = (float(t.second) + subSec) / 60.0f;
  float minFrac = (float(t.minute) + secFrac) / 60.0f;
  float hrFrac = (float(t.hour % 12) + minFrac) / 12.0f;

  float hx = 0.0f, hy = 0.0f;
  analogPolar(hrFrac * 6.28318548f, 14.0f, hx, hy);
  drawLineAA(buf, 32.0f, 32.0f, hx, hy, 2.6f, handCol);

  float mx = 0.0f, my = 0.0f;
  analogPolar(minFrac * 6.28318548f, 22.0f, mx, my);
  drawLineAA(buf, 32.0f, 32.0f, mx, my, 1.8f, handCol);

  float sAng = secFrac * 6.28318548f;
  float sx = 0.0f, sy = 0.0f, tx = 0.0f, ty = 0.0f;
  analogPolar(sAng, 26.0f, sx, sy);
  analogPolar(sAng + 3.14159012f, 6.0f, tx, ty);
  drawLineAA(buf, tx, ty, sx, sy, 1.0f, accentCol);

  fillCircleAA(buf, 32.0f, 32.0f, 2.0f, accentCol);
  fillCircleAA(buf, 32.0f, 32.0f, 0.8f, bgr(0x120b0a));
}

void renderAquarium(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  static AquariumState st;
  if (!st.inited) {
    aquariumInit(st, ms);
  }
  if (uint32_t(ms - st.lastTickMs) > 39U) {
    st.lastTickMs = ms;
    float dt = fminf(float(ms - st.lastUpdateMs) / 1000.0f, 0.1f);
    st.lastUpdateMs = ms;
    aquariumUpdate(st, dt, ms);
  }

  float sec = float(ms) / 1000.0f;
  Daylight dl = daylight(t.hour * 60 + t.minute);
  float dim = 1.0f - dl.night * 0.55f;

  // Water gradient + caustic shimmer (y = 0..55)
  const RGB waterTop = bgr(0xbe6e1c);
  const RGB waterBot = bgr(0x541e06);
  const RGB causticCol = bgr(0xffc878);
  for (int y = 0; y < 56; ++y) {
    float yf = float(y) / 56.0f;
    float yAtten = 1.0f - float(y) / 70.0f;
    for (int x = 0; x < 64; ++x) {
      RGB c = lerpRGB(waterTop, waterBot, yf);
      float s1 = sinf(sec * 0.6f + (float(x) + float(y) * 0.5f) * 0.35f);
      float s2 = sinf((float(x) - float(y) * 0.3f) * 0.11f - sec * 0.25f);
      float prod = s1 * s2;
      if (prod > 0.55f) {
        c = lerpRGB(c, causticCol, (prod - 0.55f) * 0.5f * yAtten);
      }
      setPixel(buf, x, y, scaleRGB(c, dim));
    }
  }

  // Water surface highlight (y = 0)
  const RGB surfCol = bgr(0xfff0c8);
  for (int x = 0; x < 64; ++x) {
    if (sinf(sec * 2.0f + float(x) * 0.6f) > 0.6f) {
      blendPixel(buf, x, 0, surfCol, dim * 0.5f);
    }
  }

  // Sand bed (y = 56..63)
  const RGB sandTop = bgr(0x80bed6);
  const RGB sandBot = bgr(0x5688a0);
  for (int y = 56; y < 64; ++y) {
    float sf = float(y - 56) * 0.125f;
    for (int x = 0; x < 64; ++x) {
      RGB c = lerpRGB(sandTop, sandBot, sf);
      if (hashFloat(x, y, 5) > 0.88f) {
        c = scaleRGB(c, 0.8f);
      }
      setPixel(buf, x, y, scaleRGB(c, dim));
    }
  }

  // Rocks
  const RGB rockCol = scaleRGB(bgr(0x7d6e6e), dim);
  for (int i = 0; i < 3; ++i) {
    fillCircleAA(buf, float(AQ_ROCKS[i][0]), float(AQ_ROCKS[i][1]), float(AQ_ROCKS[i][2]), rockCol);
  }

  // Seaweed
  const RGB weedLight = scaleRGB(bgr(0x5abe3c), dim);
  const RGB weedDark = scaleRGB(bgr(0x469628), dim);
  for (int i = 0; i < 6; ++i) {
    int wx = AQ_SEAWEED[i][0];
    int wh = AQ_SEAWEED[i][1];
    for (int j = 0; j < wh; ++j) {
      float sway = sinf(float(wx) * 0.7f + sec * 1.3f + float(j) * 0.25f);
      int dx = int(roundf((float(j) / 9.0f) * sway));
      RGB col = ((j & 3) < 2) ? weedLight : weedDark;
      setPixel(buf, wx + dx, 56 - j, col);
    }
  }

  // Air stone
  fillRect(buf, 7, 55, 4, 2, scaleRGB(bgr(0x645a5a), dim));

  // Bubbles
  const RGB bubbleCol = bgr(0xfff5dc);
  for (int i = 0; i < 8; ++i) {
    const AqBubble& b = st.bubbles[i];
    int bx = int(b.x);
    int by = int(b.y);
    blendPixel(buf, bx, by, bubbleCol, 0.75f);
    if (b.vy > 9.0f) {
      blendPixel(buf, bx + 1, by, bubbleCol, 0.4f);
    }
  }

  // Fish
  for (int i = 0; i < 5; ++i) {
    const AqFish& f = st.fish[i];
    int fy = int(f.y + sinf(f.phase + sec * 1.6f) * 1.2f);
    bool flipX = (f.vx < 0.0f);
    RGB bodyCol = scaleRGB(AQ_FISH_COLORS[f.kind], dim);
    if (f.kind == 2) {
      SpritePal pal[3] = {
        {'B', bodyCol},
        {'Y', scaleRGB(bgr(0x3cdcfa), dim)},
        {'E', rgb(10, 10, 20)}
      };
      drawSprite(buf, int(f.x), fy, AQ_FISH2_SPRITE, 4, pal, 3, flipX);
    } else {
      SpritePal pal[4] = {
        {'O', bodyCol},
        {'W', scaleRGB(rgb(255, 255, 255), dim)},
        {'T', scaleRGB(bodyCol, 0.75f)},
        {'E', rgb(10, 10, 20)}
      };
      drawSprite(buf, int(f.x), fy, AQ_FISH01_SPRITE, 5, pal, 4, flipX);
    }
  }

  // Time & Date overlay
  const RGB shadow = rgb(4, 30, 70);
  char textBuf[16];
  formatTime(textBuf, t.hour, t.minute, true);
  int tw = largeTextWidth(textBuf, 1);
  drawLargeTextShadow(buf, (64 - tw) / 2, 4, textBuf, rgb(255, 255, 255), 1, &shadow);

  sprintf(textBuf, "%s %02d.%02d", weekdayStr(t.wday), t.month, t.day);
  int dw = smallTextWidth(textBuf, 1);
  drawSmallTextShadow(buf, (64 - dw) / 2, 16, textBuf, bgr(0xffebc8), 1, &shadow);
}

void renderBlocks(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  static BlocksState st;
  if (!st.inited) {
    blocksInit(st, ms);
    blocksSetTarget(st, 0, t.hour / 10, ms);
    blocksSetTarget(st, 1, t.hour % 10, ms);
    blocksSetTarget(st, 2, t.minute / 10, ms);
    blocksSetTarget(st, 3, t.minute % 10, ms);
  }
  if (uint32_t(ms - st.lastTickMs) > 32U) {
    st.lastTickMs = ms;
    float dt = fminf(float(ms - st.lastUpdateMs) / 1000.0f, 0.1f);
    st.lastUpdateMs = ms;
    blocksSetTarget(st, 0, t.hour / 10, ms);
    blocksSetTarget(st, 1, t.hour % 10, ms);
    blocksSetTarget(st, 2, t.minute / 10, ms);
    blocksSetTarget(st, 3, t.minute % 10, ms);
    blocksUpdate(st, dt, ms);
  }

  fillScreen(buf, bgr(0x100606));
  fillRect(buf, 1, 1, 42, 62, bgr(0x604a46));
  fillRect(buf, 2, 2, 40, 60, bgr(0x180a0a));

  const RGB gridDot = bgr(0x2c1616);
  for (int y = 5; y < 65; y += 4) {
    for (int x = 5; x < 45; x += 4) {
      setPixel(buf, x, y, gridDot);
    }
  }

  for (int i = 0; i < 4; ++i) {
    const BlockSlot& s = st.slots[i];
    bool flashWhite = false;
    int count = s.cellCount;
    if (s.state == 1) {
      flashWhite = (((uint32_t(ms - s.stateMs) / 80U) & 1U) == 0U);
      count = s.cellCount;
    } else if (s.state == 2) {
      count = s.spawnedCount;
    }
    for (int j = 0; j < count; ++j) {
      const BlockCell& c = s.cells[j];
      if (s.state == 2 && c.active == 0) continue;
      RGB col = flashWhite ? rgb(255, 255, 255) : BLOCKS_PALETTE[c.colorIdx];
      drawBlockBevel(buf, c.gx * 4 + BLOCKS_DIGIT_X[i], int(c.y), 4, col);
    }
  }

  const RGB labelCol = bgr(0xbe9b96);
  const RGB valCol = bgr(0xffeeeb);

  drawSmallTextShadow(buf, 45, 2, "NEXT", labelCol, 1, nullptr);
  fillRect(buf, 44, 8, 19, 12, bgr(0x604a46));
  fillRect(buf, 45, 9, 17, 10, bgr(0x180a0a));

  uint8_t np = st.nextPiece % 7U;
  for (int col = 0; col < 4; ++col) {
    if ((BLOCKS_NEXT_SHAPES[np][0] & (8U >> col)) != 0) {
      drawBlockBevel(buf, col * 3 + 47, 11, 3, BLOCKS_PALETTE[np]);
    }
  }
  for (int col = 0; col < 4; ++col) {
    if ((BLOCKS_NEXT_SHAPES[np][1] & (8U >> col)) != 0) {
      drawBlockBevel(buf, col * 3 + 47, 14, 3, BLOCKS_PALETTE[np]);
    }
  }

  drawSmallTextShadow(buf, 45, 25, "SEC", labelCol, 1, nullptr);
  char tmp[16];
  sprintf(tmp, "%02d", t.second);
  drawLargeTextShadow(buf, 46, 31, tmp, valCol, 1, nullptr);

  const char* wd = weekdayStr(t.wday);
  int ww = smallTextWidth(wd, 1);
  drawSmallTextShadow(buf, 53 - ww / 2, 46, wd, labelCol, 1, nullptr);

  sprintf(tmp, "%02d.%02d", t.month, t.day);
  int dw = smallTextWidth(tmp, 1);
  drawSmallTextShadow(buf, 53 - dw / 2, 54, tmp, valCol, 1, nullptr);
}

void renderPong(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  static PongState st;
  if (!st.inited) {
    pongInit(st, t, ms);
  }
  if (uint32_t(ms - st.lastTickMs) > 19U) {
    st.lastTickMs = ms;
    float dt = fminf(float(ms - st.lastUpdateMs) / 1000.0f, 0.05f);
    st.lastUpdateMs = ms;
    pongUpdate(st, t, dt, ms);
  }

  fillScreen(buf, bgr(0x040602));

  const RGB fgCol = rgb(225, 255, 235);
  const RGB lineCol = rgb(60, 90, 75);
  RGB scoreCol = fgCol;
  if (int32_t(st.flashUntilMs - ms) > 0 && (((ms / 120U) & 1U) == 0U)) {
    scoreCol = bgr(0x78e6ff);
  }

  char tmp[8];
  sprintf(tmp, "%02d", st.dispHour);
  int hw = largeTextWidth(tmp, 1);
  drawLargeTextShadow(buf, 29 - hw, 2, tmp, scoreCol, 1, nullptr);

  sprintf(tmp, "%02d", st.dispMin > 0 ? st.dispMin : 0);
  drawLargeTextShadow(buf, 35, 2, tmp, scoreCol, 1, nullptr);

  fillRect(buf, 0, 14, 64, 1, lineCol);
  for (int y = 16; y < 64; y += 4) {
    fillRect(buf, 31, y, 2, 2, lineCol);
  }

  fillRect(buf, 2, int(st.leftY - 4.5f), 2, 9, fgCol);
  fillRect(buf, 61, int(st.rightY - 4.5f), 2, 9, fgCol);

  if (st.active || (((ms / 150U) & 1U) != 0U)) {
    fillRect(buf, int(st.ballX), int(st.ballY), 2, 2, fgCol);
  }
}

} // namespace ogfx
