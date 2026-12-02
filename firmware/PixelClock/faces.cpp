#include "faces.h"
#include "original_gfx.h"

namespace ogfx {
FaceActionBus g_faceAction;
}

namespace {
const char* const KEYS[] = {
  "Sakura", "Quest", "Blocks", "Pong", "Snake",
  "Aquarium", "City", "Moon", "Shooter", "Analog", "Paddy", "Rain",
  "Cat", "Rooftop", "Gulls", "Station", "Windows", "Arch", "Pole",
  "NightRain", "Puddle", "Pool", "Aurora", "CyberAlley", "SakuraTorii",
  "SunsetTrain", "CloudSea", "MoonWave"
};
const char* const NAMES[] = {
  "樱花", "冒险", "方块", "乒乓", "贪吃蛇",
  "水族馆", "城市", "月夜", "飞船", "指针", "稻田", "雨巷",
  "猫咪", "屋顶", "海鸥", "车站", "窗景", "拱门", "电线杆",
  "夜雨", "水滩", "泳池", "极光", "霓虹巷", "樱鸟居",
  "电车", "云海", "月浪"
};
} // namespace

const char* faceName(unsigned id) { return NAMES[id < FACE_COUNT ? id : 0]; }
const char* faceKey(unsigned id) { return KEYS[id < FACE_COUNT ? id : 0]; }

void renderFace(GFXcanvas16& c, unsigned id, const tm& t, bool valid, uint32_t ms) {
  uint16_t* buf = c.getBuffer();
  ogfx::TimeInfo ti = ogfx::makeTime(t, valid);
  switch (id) {
    case 0:  ogfx::renderSakura(buf, ti, ms); break;
    case 1:  ogfx::renderQuest(buf, ti, ms); break;
    case 2:  ogfx::renderBlocks(buf, ti, ms); break;
    case 3:  ogfx::renderPong(buf, ti, ms); break;
    case 4:  ogfx::renderSnake(buf, ti, ms); break;
    case 5:  ogfx::renderAquarium(buf, ti, ms); break;
    case 6:  ogfx::renderCity(buf, ti, ms); break;
    case 7:  ogfx::renderMoon(buf, ti, ms); break;
    case 8:  ogfx::renderShooter(buf, ti, ms); break;
    case 9:  ogfx::renderAnalog(buf, ti, ms); break;
    case 10: ogfx::renderPaddy(buf, ti, ms); break;
    case 11: ogfx::renderRain(buf, ti, ms); break;
    case 12: ogfx::renderCat(buf, ti, ms); break;
    case 13: ogfx::renderRooftop(buf, ti, ms); break;
    case 14: ogfx::renderGulls(buf, ti, ms); break;
    case 15: ogfx::renderStation(buf, ti, ms); break;
    case 16: ogfx::renderWindows(buf, ti, ms); break;
    case 17: ogfx::renderArch(buf, ti, ms); break;
    case 18: ogfx::renderPole(buf, ti, ms); break;
    case 19: ogfx::renderNightRain(buf, ti, ms); break;
    case 20: ogfx::renderPuddle(buf, ti, ms); break;
    case 21: ogfx::renderPool(buf, ti, ms); break;
    case 22: ogfx::renderAurora(buf, ti, ms); break;
    case 23: ogfx::renderCyberAlley(buf, ti, ms); break;
    case 24: ogfx::renderSakuraTorii(buf, ti, ms); break;
    case 25: ogfx::renderSunsetTrain(buf, ti, ms); break;
    case 26: ogfx::renderCloudSea(buf, ti, ms); break;
    case 27: ogfx::renderMoonWave(buf, ti, ms); break;
    default: ogfx::renderSakura(buf, ti, ms); break;
  }
}
