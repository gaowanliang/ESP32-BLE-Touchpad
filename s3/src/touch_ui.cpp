#include "touch_ui.h"
#include "touch_portrait.h"

#include <Fonts/FreeSansBold9pt7b.h>
#include <cstdio>
#include <cstring>

namespace touchui {
namespace {
constexpr uint16_t rgb(unsigned hex) {
    return ((hex >> 8) & 0xf800) | ((hex >> 5) & 0x07e0) | ((hex >> 3) & 0x001f);
}

constexpr uint16_t background = rgb(0x101429), panel = rgb(0x1D2440);
constexpr uint16_t border = rgb(0x3F4970), focus = rgb(0x343766);
constexpr uint16_t text = rgb(0xF5F3FF), muted = rgb(0xB5BCE0);
constexpr uint16_t lilac = rgb(0xC2ADFF), mint = rgb(0x79F0CB), amber = rgb(0xFFD092);
constexpr uint16_t portraitBackground = rgb(0x253455), lightBlue = rgb(0x9FCCFF);
constexpr int bootSpriteX = 4, bootSpriteY = 8;

template <unsigned Rows, unsigned Stride>
void portrait(Adafruit_GFX &view, int x, int y, const char (&pixels)[Rows][Stride],
              unsigned first = 0, unsigned last = Rows) {
    for (unsigned row = first; row < last; ++row) {
        for (unsigned col = 0; col < Stride - 1; ++col) {
            const char pixel = pixels[row][col];
            if (pixel != '.') view.drawPixel(x + col, y + row, reference::colors[pixel - 'A']);
        }
    }
}

void sparkle(Adafruit_GFX &view, int x, int y, unsigned size, uint16_t color) {
    const int radius = size + 1;
    view.drawFastVLine(x, y - radius, 2 * radius + 1, color);
    view.drawFastHLine(x - size, y, 2 * size + 1, color);
    view.drawPixel(x, y, text);
}

void small(Adafruit_GFX &view, int x, int y, const char* label, uint16_t color) {
    view.setFont(nullptr);
    view.setTextSize(1);
    view.setCursor(x, y);
    view.setTextColor(color);
    view.print(label);
}

void right(Adafruit_GFX &view, int edge, int y, const char* label, uint16_t color) {
    small(view, edge - int(std::strlen(label)) * 6, y, label, color);
}

void heading(Adafruit_GFX &view, int x, int centerY, int space,
             const char* label, bool centered = false) {
    view.setFont(&FreeSansBold9pt7b);
    view.setTextSize(1);
    view.setTextColor(text);
    int16_t left, top;
    uint16_t w, h;
    view.getTextBounds(label, 0, 24, &left, &top, &w, &h);
    if (w > space) {
        const int offset = centered ? (space - int(std::strlen(label)) * 6) / 2 : 0;
        small(view, x + offset, centerY - 3, label, text);
        return;
    }
    view.setCursor(x - left + (centered ? (space - w) / 2 : 0), centerY + 24 - top - h / 2);
    view.print(label);
}

void clear(Adafruit_GFX &view) {
    view.setTextWrap(false);
    view.fillScreen(background);
}

void header(Adafruit_GFX &view, const char* title, uint16_t accent = muted) {
    small(view, 8, 7, title, accent);
    view.drawFastHLine(7, 18, 146, border);
}

void footer(Adafruit_GFX &view, const char* left, const char* rightLabel) {
    if (left) small(view, 8, 69, left, muted);
    if (rightLabel) right(view, 153, 69, rightLabel, muted);
}

void card(Adafruit_GFX &view) {
    view.fillRoundRect(6, 23, 148, 33, 7, panel);
    view.drawRoundRect(6, 23, 148, 33, 7, border);
}

void avatar(Adafruit_GFX &view, bool awake) {
    view.fillRoundRect(10, 24, 31, 31, 5, portraitBackground);
    portrait(view, 11, 25, awake ? reference::statusPortrait : reference::waitingPortrait);
}

void chevron(Adafruit_GFX &view, int x, int y, int direction, uint16_t color) {
    view.drawLine(x - direction, y - 3, x + 2 * direction, y, color);
    view.drawLine(x + 2 * direction, y, x - direction, y + 3, color);
}

void settingsIcon(Adafruit_GFX &view, int x, int y) {
    view.drawCircle(x, y, 3, lilac);
    view.drawFastHLine(x - 4, y, 2, lilac);
    view.drawFastHLine(x + 3, y, 2, lilac);
    view.drawPixel(x, y - 4, lilac);
    view.drawPixel(x, y + 4, lilac);
    view.drawPixel(x, y, lilac);
}

void bluetooth(Adafruit_GFX &view, int x, int y, uint16_t color) {
    view.drawFastVLine(x, y - 7, 15, color);
    view.drawLine(x, y - 7, x + 4, y - 3, color);
    view.drawLine(x + 4, y - 3, x - 4, y + 4, color);
    view.drawLine(x - 4, y - 4, x + 4, y + 3, color);
    view.drawLine(x + 4, y + 3, x, y + 7, color);
}

}

void boot(Adafruit_GFX &view) {
    clear(view);
    view.fillRoundRect(3, 7, 66, 66, 7, portraitBackground);
    view.drawRoundRect(3, 7, 66, 66, 7, border);
    portrait(view, bootSpriteX, bootSpriteY, reference::bootPortrait);
    small(view, 73, 23, "S3", lightBlue);
    heading(view, 73, 44, 85, "Touchpad");
}

void bootMotion(Adafruit_GFX &view, unsigned frame) {
    constexpr unsigned eyeRows = sizeof(reference::blinkOverlay) / sizeof(reference::blinkOverlay[0]);
    if (frame == 5) {
        portrait(view, bootSpriteX, bootSpriteY + reference::blinkTop, reference::blinkOverlay);
    } else if (frame == 7) {
        portrait(view, bootSpriteX, bootSpriteY, reference::bootPortrait,
                 reference::blinkTop, reference::blinkTop + eyeRows);
    }
    view.fillRect(73, 54, 20, 12, background);
    const unsigned phase = frame % 6;
    const unsigned size = phase <= 3 ? phase : 6 - phase;
    sparkle(view, 78, 60, size, lightBlue);
    sparkle(view, 88, 57, size < 2 ? 1 : 0, lilac);
}

void battery(Adafruit_GFX &view, int percent) {
    view.fillRect(102, 0, 58, 18, background);
    const uint16_t levelColor = percent < 0 ? muted : percent <= 15 ? amber : mint;
    view.drawRoundRect(104, 6, 19, 10, 2, muted);
    view.drawFastVLine(124, 9, 4, muted);
    if (percent > 0) view.fillRect(106, 8, (percent * 15 + 99) / 100, 6, levelColor);
    char value[6];
    if (percent < 0) std::strcpy(value, "--");
    else std::snprintf(value, sizeof(value), "%d%%", percent);
    right(view, 153, 7, value, levelColor);
}

void link(Adafruit_GFX &view, bool connected) {
    card(view);
    avatar(view, connected);
    heading(view, 45, 39, 103, connected ? "Connected" : "Disconnected");
}

void pad(Adafruit_GFX &view, bool ready) {
    view.fillRect(0, footerTop, width, height - footerTop, background);
    view.fillCircle(10, 72, 2, ready ? mint : amber);
    small(view, 17, 69, ready ? "Pad ready" : "Pad offline", ready ? muted : amber);
    settingsIcon(view, 108, 72);
    footer(view, nullptr, "Hold A");
}

void status(Adafruit_GFX &view, int percent, bool connected, bool ready) {
    clear(view);
    header(view, "S3 TOUCHPAD");
    battery(view, percent);
    link(view, connected);
    pad(view, ready);
}

void powerMeter(Adafruit_GFX &view, int percent, unsigned frame) {
    view.fillRect(44, 26, 105, 27, panel);
    const uint16_t chargeColor = percent < 0 ? muted : percent <= 15 ? amber : mint;
    const uint16_t bolt = frame < powerFrames / 2 ? lightBlue : lilac;
    view.fillTriangle(50, 30, 45, 38, 50, 38, bolt);
    view.fillTriangle(48, 45, 54, 36, 49, 36, bolt);
    view.drawRoundRect(58, 31, 52, 14, 3, muted);
    view.fillRect(111, 35, 2, 6, muted);
    if (percent > 0) view.fillRect(60, 33, (48 * percent + 99) / 100, 10, chargeColor);
    view.drawFastHLine(60, 49, 48, border);
    view.drawFastHLine(60 + 4 * frame, 49, 4, lightBlue);
    char value[6];
    if (percent < 0) std::strcpy(value, "--");
    else std::snprintf(value, sizeof(value), "%d%%", percent);
    right(view, 146, 34, value, chargeColor);
}

void power(Adafruit_GFX &view, int percent, unsigned frame) {
    clear(view);
    header(view, "USB POWER", lightBlue);
    card(view);
    avatar(view, true);
    powerMeter(view, percent, frame);
    footer(view, "Battery estimate", "A Back");
}

void menu(Adafruit_GFX &view, const char* const* labels, unsigned count, unsigned index) {
    clear(view);
    header(view, "SETTINGS", lilac);
    small(view, 15, 23, labels[(index + count - 1) % count], muted);
    view.fillRoundRect(6, 33, 140, 20, 5, focus);
    view.drawFastVLine(7, 38, 10, lilac);
    heading(view, 15, 43, 117, labels[index]);
    chevron(view, 137, 43, 1, lilac);
    small(view, 15, 57, labels[(index + 1) % count], muted);
    view.drawFastVLine(152, 23, 40, border);
    view.fillRoundRect(151, 23 + index * 33 / (count - 1), 3, 7, 1, lilac);
    footer(view, "A Select", "B Next/Hold Prev");
}

void edit(Adafruit_GFX &view, const char* label, const char* value) {
    clear(view);
    header(view, label, lilac);
    card(view);
    chevron(view, 16, 39, -1, lilac);
    chevron(view, 143, 39, 1, lilac);
    heading(view, 23, 39, 114, value, true);
    footer(view, "A Save", "B Next/Hold Prev");
}

void pair(Adafruit_GFX &view, const char* label, const char* detail, const char* note,
          bool connected, bool waiting) {
    clear(view);
    header(view, "BLUETOOTH", lilac);
    card(view);
    view.fillRoundRect(12, 28, 23, 23, 5, focus);
    bluetooth(view, 23, 39, connected ? mint : lilac);
    heading(view, 41, 35, 109, label);
    small(view, 41, 46, detail, connected ? mint : muted);
    if (note) small(view, 8, 58, note, amber);
    else if (!waiting) small(view, 8, 58, "Hold A to exit", muted);
    if (waiting) footer(view, "A Cancel", "Hold A Back");
    else footer(view, "A Select", "B Next/Hold Prev");
}

void clearBonds(Adafruit_GFX &view, const char* result) {
    clear(view);
    header(view, "BLUETOOTH", amber);
    card(view);
    heading(view, 11, 39, 138, result ? result : "Forget all bonds?", true);
    footer(view, result ? nullptr : "A Confirm", result ? "A/B Back" : "B Back");
}
}
