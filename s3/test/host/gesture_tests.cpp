#include "touch_gestures.h"

#include <cassert>
#include <cstdio>

namespace {
TouchFrame frame(int x = 4000, int y = 3000, int count = 1, int pressure = 40,
                 bool pressed = false, int width = 4) {
    TouchFrame result;
    result.kind = TouchPacketKind::Contact;
    result.x = x;
    result.y = y;
    result.fingers = count;
    result.pressure = pressure;
    result.pressed = pressed;
    result.width = width;
    return result;
}

uint64_t packet(uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3, uint8_t b4, uint8_t b5) {
    const uint8_t bytes[] = {b0, b1, b2, b3, b4, b5};
    uint64_t value = 0;
    for (int i = 0; i < 6; ++i) value |= uint64_t(bytes[i]) << (i * 8);
    return value;
}

void syncPair(TouchGestures &g, int x, int y, uint32_t time) {
    auto secondary = frame(x, y);
    secondary.kind = TouchPacketKind::Secondary;
    assert(g.process(secondary, time - 5000, 1, true).empty());
}

void decodeTests() {
    auto input = decodeTouchFrame(packet(0x90, 0xab, 42, 0xf1, 0x54, 0x31));
    assert(input.kind == TouchPacketKind::Contact && input.fingers == 1 && input.pressed);
    assert(input.x == 0x1b54 && input.y == 0x1a31 && input.width == 4 && input.pressure == 42);
    assert(decodeTouchFrame(packet(0x91, 0xab, 42, 0xf0, 0x54, 0x31)).pressed);
    assert(!decodeTouchFrame(packet(0x91, 0xab, 42, 0xf1, 0x54, 0x31)).pressed);
    input = decodeTouchFrame(packet(0x84, 0x34, 0x56, 0xf0, 0x87, 0x1a));
    assert(input.kind == TouchPacketKind::Secondary);
    assert(input.x == 0x0e68 && input.y == 0x10ac && input.pressure == 116);
    input = decodeTouchFrame(packet(0x84, 3, 0, 0xc0, 0, 0x20));
    assert(input.kind == TouchPacketKind::ContactCount && input.fingers == 3);
}

void cursorTests() {
    TouchGestures g;
    g.configure(40, 40);
    assert(g.process(frame(), 100000, 1, true).empty());
    auto report = g.process(frame(4020), 112500, 1, true);
    assert(report.x > 0 && !report.y);
    report = g.process(frame(5400, 3000, 2), 125000, 1, true);
    assert(report.empty()); // The new primary slot can jump when a finger is added.
    report = g.process(frame(4010), 137500, 1, true);
    assert(report.empty());
    report = g.process(frame(4032), 150000, 1, true);
    assert(report.x > 0 && report.x < 10);

    g.reset();
    int dx = 0;
    for (int i = 0; i < 18; ++i)
        dx += g.process(frame(4000 + i), 200000 + i * 12500, 1, true).x;
    assert(dx >= 1 && dx <= 3); // Sub-count motion accumulates.
    report = g.process(frame(4500), 800000, 1, true);
    assert(report.empty()); // Long gap rebases the next contact position.

    g.reset();
    for (int i = 0; i < 10; ++i)
        assert(g.process(frame(4000 + (i & 1) * 2), 100000 + i * 12500, 1, true).empty());
    assert(g.process(frame(4000, 3000, 1, 0), 225000, 1, true).click == TouchReport::Left);
}

void tappingAndDragTests() {
    TouchGestures g;
    g.configure(40, 40);
    for (int fingers = 1; fingers <= 3; ++fingers) {
        g.reset();
        g.process(frame(4000, 3000, fingers), 100000, 1, true);
        assert(g.process(frame(4000, 3000, fingers, 0), 155000, 1, true).click ==
               (1 << (fingers - 1)));
        assert(g.process(frame(4000, 3000, fingers, 0), 170000, 1, true).empty());
    }

    g.reset();
    g.process(frame(), 100000, 1, true);
    assert(g.process(frame(4000, 3000, 1, 0), 155000, 1, true).click == TouchReport::Left);
    g.process(frame(), 255000, 1, true);
    auto report = g.process(frame(4070), 267500, 1, true);
    assert(report.x > 0 && !report.buttonsChanged && !report.buttons);

    const auto tapMode = TouchDragMode::Tap;
    g.reset();
    g.process(frame(), 100000, 1, true, tapMode);
    report = g.process(frame(4000, 3000, 1, 0), 155000, 1, true, tapMode);
    assert(report.buttonsChanged && report.buttons == TouchReport::Left && !report.click);
    g.process(frame(), 255000, 1, true, tapMode);
    assert(g.process(frame(4008), 275000, 1, true, tapMode).empty());
    assert(g.process(frame(4013), 295000, 1, true, tapMode).empty());
    report = g.process(frame(4025), 315000, 1, true, tapMode);
    assert(report.x > 0 && !report.buttonsChanged && report.buttons == TouchReport::Left);
    report = g.process(frame(4025, 3000, 1, 0), 335000, 1, true, tapMode);
    assert(report.buttonsChanged && !report.buttons && !report.click);

    g.reset();
    g.process(frame(), 100000, 1, true, tapMode);
    g.process(frame(4000, 3000, 1, 0), 155000, 1, true, tapMode);
    assert(g.poll(374999).empty());
    assert(g.poll(375000).buttonsChanged);

    g.reset();
    g.process(frame(), 100000, 1, true, tapMode);
    g.process(frame(4000, 3000, 1, 0), 155000, 1, true, tapMode);
    g.process(frame(), 235000, 1, true, tapMode);
    report = g.process(frame(4000, 3000, 1, 0), 290000, 1, true, tapMode);
    assert(report.buttonsChanged && !report.buttons && report.click == TouchReport::Left);

    g.reset();
    g.process(frame(), 100000, 1, true, tapMode);
    g.process(frame(4000, 3000, 1, 0), 155000, 1, true, tapMode);
    report = g.process(frame(4280), 255000, 1, true, tapMode);
    assert(report.buttonsChanged && !report.buttons && !report.x);
    report = g.process(frame(4320), 275000, 1, true, tapMode);
    assert(report.x > 0 && !report.buttons);

    g.reset();
    g.process(frame(), 100000, 1, true, tapMode);
    g.process(frame(4000, 3000, 1, 0), 155000, 1, true, tapMode);
    g.process(frame(), 255000, 1, true, tapMode);
    report = g.process(frame(4070), 275000, 1, true, tapMode);
    assert(report.x > 0 && report.buttonsChanged && !report.buttons);
    assert(!g.process(frame(4070, 3000, 1, 0), 325000, 1, true, tapMode).click);

    g.reset();
    report = g.process(frame(3000, 3000, 2, 40, true), 100000, 1, true);
    assert(report.buttonsChanged && report.buttons == TouchReport::Right);
    report = g.process(frame(3000, 3000, 2, 0), 120000, 1, true);
    assert(report.buttonsChanged && !report.buttons && !report.click);

    g.reset();
    g.process(frame(5100), 100000, 1, true);
    report = g.process(frame(5100, 3000, 1, 40, true), 112500, 1, true);
    assert(report.buttonsChanged && report.buttons == TouchReport::Left);
    report = g.process(frame(5140, 3000, 1, 40, true), 125000, 1, true);
    assert(report.x > 0 && report.buttons == TouchReport::Left && !report.buttonsChanged);
    report = g.process(frame(5180), 137500, 1, true);
    assert(report.buttonsChanged && !report.buttons && !report.x);
    assert(!g.process(frame(5180, 3000, 1, 0), 150000, 1, true).click);

    g.reset();
    const uint32_t tapStarts[] = {100000, 210000};
    for (uint32_t start : tapStarts) {
        g.process(frame(), start, 1, true);
        report = g.process(frame(4000, 3000, 1, 0), start + 55000, 1, true);
        assert(report.click == TouchReport::Left && !report.buttons && !report.buttonsChanged);
    }
}

void scrollAndGestureTests() {
    TouchGestures g;
    g.configure(40, 40);
    syncPair(g, 4300, 3000, 100000);
    g.process(frame(3900, 3000, 2), 100000, 1, true);
    syncPair(g, 4300, 3048, 112500);
    auto report = g.process(frame(3900, 3048, 2), 112500, 1, true);
    assert(report.wheel > 0 && !report.horizontalWheel && !report.key);
    syncPair(g, 4380, 3076, 125000);
    report = g.process(frame(3980, 3076, 2), 125000, 1, true);
    assert(report.wheel > 0 && !report.horizontalWheel);
    assert(!g.process(frame(3980, 3076, 2, 0), 137500, 1, true).click);

    g.reset();
    g.process(frame(3950, 3000, 2), 100000, 1, true);
    report = g.process(frame(4000, 3000, 2), 112500, 1, true);
    assert(report.horizontalWheel > 0 && !report.wheel);
    report = g.process(frame(3940, 3000, 2), 125000, 1, true);
    assert(report.horizontalWheel < 0 && !report.wheel);

    g.reset();
    syncPair(g, 4280, 3000, 100000);
    g.process(frame(3880, 3000, 2), 100000, 1, true);
    syncPair(g, 4330, 3000, 112500);
    report = g.process(frame(3830, 3000, 2), 112500, 1, true);
    assert(report.key == 0x2e && report.modifiers == 1 && !report.wheel);
    syncPair(g, 4290, 3000, 125000);
    report = g.process(frame(3870, 3000, 2), 125000, 1, true);
    assert(report.key == 0x2d && !report.wheel);

    g.reset();
    const auto swipeMode = TouchDragMode::Tap;
    g.process(frame(3900, 3000, 3), 100000, 1, true, swipeMode);
    g.process(frame(4060, 3000, 3), 112500, 1, true, swipeMode);
    report = g.process(frame(4230, 3000, 3), 125000, 1, true, swipeMode);
    assert(report.modifiers == 4 && report.key == 0x2b);
    g.process(frame(4400, 3000, 2), 137500, 1, true, swipeMode);
    g.process(frame(4570, 3000, 3), 150000, 1, true, swipeMode);
    g.process(frame(4740, 3000, 3), 162500, 1, true, swipeMode);
    assert(g.process(frame(4910, 3000, 3), 175000, 1, true, swipeMode).empty());

    g.reset();
    g.process(frame(3900, 3000, 1, 125, false, 10), 100000, 1, true);
    assert(g.process(frame(3900, 3000, 3), 112500, 1, true).empty());
    assert(g.process(frame(3910, 3000, 3), 125000, 1, true).empty());
    syncPair(g, 4400, 3000, 137500);
    assert(g.process(frame(3920, 3000, 3), 137500, 1, true).empty());
    report = g.process(frame(3945, 3000, 3), 150000, 1, true);
    assert(report.x > 0 && report.buttonsChanged && report.buttons == TouchReport::Left && !report.key);
    report = g.process(frame(4100, 3000, 2), 162500, 1, true);
    assert(report.buttonsChanged && !report.buttons && !report.wheel);
    assert(g.process(frame(4170, 3000, 2), 175000, 1, true).empty());

    g.reset();
    assert(g.process(frame(3900, 3000, 1, 125, false, 10), 100000, 1, true).empty());
    assert(g.process(frame(3970, 3000, 1, 100), 112500, 1, true).empty());
    assert(g.process(frame(3970, 3000, 1, 0), 155000, 1, true).empty());

    g.reset();
    g.process(frame(), UINT32_MAX - 25000, 1, true);
    assert(g.process(frame(4000, 3000, 1, 0), 30000, 1, true).click == TouchReport::Left);
}
}

int main() {
    decodeTests();
    cursorTests();
    tappingAndDragTests();
    scrollAndGestureTests();
    std::puts("Touch gesture tests passed");
}
