#pragma once
#include "ui.h"
constexpr unsigned FACE_COUNT=19;
const char* faceName(unsigned id);
const char* faceKey(unsigned id);
void renderFace(GFXcanvas16&,unsigned,const tm&,bool,uint32_t);
