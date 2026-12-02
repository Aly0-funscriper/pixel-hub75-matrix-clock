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
  static uint32_t s_seenB = 0;
  static uint8_t s_theme = 0;      // 0=Classic Black/Orange, 1=Deep Navy/Gold, 2=Emerald/Silver
  static uint32_t s_sweepMs = 0;
  static bool s_sweeping = false;

  if (consumeFaceAction(s_seenB, 9)) {
    s_theme = uint8_t((s_theme + 1) % 3);
    s_sweepMs = ms;
    s_sweeping = true;
  }

  // Luxury watch dial palettes
  struct WatchPal { RGB bg, bezel, face, accent, minor, hand, subDial, lume; };
  static const WatchPal PALS[3] = {
    { {4,5,10},   {34,26,28},  {12,13,18}, {255,128,52},  {195,198,214}, {238,240,248}, {22,24,32},  {135,255,196} },
    { {3,6,14},   {28,44,72},  {10,20,42}, {248,196,74},  {172,196,228}, {244,242,232}, {16,32,62},  {140,235,255} },
    { {3,10,8},   {24,52,44},  {8,28,24},  {96,245,186},  {180,218,204}, {240,248,245}, {14,42,34},  {225,255,170} },
  };
  const WatchPal& P = PALS[s_theme];

  fillScreen(buf, P.bg);
  // Metallic outer case + subtle upper-left specular highlight
  fillCircleAA(buf, 32.0f, 32.0f, 31.0f, P.bezel);
  for (int i = 0; i < 24; ++i) {
    float a = -2.35f + float(i) * 0.085f;
    float px = 32.0f + cosf(a) * 30.2f, py = 32.0f + sinf(a) * 30.2f;
    blendPixel(buf, int(px), int(py), rgb(225, 232, 245), 0.35f * sinf(float(i) / 23.0f * 3.14159f));
  }
  fillCircleAA(buf, 32.0f, 32.0f, 29.0f, P.face);
  // Subtle recessed inner chapter ring
  fillCircleAA(buf, 32.0f, 32.0f, 22.8f, scaleRGB(P.face, 1.15f));
  fillCircleAA(buf, 32.0f, 32.0f, 22.0f, P.face);

  // Minute ticks
  for (int i = 0; i < 60; ++i) {
    if (i % 5 != 0) {
      float ang = (float(i) * 6.28318548f) / 60.0f;
      float px = 0.0f, py = 0.0f;
      analogPolar(ang, 27.5f, px, py);
      blendPixel(buf, int(px), int(py), scaleRGB(P.minor, 0.55f), 0.85f);
    }
  }

  // Hour markers with luminous Super-LumiNova dot tips at 12/3/6/9
  for (int i = 0; i < 12; ++i) {
    float ang = (float(i) * 6.28318548f) / 12.0f;
    bool major = (i % 3 == 0);
    float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
    analogPolar(ang, major ? 21.8f : 24.2f, x0, y0);
    analogPolar(ang, 28.0f, x1, y1);
    drawLineAA(buf, x0, y0, x1, y1, major ? 2.3f : 1.2f, major ? P.accent : P.minor);
    if (major) {
      float lx = 0.0f, ly = 0.0f;
      analogPolar(ang, 20.0f, lx, ly);
      blendPixel(buf, int(lx), int(ly), P.lume, 0.85f);
    }
  }

  // 6 o'clock recessed mechanical sub-dial (24h / sweeping gear accent)
  fillCircleAA(buf, 32.0f, 44.0f, 6.2f, P.subDial);
  for (int k = 0; k < 4; ++k) {
    float a = float(k) * 1.570796f;
    setPixel(buf, int(32.0f + cosf(a) * 5.0f), int(44.0f + sinf(a) * 5.0f), scaleRGB(P.minor, 0.55f));
  }
  float subAng = (float(ms % 4000U) / 4000.0f) * 6.28318548f;
  drawLineAA(buf, 32.0f, 44.0f, 32.0f + sinf(subAng) * 4.2f, 44.0f - cosf(subAng) * 4.2f, 0.9f, P.lume);
  setPixel(buf, 32, 44, P.accent);

  // Framed Date Window at 3 o'clock
  char dayBuf[8];
  sprintf(dayBuf, "%02d", t.day);
  fillRect(buf, 39, 28, 12, 9, scaleRGB(P.minor, 0.45f));
  fillRect(buf, 40, 29, 10, 7, P.subDial);
  drawSmallTextShadow(buf, 42, 30, dayBuf, rgb(245, 245, 250), 1, nullptr);

  // Weekday cleanly at 12 o'clock sub-zone
  const char* wd = weekdayStr(t.wday);
  int wdW = smallTextWidth(wd, 1);
  drawSmallTextShadow(buf, 32 - wdW / 2, 16, wd, scaleRGB(P.minor, 0.82f), 1, nullptr);

  if (s_lastSec != t.second) {
    s_lastSec = t.second;
    s_secStartMs = ms;
  }
  float subSec = fminf(float(ms - s_secStartMs) / 1000.0f, 0.999f);
  float secFrac = (float(t.second) + subSec) / 60.0f;
  float minFrac = (float(t.minute) + secFrac) / 60.0f;
  float hrFrac = (float(t.hour % 12) + minFrac) / 12.0f;

  // B-key Flyback chronograph sweep flourish (800ms smooth 360° spin)
  float sweepAdd = 0.0f;
  if (s_sweeping) {
    float p = float(ms - s_sweepMs) / 750.0f;
    if (p >= 1.0f) { s_sweeping = false; }
    else {
      float ease = 1.0f - (1.0f - p) * (1.0f - p);
      sweepAdd = ease * 6.28318548f;
    }
  }

  // Drop shadows + Hour & Minute hands with luminous center stripe
  float hx = 0.0f, hy = 0.0f;
  analogPolar(hrFrac * 6.28318548f, 14.2f, hx, hy);
  drawLineAA(buf, 33.0f, 33.0f, hx + 1.0f, hy + 1.0f, 2.6f, rgb(4, 5, 10));
  drawLineAA(buf, 32.0f, 32.0f, hx, hy, 2.5f, P.hand);
  float hlx = 0.0f, hly = 0.0f;
  analogPolar(hrFrac * 6.28318548f, 11.5f, hlx, hly);
  drawLineAA(buf, 32.0f, 32.0f, hlx, hly, 0.8f, P.lume);

  float mx = 0.0f, my = 0.0f;
  analogPolar(minFrac * 6.28318548f, 22.0f, mx, my);
  drawLineAA(buf, 33.0f, 33.0f, mx + 1.0f, my + 1.0f, 1.9f, rgb(4, 5, 10));
  drawLineAA(buf, 32.0f, 32.0f, mx, my, 1.8f, P.hand);

  float sAng = secFrac * 6.28318548f + sweepAdd;
  float sx = 0.0f, sy = 0.0f, tx = 0.0f, ty = 0.0f;
  analogPolar(sAng, 26.2f, sx, sy);
  analogPolar(sAng + 3.14159012f, 6.5f, tx, ty);
  drawLineAA(buf, tx, ty, sx, sy, 1.0f, P.accent);

  fillCircleAA(buf, 32.0f, 32.0f, 2.1f, P.accent);
  fillCircleAA(buf, 32.0f, 32.0f, 0.8f, P.face);
}

void renderAquarium(uint16_t* buf, const TimeInfo& t, uint32_t ms) {
  static AquariumState st;
  static uint32_t s_seenB = 0;
  struct FoodFlake { float x, y, vy; bool active; };
  static FoodFlake s_food[8];
  static float s_crabX = 28.0f;
  static float s_crabDir = 1.0f;

  if (!st.inited) {
    aquariumInit(st, ms);
    for (int i = 0; i < 8; ++i) s_food[i].active = false;
  }

  // B-key interaction: sprinkle golden fish food flakes & release extra bubble burst!
  if (consumeFaceAction(s_seenB, 5)) {
    for (int i = 0; i < 8; ++i) {
      s_food[i] = {float(10 + i * 6 + randRange(-2, 3)), float(2 + randRange(0, 5)), 5.5f + float(randRange(0, 25)) * 0.1f, true};
    }
    for (int i = 0; i < 8; ++i) {
      st.bubbles[i].y = float(52 - i * 3);
      st.bubbles[i].x = float(8 + randRange(-2, 4));
      st.bubbles[i].vy = 11.0f + float(randRange(0, 5));
    }
  }

  if (uint32_t(ms - st.lastTickMs) > 39U) {
    st.lastTickMs = ms;
    float dt = fminf(float(ms - st.lastUpdateMs) / 1000.0f, 0.1f);
    st.lastUpdateMs = ms;
    aquariumUpdate(st, dt, ms);

    // Update scuttling sand crab
    s_crabX += s_crabDir * 4.8f * dt;
    if (s_crabX > 52.0f) { s_crabX = 52.0f; s_crabDir = -1.0f; }
    if (s_crabX < 14.0f) { s_crabX = 14.0f; s_crabDir = 1.0f; }

    // Update falling fish food & steer hungry fish toward nearest flake!
    for (int i = 0; i < 8; ++i) {
      if (!s_food[i].active) continue;
      s_food[i].y += s_food[i].vy * dt;
      s_food[i].x += sinf(float(ms) * 0.004f + float(i)) * 2.5f * dt;
      if (s_food[i].y > 55.0f) s_food[i].active = false;
    }
    for (int fi = 0; fi < 5; ++fi) {
      AqFish& f = st.fish[fi];
      int best = -1;
      float bestD = 999.0f;
      for (int k = 0; k < 8; ++k) {
        if (!s_food[k].active) continue;
        float d = fabsf(s_food[k].x - f.x) + fabsf(s_food[k].y - f.y);
        if (d < bestD) { bestD = d; best = k; }
      }
      if (best >= 0) {
        float dx = s_food[best].x - f.x;
        float dy = s_food[best].y - f.y;
        f.vx = (dx >= 0.0f ? 1.0f : -1.0f) * fminf(18.0f, 10.0f + fabsf(dx) * 0.4f);
        f.y += (dy > 0.0f ? 1.0f : -1.0f) * fminf(fabsf(dy), 12.0f * dt);
        if (fabsf(dx) < 3.5f && fabsf(dy) < 3.5f) s_food[best].active = false;
      }
    }
  }

  float sec = float(ms) / 1000.0f;
  Daylight dl = daylight(t.hour * 60 + t.minute);
  float dim = 1.0f - dl.night * 0.55f;

  // Water gradient + caustic shimmer + sunlit god-rays (y = 0..55)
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
      // Gentle diagonal sunlit god-ray shafts
      float ray = sinf((float(x) - float(y) * 0.32f) * 0.22f + sec * 0.45f);
      if (ray > 0.72f) {
        c = lerpRGB(c, rgb(185, 245, 255), (ray - 0.72f) * 0.48f * yAtten);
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
      if (hashFloat(x, y, 5) > 0.88f) c = scaleRGB(c, 0.8f);
      setPixel(buf, x, y, scaleRGB(c, dim));
    }
  }

  // Rocks + colorful branching coral & sea anemone!
  const RGB rockCol = scaleRGB(bgr(0x7d6e6e), dim);
  for (int i = 0; i < 3; ++i) {
    fillCircleAA(buf, float(AQ_ROCKS[i][0]), float(AQ_ROCKS[i][1]), float(AQ_ROCKS[i][2]), rockCol);
  }
  RGB coralPink = scaleRGB(rgb(255, 96, 136), dim);
  RGB coralGold = scaleRGB(rgb(255, 178, 56), dim);
  // Left coral branch
  drawLineAA(buf, 17.0f, 55.0f, 15.0f, 49.0f, 1.1f, coralPink);
  drawLineAA(buf, 17.0f, 54.0f, 20.0f, 50.0f, 1.0f, coralPink);
  setPixel(buf, 15, 48, scaleRGB(rgb(255, 185, 208), dim));
  setPixel(buf, 20, 49, scaleRGB(rgb(255, 185, 208), dim));
  // Right amber coral
  drawLineAA(buf, 48.0f, 55.0f, 46.0f, 49.0f, 1.1f, coralGold);
  drawLineAA(buf, 49.0f, 54.0f, 52.0f, 50.0f, 1.0f, coralGold);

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

  // Cute scuttling red pixel hermit crab on sand bed
  int cx = int(s_crabX);
  bool legStep = ((ms / 220U) & 1U) != 0U;
  RGB crabCol = scaleRGB(rgb(235, 72, 48), dim);
  fillRect(buf, cx, 57, 3, 2, crabCol);
  setPixel(buf, cx, 56, scaleRGB(rgb(255, 220, 180), dim));
  setPixel(buf, cx + 2, 56, scaleRGB(rgb(255, 220, 180), dim));
  setPixel(buf, cx - 1, 58 + (legStep ? 1 : 0), crabCol);
  setPixel(buf, cx + 3, 58 + (legStep ? 0 : 1), crabCol);

  // Air stone
  fillRect(buf, 7, 55, 4, 2, scaleRGB(bgr(0x645a5a), dim));

  // Golden falling fish food flakes (from B key!)
  for (int i = 0; i < 8; ++i) {
    if (!s_food[i].active) continue;
    setPixel(buf, int(s_food[i].x), int(s_food[i].y), rgb(255, 212, 72));
    blendPixel(buf, int(s_food[i].x) + 1, int(s_food[i].y), rgb(255, 165, 42), 0.7f);
  }

  // Bubbles
  const RGB bubbleCol = bgr(0xfff5dc);
  for (int i = 0; i < 8; ++i) {
    const AqBubble& b = st.bubbles[i];
    int bx = int(b.x);
    int by = int(b.y);
    blendPixel(buf, bx, by, bubbleCol, 0.75f);
    if (b.vy > 9.0f) blendPixel(buf, bx + 1, by, bubbleCol, 0.4f);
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
  static uint32_t s_seenB = 0;
  struct Confetti { float x, y, vx, vy, life; uint8_t col; };
  static Confetti s_sparks[16];
  static uint32_t s_clearFlashUntil = 0;
  static uint32_t s_lastSparkMs = 0;

  if (!st.inited) {
    blocksInit(st, ms);
    blocksSetTarget(st, 0, t.hour / 10, ms);
    blocksSetTarget(st, 1, t.hour % 10, ms);
    blocksSetTarget(st, 2, t.minute / 10, ms);
    blocksSetTarget(st, 3, t.minute % 10, ms);
    for (int i = 0; i < 16; ++i) s_sparks[i].life = 0.0f;
    s_lastSparkMs = ms;
  }

  // B-key interaction: instant TETRIS 4-slot line clear & cascade rebuild + rainbow confetti!
  if (consumeFaceAction(s_seenB, 2)) {
    s_clearFlashUntil = ms + 420U;
    for (int i = 0; i < 4; ++i) {
      st.slots[i].state = 1;
      st.slots[i].stateMs = ms;
    }
    for (int i = 0; i < 16; ++i) {
      float ang = float(i) * 0.3927f;
      s_sparks[i] = {22.0f + float(randRange(-8, 9)), 32.0f + float(randRange(-12, 13)),
                     cosf(ang) * (16.0f + float(randRange(0, 14))), sinf(ang) * (16.0f + float(randRange(0, 14))) - 12.0f,
                     0.85f + float(randRange(0, 40)) * 0.01f, uint8_t(i % 7)};
    }
  }

  float sparkDt = fminf(float(ms - s_lastSparkMs) / 1000.0f, 0.06f);
  s_lastSparkMs = ms;
  for (int i = 0; i < 16; ++i) {
    if (s_sparks[i].life <= 0.0f) continue;
    s_sparks[i].vy += 45.0f * sparkDt;
    s_sparks[i].x += s_sparks[i].vx * sparkDt;
    s_sparks[i].y += s_sparks[i].vy * sparkDt;
    s_sparks[i].life -= sparkDt;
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
  bool clearing = int32_t(s_clearFlashUntil - ms) > 0;
  RGB borderCol = clearing ? rgb(255, 224, 96) : bgr(0x604a46);
  fillRect(buf, 1, 1, 42, 62, borderCol);
  fillRect(buf, 2, 2, 40, 60, bgr(0x180a0a));

  const RGB gridDot = bgr(0x2c1616);
  for (int y = 5; y < 65; y += 4) {
    for (int x = 5; x < 45; x += 4) setPixel(buf, x, y, gridDot);
  }

  // Subtle horizontal divider & pulsing indicator between hours and minutes
  bool pulse = ((ms / 500U) & 1U) == 0U;
  for (int x = 3; x < 41; x += 4) {
    blendPixel(buf, x, 31, pulse ? rgb(120, 210, 255) : rgb(65, 90, 120), 0.55f);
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
      // Subtle vertical drop ghost trail while falling
      if (s.state == 2 && c.y < float(c.gy * 4 + BLOCKS_DIGIT_Y[i]) - 2.0f) {
        blendPixel(buf, c.gx * 4 + BLOCKS_DIGIT_X[i] + 1, int(c.y) - 2, BLOCKS_PALETTE[c.colorIdx], 0.35f);
        blendPixel(buf, c.gx * 4 + BLOCKS_DIGIT_X[i] + 2, int(c.y) - 2, BLOCKS_PALETTE[c.colorIdx], 0.35f);
      }
      RGB col = flashWhite ? rgb(255, 255, 255) : BLOCKS_PALETTE[c.colorIdx];
      drawBlockBevel(buf, c.gx * 4 + BLOCKS_DIGIT_X[i], int(c.y), 4, col);
    }
  }

  // Confetti spark particles
  for (int i = 0; i < 16; ++i) {
    if (s_sparks[i].life <= 0.0f) continue;
    blendPixel(buf, int(s_sparks[i].x), int(s_sparks[i].y), BLOCKS_PALETTE[s_sparks[i].col], fminf(1.0f, s_sparks[i].life * 1.4f));
  }

  const RGB labelCol = bgr(0xbe9b96);
  const RGB valCol = bgr(0xffeeeb);

  drawSmallTextShadow(buf, 45, 2, "NEXT", labelCol, 1, nullptr);
  fillRect(buf, 44, 8, 19, 12, borderCol);
  fillRect(buf, 45, 9, 17, 10, bgr(0x180a0a));

  uint8_t np = st.nextPiece % 7U;
  for (int col = 0; col < 4; ++col) {
    if ((BLOCKS_NEXT_SHAPES[np][0] & (8U >> col)) != 0) drawBlockBevel(buf, col * 3 + 47, 11, 3, BLOCKS_PALETTE[np]);
  }
  for (int col = 0; col < 4; ++col) {
    if ((BLOCKS_NEXT_SHAPES[np][1] & (8U >> col)) != 0) drawBlockBevel(buf, col * 3 + 47, 14, 3, BLOCKS_PALETTE[np]);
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
  static uint32_t s_seenB = 0;
  static uint32_t s_turboUntil = 0;
  static float s_trailX[6], s_trailY[6];
  static bool s_trailInit = false;
  struct PongSpark { float x, y, vx, vy, life; };
  static PongSpark s_sparks[8];
  static float s_prevVx = 0.0f;

  if (!st.inited) {
    pongInit(st, t, ms);
    for (int i = 0; i < 8; ++i) s_sparks[i].life = 0.0f;
  }
  if (!s_trailInit) {
    for (int i = 0; i < 6; ++i) { s_trailX[i] = st.ballX; s_trailY[i] = st.ballY; }
    s_trailInit = true;
    s_prevVx = st.ballVx;
  }

  // B-key interaction: 5-second Turbo Fireball Smash Rally!
  if (consumeFaceAction(s_seenB, 3)) {
    s_turboUntil = ms + 5000U;
    st.flashUntilMs = ms + 400U;
    st.active = true;
  }
  bool turbo = int32_t(s_turboUntil - ms) > 0;

  if (uint32_t(ms - st.lastTickMs) > 19U) {
    st.lastTickMs = ms;
    float dt = fminf(float(ms - st.lastUpdateMs) / 1000.0f, 0.05f);
    st.lastUpdateMs = ms;
    float simDt = turbo ? (dt * 1.72f) : dt;
    pongUpdate(st, t, simDt, ms);

    // Shift motion trail
    for (int i = 5; i > 0; --i) { s_trailX[i] = s_trailX[i - 1]; s_trailY[i] = s_trailY[i - 1]; }
    s_trailX[0] = st.ballX; s_trailY[0] = st.ballY;

    // Spawn impact sparks when ball bounces off a paddle!
    if ((s_prevVx < 0.0f && st.ballVx > 0.0f) || (s_prevVx > 0.0f && st.ballVx < 0.0f)) {
      float dir = st.ballVx > 0.0f ? 1.0f : -1.0f;
      for (int i = 0; i < 8; ++i) {
        s_sparks[i] = {st.ballX, st.ballY, dir * (12.0f + float(randRange(0, 18))),
                       float(randRange(-18, 19)), 0.35f + float(randRange(0, 20)) * 0.01f};
      }
    }
    s_prevVx = st.ballVx;

    for (int i = 0; i < 8; ++i) {
      if (s_sparks[i].life <= 0.0f) continue;
      s_sparks[i].x += s_sparks[i].vx * dt;
      s_sparks[i].y += s_sparks[i].vy * dt;
      s_sparks[i].life -= dt;
    }
  }

  // Subtle retro CRT scanline background
  for (int y = 0; y < 64; ++y) {
    RGB bgc = ((y & 1) == 0) ? rgb(4, 9, 7) : rgb(2, 5, 4);
    if (turbo) bgc = ((y & 1) == 0) ? rgb(14, 6, 4) : rgb(8, 3, 2);
    uint16_t c565 = to565(bgc);
    for (int x = 0; x < 64; ++x) buf[y * 64 + x] = c565;
  }

  const RGB fgCol = turbo ? rgb(255, 224, 128) : rgb(225, 255, 235);
  const RGB lineCol = turbo ? rgb(125, 62, 34) : rgb(60, 90, 75);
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
  for (int y = 16; y < 64; y += 4) fillRect(buf, 31, y, 2, 2, lineCol);

  // Glowing paddles with bright center edge
  RGB padCol = turbo ? rgb(255, 132, 46) : rgb(120, 245, 195);
  fillRect(buf, 2, int(st.leftY - 4.5f), 2, 9, padCol);
  fillRect(buf, 3, int(st.leftY - 2.5f), 1, 5, rgb(255, 255, 255));
  fillRect(buf, 61, int(st.rightY - 4.5f), 2, 9, padCol);
  fillRect(buf, 61, int(st.rightY - 2.5f), 1, 5, rgb(255, 255, 255));

  // Glowing comet ball trail
  if (st.active) {
    for (int i = 5; i >= 1; --i) {
      float a = (1.0f - float(i) / 6.0f) * (turbo ? 0.80f : 0.45f);
      RGB tc = turbo ? lerpRGB(rgb(255, 220, 70), rgb(255, 48, 12), float(i) / 5.0f) : rgb(95, 235, 195);
      blendPixel(buf, int(s_trailX[i]), int(s_trailY[i]), tc, a);
      blendPixel(buf, int(s_trailX[i]) + 1, int(s_trailY[i]) + 1, tc, a * 0.7f);
    }
  }

  // Paddle bounce sparks
  for (int i = 0; i < 8; ++i) {
    if (s_sparks[i].life <= 0.0f) continue;
    RGB sc = turbo ? rgb(255, 180, 50) : rgb(155, 255, 220);
    blendPixel(buf, int(s_sparks[i].x), int(s_sparks[i].y), sc, fminf(1.0f, s_sparks[i].life * 2.6f));
  }

  if (st.active || (((ms / 150U) & 1U) != 0U)) {
    RGB ballCol = turbo ? rgb(255, 244, 142) : fgCol;
    fillRect(buf, int(st.ballX), int(st.ballY), 2, 2, ballCol);
  }
}

} // namespace ogfx
