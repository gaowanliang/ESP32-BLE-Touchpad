#include "touch_gestures.h"

#include <cmath>

namespace {
constexpr uint32_t tapDragWindowUs = 220000;
constexpr uint32_t tapDragSettleUs = 44000;
constexpr uint32_t tapDragStartLimitUs = 180000;
constexpr float tapDragLandingMm = 5.0f;
constexpr float tapDragMotionMm = 0.45f;
constexpr float tapDragEarlyMotionMm = 0.95f;
constexpr uint32_t secondaryMaxAgeUs = 38000;
constexpr uint32_t primaryGapUs = 70000;

float clamp(float value, float lower, float upper) {
    return value < lower ? lower : (value > upper ? upper : value);
}

int8_t takeSteps(float &remainder) {
    const int8_t steps = static_cast<int8_t>(clamp(remainder, -127.0f, 127.0f));
    remainder = clamp(remainder - steps, -127.0f, 127.0f);
    return steps;
}
}

TouchFrame decodeTouchFrame(uint64_t packet) {
    const uint8_t b0 = packet, b1 = packet >> 8, b2 = packet >> 16;
    const uint8_t b3 = packet >> 24, b4 = packet >> 32, b5 = packet >> 40;
    const uint8_t w = ((b0 & 0x30) >> 2) | ((b0 & 4) >> 1) | ((b3 & 4) >> 2);
    TouchFrame result;
    if (w == 3) return result;
    if (w == 2) {
        const uint8_t type = (b5 >> 4) & 3;
        if (type == 1) {
            result.kind = TouchPacketKind::Secondary;
            result.x = ((b4 & 0x0f) << 9) | (b1 << 1);
            result.y = ((b4 & 0xf0) << 5) | (b2 << 1);
            result.pressure = ((b3 & 0x30) | (b5 & 0x0f)) << 1;
        } else if (type == 2) {
            result.kind = TouchPacketKind::ContactCount;
            result.fingers = b1 & 0x0f;
        }
        return result;
    }

    result.kind = TouchPacketKind::Contact;
    result.x = ((b3 & 0x10) << 8) | ((b1 & 0x0f) << 8) | b4;
    result.y = ((b3 & 0x20) << 7) | ((b1 & 0xf0) << 4) | b5;
    result.pressure = b2;
    result.width = w >= 4 ? w : 0;
    result.fingers = w == 0 ? 2 : (w == 1 ? 3 : 1);
    // The Synaptics ClickPad switch is encoded as the PS/2 middle-button bit.
    result.pressed = (b0 ^ b3) & 1;
    return result;
}

float TouchGestures::Point::length() const {
    return std::sqrt(x * x + y * y);
}

void TouchGestures::configure(int unitsPerMmX, int unitsPerMmY) {
    mmPerUnitX = 1.0f / unitsPerMmX;
    mmPerUnitY = 1.0f / unitsPerMmY;
    reset();
}

void TouchGestures::reset() {
    const float x = mmPerUnitX, y = mmPerUnitY;
    *this = TouchGestures{};
    mmPerUnitX = x;
    mmPerUnitY = y;
}

void TouchGestures::rebase(Point position, float span, bool paired) {
    previous = origin = position;
    spanOrigin = span;
    usingPair = paired;
    filteredVelocity = cursorRemainder = {};
    speed = 0;
    pointerStarted = false;
}

void TouchGestures::updateButtons(TouchReport &report) {
    report.buttons = physicalButton ? physicalButton :
        ((tapHold || dragging) ? uint8_t(TouchReport::Left) : 0);
    report.buttonsChanged = report.buttons != sentButtons;
    sentButtons = report.buttons;
}

void TouchGestures::finishContact(TouchReport &report, uint32_t timeUs, TouchDragMode dragMode) {
    const uint32_t elapsed = timeUs - downTime;
    if (count && tapEligible && !palm && !physicalButton && !dragging &&
        elapsed >= 16000 && elapsed <= 230000 && tapExcursion < 1.45f) {
        constexpr uint8_t tapButtons[] = {0, TouchReport::Left, TouchReport::Right,
                                           TouchReport::Middle};
        if (dragMode == TouchDragMode::Tap && maxCount == 1 && !dragCandidate) {
            // Keep the initial down across a second landing. Windows would treat a
            // second down over the same title bar as a double-click before motion.
            tapHold = true;
            lastTapTime = timeUs;
            tapPosition = previous;
        } else {
            tapHold = false;
            report.click = tapButtons[maxCount];
        }
    } else if (dragCandidate) {
        tapHold = false;
    }
    count = maxCount = agmCount = 0;
    haveSecondary = palm = tapEligible = dragCandidate = dragging = gestureFinished = false;
    threeFingerDragging = false;
    twoFingerMode = TwoFingerMode::Pending;
    scrollRemainder = tapExcursion = 0;
}

TouchReport TouchGestures::poll(uint32_t timeUs) {
    TouchReport report;
    if (waitingForTap() && timeUs - lastTapTime >= tapDragWindowUs) {
        tapHold = false;
        updateButtons(report);
    }
    return report;
}

void TouchGestures::updatePointer(TouchReport &report, Point delta, float dt,
                                  float sensitivity) {
    const Point velocity = delta * (1.0f / dt);
    const float instantaneous = velocity.length();
    speed += (instantaneous - speed) * (dt / (0.022f + dt));
    // Suppress slow sensor noise with a short filter and reduce lag on fast motion.
    const float tau = 0.004f + 0.012f / (1.0f + speed / 45.0f);
    const float direction = velocity.x * filteredVelocity.x + velocity.y * filteredVelocity.y;
    if (direction < 0 && instantaneous > 24.0f) filteredVelocity = velocity;
    else filteredVelocity = filteredVelocity + (velocity - filteredVelocity) * (dt / (tau + dt));
    const Point filteredDelta = filteredVelocity * dt;
    if (speed < 12.0f && filteredDelta.length() < 0.012f) return;

    if (!pointerStarted && tapExcursion < 0.10f && !physicalButton && !dragging) return;
    pointerStarted = true;

    const float acceleration = clamp((speed - 20.0f) / 200.0f, 0.0f, 1.0f);
    const float countsPerMm = sensitivity * (6.5f + 16.0f * acceleration * acceleration);
    cursorRemainder = cursorRemainder +
        Point{filteredDelta.x, -filteredDelta.y} * countsPerMm;
    report.x = takeSteps(cursorRemainder.x);
    report.y = takeSteps(cursorRemainder.y);
}

void TouchGestures::updateTwoFingers(TouchReport &report, Point position, Point delta,
                                    float span, float dt, bool gestureShortcuts) {
    const Point fromOrigin = position - origin;
    if (twoFingerMode == TwoFingerMode::Pending) {
        const float x = std::fabs(fromOrigin.x), y = std::fabs(fromOrigin.y);
        const float dominant = x > y ? x : y, minor = x > y ? y : x;
        const float spanChange = std::fabs(span - spanOrigin);
        if (gestureShortcuts && usingPair && spanChange >= 1.6f &&
            spanChange > 1.45f * fromOrigin.length()) {
            twoFingerMode = TwoFingerMode::Pinch;
        } else if (dominant >= 0.8f && (dominant > 1.3f * minor || dominant > 2.4f)) {
            twoFingerMode = x > y ? TwoFingerMode::Horizontal : TwoFingerMode::Vertical;
        } else {
            return;
        }
        tapEligible = false;
        delta = fromOrigin;
    }

    if (twoFingerMode == TwoFingerMode::Pinch) {
        if (usingPair && std::fabs(span - spanOrigin) >= 1.8f) {
            report.modifiers = 0x01; // Ctrl + equals or minus
            report.key = span > spanOrigin ? 0x2e : 0x2d;
            spanOrigin = span;
        }
        return;
    }

    const bool horizontal = twoFingerMode == TwoFingerMode::Horizontal;
    const float distance = horizontal ? delta.x : delta.y;
    const float speedAlongAxis = std::fabs(distance) / dt;
    const float detentsPerMm = 0.65f + 0.65f * clamp(speedAlongAxis / 125.0f, 0, 1);
    scrollRemainder += distance * detentsPerMm;
    const int8_t steps = takeSteps(scrollRemainder);
    if (horizontal) report.horizontalWheel = steps;
    else report.wheel = steps;
}

void TouchGestures::updateSwipe(TouchReport &report, Point position, uint32_t timeUs) {
    if (gestureFinished || timeUs - modeTime < 24000) return;
    const Point delta = position - origin;
    const float x = std::fabs(delta.x), y = std::fabs(delta.y);
    if (x >= 7.5f && x > y * 1.25f) {
        report.modifiers = delta.x > 0 ? 0x04 : 0x06;
        report.key = 0x2b;   // Alt + Tab / Shift + Alt + Tab
    } else if (y >= 7.5f && y > x * 1.25f) {
        report.modifiers = 0x08;
        report.key = delta.y > 0 ? 0x2b : 0x07;  // Win + Tab / Win + D
    }
    if (report.key) {
        gestureFinished = true;
        tapEligible = false;
    }
}

TouchReport TouchGestures::process(const TouchFrame &frame, uint32_t timeUs,
                                   float sensitivity, bool gestureShortcuts, TouchDragMode dragMode) {
    TouchReport report;
    if (frame.kind == TouchPacketKind::Secondary) {
        secondary = {frame.x * mmPerUnitX, frame.y * mmPerUnitY};
        haveSecondary = frame.pressure >= 4 && frame.x > 0 && frame.y > 0;
        secondaryTime = timeUs;
        return report;
    }
    if (frame.kind == TouchPacketKind::ContactCount) {
        agmCount = frame.fingers;
        countTime = timeUs;
        return report;
    }
    if (frame.kind != TouchPacketKind::Contact) return report;

    const uint32_t elapsed = timeUs - lastPrimaryTime;
    lastPrimaryTime = timeUs;
    if (waitingForTap() && timeUs - lastTapTime >= tapDragWindowUs) tapHold = false;
    uint8_t nextCount = frame.pressure >= (count ? 4 : 7) ? frame.fingers : 0;
    if (nextCount == 2 && agmCount >= 3 && timeUs - countTime <= 48000) nextCount = 3;

    const bool switchChanged = frame.pressed != bool(physicalButton);
    if (frame.pressed && !physicalButton) {
        physicalButton = nextCount == 2 ? TouchReport::Right : TouchReport::Left;
        tapEligible = dragCandidate = dragging = tapHold = false;
        threeFingerDragging = false;
    } else if (!frame.pressed) {
        physicalButton = 0;
    }

    if (!nextCount) {
        finishContact(report, timeUs, dragMode);
        updateButtons(report);
        return report;
    }

    const Point primary{frame.x * mmPerUnitX, frame.y * mmPerUnitY};
    const bool paired = nextCount == 2 && haveSecondary &&
                        timeUs - secondaryTime <= secondaryMaxAgeUs && !physicalButton;
    const Point position = paired ? (primary + secondary) * 0.5f : primary;
    const float span = paired ? (primary - secondary).length() : 0;
    if (!count) {
        downTime = modeTime = timeUs;
        maxCount = nextCount;
        tapEligible = !physicalButton;
        dragCandidate = dragMode == TouchDragMode::Tap && nextCount == 1 && tapHold &&
                        (position - tapPosition).length() <= tapDragLandingMm;
        if (!dragCandidate) tapHold = false;
    }

    // Width is meaningful only on a primary one-finger packet.
    if (nextCount == 1 && ((frame.width >= 7 && frame.pressure >= 112) ||
                           (frame.width >= 12 && frame.pressure >= 68))) {
        palm = true;
        tapEligible = dragCandidate = dragging = tapHold = false;
    }
    if (nextCount > maxCount) maxCount = nextCount;
    if (nextCount != count) {
        modeTime = timeUs;
        twoFingerMode = TwoFingerMode::Pending;
        scrollRemainder = 0;
        if (nextCount != 1 && (dragCandidate || (dragging && !threeFingerDragging))) {
            tapHold = dragCandidate = dragging = tapEligible = false;
            gestureFinished = true;
        }
        if (threeFingerDragging) {
            threeFingerDragging = dragging = false;
            gestureFinished = true;
        }
        count = nextCount;
        // Several fingers landing together may briefly look like one wide contact.
        // The explicit three-finger drag can still start once the pad resolves them.
        if (count == 3 && dragMode == TouchDragMode::ThreeFingers) palm = false;
        rebase(position, span, paired);
        updateButtons(report);
        return report;
    }

    const float dt = clamp(elapsed * 0.000001f, 0.002f, 0.055f);
    const Point delta = position - previous;
    const bool discontinuity = elapsed > primaryGapUs || delta.length() > 4.0f + 700.0f * dt;
    if (paired != usingPair || discontinuity || switchChanged) {
        if (discontinuity) {
            tapEligible = false;
            if (dragCandidate) tapHold = dragCandidate = false;
        }
        rebase(position, span, paired);
        updateButtons(report);
        return report;
    }
    previous = position;
    const float displacement = (position - origin).length();
    if (displacement > tapExcursion) tapExcursion = displacement;
    if (tapExcursion >= 1.45f) tapEligible = false;
    if (dragCandidate) {
        const uint32_t sinceLanding = timeUs - downTime;
        if (sinceLanding >= tapDragStartLimitUs ||
            (sinceLanding < tapDragSettleUs && tapExcursion >= tapDragEarlyMotionMm)) {
            tapHold = dragCandidate = tapEligible = false;
        } else if (sinceLanding >= tapDragSettleUs && displacement >= tapDragMotionMm) {
            dragging = true;
            tapHold = dragCandidate = tapEligible = false;
        } else {
            updateButtons(report);
            return report;
        }
    }
    if ((!palm && !gestureFinished) || physicalButton) {
        if (count == 1 || physicalButton || dragging) updatePointer(report, delta, dt, sensitivity);
        else if (count == 2) updateTwoFingers(report, position, delta, span, dt, gestureShortcuts);
        else if (dragMode == TouchDragMode::ThreeFingers) {
            if (timeUs - modeTime >= 35000 && displacement >= 0.75f && delta.length() >= 0.07f) {
                threeFingerDragging = dragging = true;
                tapEligible = false;
                updatePointer(report, delta, dt, sensitivity);
            }
        } else if (gestureShortcuts) {
            updateSwipe(report, position, timeUs);
        }
    }
    updateButtons(report);
    return report;
}
