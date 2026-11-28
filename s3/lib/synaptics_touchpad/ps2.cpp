// The MIT License (MIT)

// Copyright (c) 2024 Deling Ren

// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:

// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.

// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#include <Arduino.h>
#include <driver/gpio.h>
#include <atomic>
#include <esp_timer.h>
#include <hal/gpio_ll.h>
#include "ps2.h"

namespace ps2 {
namespace {
gpio_num_t clockPin, dataPin;
void (*receiveByte)(uint8_t);
void (*receiveError)();
int bitIndex;
uint8_t payload, oddParity;
int64_t lastEdge;
uint32_t clockEdges;
std::atomic<uint8_t> phase{0}, initialLines{0}, replyByte{0}, wireEdges{0};

void pullLow(gpio_num_t pin) { gpio_set_level(pin, 0); }
void release(gpio_num_t pin) { gpio_set_level(pin, 1); }

uint8_t lines() {
    return (gpio_get_level(clockPin) << 1) | gpio_get_level(dataPin);
}
bool waitClock(int level, uint32_t timeout = 20000) {
    const int64_t deadline = esp_timer_get_time() + timeout;
    while (gpio_get_level(clockPin) != level) {
        if (esp_timer_get_time() >= deadline) return false;
    }
    return true;
}

void IRAM_ATTR clockFalling(void*) {
    __atomic_add_fetch(&clockEdges, 1, __ATOMIC_RELAXED);
    const int64_t now = esp_timer_get_time();
    const int bit = gpio_ll_get_level(&GPIO, dataPin);
    if (bitIndex && now - lastEdge > 2000) {
        bitIndex = 0;
        receiveError();
    }
    lastEdge = now;

    if (bitIndex == 0) {
        if (bit) return;
        payload = oddParity = 0;
    } else if (bitIndex <= 8) {
        payload |= bit << (bitIndex - 1);
        oddParity ^= bit;
    } else if (bitIndex == 9) {
        oddParity ^= bit;
    } else {
        bitIndex = 0;
        if (bit && oddParity == 1) receiveByte(payload);
        else receiveError();
        return;
    }
    ++bitIndex;
}

bool readByte(uint8_t &value, uint32_t firstEdgeTimeout = 20000) {
    if (!waitClock(0, firstEdgeTimeout) || gpio_get_level(dataPin) ||
        !waitClock(1)) return false;
    value = 0;
    int parity = 0;
    for (int i = 0; i < 9; ++i) {
        if (!waitClock(0)) return false;
        const int bit = gpio_get_level(dataPin);
        if (i < 8) value |= bit << i;
        parity ^= bit;
        if (!waitClock(1)) return false;
    }
    return waitClock(0) && gpio_get_level(dataPin) && parity == 1 &&
           waitClock(1);
}

uint8_t writeByteOnce(uint8_t value) {
    phase.store(1);
    wireEdges.store(0);
    pullLow(clockPin);
    delayMicroseconds(120);
    pullLow(dataPin);
    release(clockPin);
    // Ignore the host's own inhibit edge and wait for the touchpad's first pulse.
    if (!waitClock(1)) { phase.store(6); return false; }
    int parity = 1;
    for (int i = 0; i < 10; ++i) {
        const int bit = i < 8 ? ((value >> i) & 1) : (i == 8 ? parity : 1);
        if (i < 8) parity ^= bit;
        if (!waitClock(0)) return false;
        wireEdges.store(i + 1);
        if (bit) release(dataPin);
        else pullLow(dataPin);
        if (!waitClock(1)) return false;
    }
    phase.store(2);
    if (!waitClock(0) || gpio_get_level(dataPin) || !waitClock(1)) return false;
    phase.store(3);
    uint8_t reply = 0;
    if (!readByte(reply)) reply = 0;
    replyByte.store(reply);
    if (reply == 0xFA) phase.store(4);
    return reply;
}

bool writeByte(uint8_t value) {
    for (unsigned attempt = 0; attempt < 3; ++attempt) {
        const uint8_t reply = writeByteOnce(value);
        if (reply == 0xFA) return true;
        if (reply != 0xFE) return false;
        // A valid RESEND response asks for exactly this byte again.
        release(dataPin);
        release(clockPin);
        delayMicroseconds(350);
    }
    return false;
}
}

void begin(uint8_t clock, uint8_t data, void (*onByte)(uint8_t), void (*onError)()) {
    clockPin = static_cast<gpio_num_t>(clock);
    dataPin = static_cast<gpio_num_t>(data);
    receiveByte = onByte;
    receiveError = onError;
    gpio_set_level(clockPin, 1);
    gpio_set_level(dataPin, 1);
    gpio_config_t config{};
    config.pin_bit_mask = (1ULL << clock) | (1ULL << data);
    config.mode = GPIO_MODE_INPUT_OUTPUT_OD;
    config.pull_up_en = GPIO_PULLUP_ENABLE;
    gpio_config(&config);
    delayMicroseconds(150);
    initialLines.store(lines());
}

void listen() {
    bitIndex = 0;
    gpio_set_intr_type(clockPin, GPIO_INTR_NEGEDGE);
    gpio_isr_handler_add(clockPin, clockFalling, nullptr);
}

bool ps2_command(uint16_t command, uint8_t *args, uint8_t *result) {
    const unsigned sent = (command >> 12) & 15;
    const unsigned received = (command >> 8) & 15;
    bool ok = writeByte(command & 255);
    for (unsigned i = 0; ok && i < sent; ++i) ok = writeByte(args[i]);
    for (unsigned i = 0; ok && i < received; ++i) {
        uint8_t value = 0;
        const bool bat = command == PSMOUSE_CMD_RESET_BAT && i == 0;
        ok = readByte(value, bat ? 800000 : 20000);
        if (ok && result) result[i] = value;
    }
    release(dataPin);
    release(clockPin);
    if (ok) phase.store(5);
    return ok;
}

void readTrace(uint8_t (&trace)[4]) {
    trace[0] = phase.load();
    trace[1] = initialLines.load() | (lines() << 2);
    trace[2] = wireEdges.load();
    trace[3] = replyByte.load();
}

uint32_t receivedEdges() { return __atomic_load_n(&clockEdges, __ATOMIC_RELAXED); }

bool reset() {
    uint8_t result[2] = {};
    return ps2_command(PSMOUSE_CMD_RESET_BAT, nullptr, result) && result[0] == 0xAA;
}
bool enable() { return ps2_command(PSMOUSE_CMD_ENABLE, nullptr, nullptr); }
bool disable() { return ps2_command(PSMOUSE_CMD_DISABLE, nullptr, nullptr); }
}
