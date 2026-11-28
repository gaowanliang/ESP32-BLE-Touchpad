#pragma once

#include <stdint.h>

enum class TouchPacketKind : uint8_t { Ignore, Contact, Secondary, ContactCount };
enum class TouchDragMode : uint8_t { ThreeFingers, Tap, PressOnly };

struct TouchFrame {
    TouchPacketKind kind = TouchPacketKind::Ignore;
    int16_t x = 0, y = 0;
    uint8_t pressure = 0, width = 0, fingers = 0;
    bool pressed = false;
};

TouchFrame decodeTouchFrame(uint64_t packet);

struct TouchReport {
    enum Button : uint8_t { Left = 1, Right = 2, Middle = 4 };
    int8_t x = 0, y = 0, wheel = 0, horizontalWheel = 0;
    uint8_t buttons = 0, click = 0, key = 0, modifiers = 0;
    bool buttonsChanged = false;

    bool hasMouseReport() const {
        return buttonsChanged || x || y || wheel || horizontalWheel;
    }
    bool empty() const { return !hasMouseReport() && !click && !key; }
};

class TouchGestures {
public:
    void configure(int unitsPerMmX, int unitsPerMmY);
    void reset();
    TouchReport process(const TouchFrame &frame, uint32_t timeUs, float sensitivity,
                        bool gestureShortcuts, TouchDragMode dragMode = TouchDragMode::ThreeFingers);
    bool waitingForTap() const { return tapHold && !dragCandidate; }
    TouchReport poll(uint32_t timeUs);

private:
    struct Point {
        float x, y;
        Point operator+(Point other) const { return {x + other.x, y + other.y}; }
        Point operator-(Point other) const { return {x - other.x, y - other.y}; }
        Point operator*(float scale) const { return {x * scale, y * scale}; }
        float length() const;
    };

    enum class TwoFingerMode : uint8_t { Pending, Horizontal, Vertical, Pinch };

    void rebase(Point position, float span, bool paired);
    void updateButtons(TouchReport &report);
    void updatePointer(TouchReport &report, Point delta, float dt, float sensitivity);
    void updateTwoFingers(TouchReport &report, Point position, Point delta, float span,
                          float dt, bool gestureShortcuts);
    void updateSwipe(TouchReport &report, Point position, uint32_t timeUs);
    void finishContact(TouchReport &report, uint32_t timeUs, TouchDragMode dragMode);

    float mmPerUnitX = 1.0f, mmPerUnitY = 1.0f;
    Point secondary{}, previous{}, origin{}, tapPosition{}, filteredVelocity{}, cursorRemainder{};
    float speed = 0, spanOrigin = 0, scrollRemainder = 0, tapExcursion = 0;
    uint32_t secondaryTime = 0, countTime = 0, downTime = 0, modeTime = 0;
    uint32_t lastPrimaryTime = 0, lastTapTime = 0;
    uint8_t count = 0, maxCount = 0, agmCount = 0, physicalButton = 0, sentButtons = 0;
    bool haveSecondary = false, usingPair = false, palm = false, tapEligible = false;
    bool tapHold = false, dragCandidate = false, dragging = false, gestureFinished = false;
    bool threeFingerDragging = false;
    bool pointerStarted = false;
    TwoFingerMode twoFingerMode = TwoFingerMode::Pending;
};
