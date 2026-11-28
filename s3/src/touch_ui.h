#pragma once

#include <Adafruit_GFX.h>

namespace touchui {
constexpr int width = 160, height = 80;
constexpr int headerRows = 20, linkTop = 22, linkRows = 36, footerTop = 63;
constexpr int bootMotionTop = 42, bootMotionRows = 24;
constexpr unsigned bootFrames = 13;
constexpr unsigned powerFrames = 12;

void boot(Adafruit_GFX &view);
void bootMotion(Adafruit_GFX &view, unsigned frame);
void status(Adafruit_GFX &view, int percent, bool connected, bool ready);
void battery(Adafruit_GFX &view, int percent);
void link(Adafruit_GFX &view, bool connected);
void pad(Adafruit_GFX &view, bool ready);
void power(Adafruit_GFX &view, int percent, unsigned frame);
void powerMeter(Adafruit_GFX &view, int percent, unsigned frame);
void menu(Adafruit_GFX &view, const char* const* labels, unsigned count, unsigned index);
void edit(Adafruit_GFX &view, const char* label, const char* value);
void pair(Adafruit_GFX &view, const char* label, const char* detail, const char* note,
          bool connected, bool waiting);
void clearBonds(Adafruit_GFX &view, const char* result);
}
