#pragma once

#include <Adafruit_ST77xx.h>
#include <initializer_list>

#ifndef TOUCHPAD_TFT_X_OFFSET
#define TOUCHPAD_TFT_X_OFFSET 0
#endif
#ifndef TOUCHPAD_TFT_Y_OFFSET
#define TOUCHPAD_TFT_Y_OFFSET 24
#endif
#ifndef TOUCHPAD_TFT_INVERT
#define TOUCHPAD_TFT_INVERT 0
#endif

// QDtech MSP0961 V1.0, HSB010A007 IPS glass, four-wire SPI.
class Msp0961 : public Adafruit_ST77xx {
public:
    Msp0961(SPIClass &bus, int cs, int dc, int reset)
        : Adafruit_ST77xx(80, 160, &bus, cs, dc, -1), resetPin(reset) {}

    void init(uint8_t orientation) {
        begin(8000000);
        pinMode(resetPin, OUTPUT);
        digitalWrite(resetPin, LOW);
        delay(100);
        digitalWrite(resetPin, HIGH);
        delay(170);
        sendCommand(ST77XX_SLPOUT);
        delay(120);

        // Panel tuning from the MSP0961 vendor initialization example.
        const uint8_t normalRate[] = {0x05, 0x3A, 0x3A};
        const uint8_t partialRate[] = {0x05, 0x3A, 0x3A, 0x05, 0x3A, 0x3A};
        const uint8_t positiveGamma[] = {
            0x10, 0x0E, 0x02, 0x03, 0x0E, 0x07, 0x02, 0x07,
            0x0A, 0x12, 0x27, 0x37, 0x00, 0x0D, 0x0E, 0x10
        };
        const uint8_t negativeGamma[] = {
            0x10, 0x0E, 0x03, 0x03, 0x0F, 0x06, 0x02, 0x08,
            0x0A, 0x13, 0x26, 0x36, 0x00, 0x0D, 0x0E, 0x10
        };
        sendCommand(0xB1, normalRate, sizeof(normalRate));
        sendCommand(0xB2, normalRate, sizeof(normalRate));
        sendCommand(0xB3, partialRate, sizeof(partialRate));
        send(0xB4, {0x03});
        send(0xC0, {0x62, 0x02, 0x04});
        send(0xC1, {0xC0});
        send(0xC2, {0x0D, 0x00});
        send(0xC3, {0x8D, 0x6A});
        send(0xC4, {0x8D, 0xEE});
        send(0xC5, {0x0E});
        sendCommand(0xE0, positiveGamma, sizeof(positiveGamma));
        sendCommand(0xE1, negativeGamma, sizeof(negativeGamma));
        send(ST77XX_COLMOD, {0x05});
        setRotation(orientation);
        applyColorMode();
        // Clear controller RAM once, including pixels outside the intended viewport.
        const auto x = _xstart, y = _ystart;
        _xstart = _ystart = 0;
        const bool landscape = rotation & 1;
        startWrite();
        setAddrWindow(0, 0, landscape ? 162 : 132, landscape ? 132 : 162);
        writeColor(ST77XX_BLACK, 162u * 132u);
        endWrite();
        _xstart = x;
        _ystart = y;
        enableDisplay(true);
    }

    void applyColorMode() {
        sendCommand(TOUCHPAD_TFT_INVERT ? ST77XX_INVON : ST77XX_INVOFF);
    }

    void setRotation(uint8_t value) override {
        static constexpr uint8_t madctl[] = {0xC8, 0xA8, 0x08, 0x68};
        rotation = value & 3;
        const bool landscape = rotation & 1;
        _width = landscape ? 160 : 80;
        _height = landscape ? 80 : 160;
        _xstart = landscape ? TOUCHPAD_TFT_X_OFFSET : TOUCHPAD_TFT_Y_OFFSET;
        _ystart = landscape ? TOUCHPAD_TFT_Y_OFFSET : TOUCHPAD_TFT_X_OFFSET;
        sendCommand(ST77XX_MADCTL, &madctl[rotation], 1);
    }

private:
    int resetPin;
    void send(uint8_t cmd, std::initializer_list<uint8_t> args) {
        sendCommand(cmd, args.begin(), args.size());
    }
};
