#pragma once

#include "BleConnectionStatus.h"
#include <BLEHIDDevice.h>
#include <string>

enum : uint8_t { MOUSE_LEFT = 1, MOUSE_RIGHT = 2, MOUSE_MIDDLE = 4, MOUSE_BACK = 8, MOUSE_FORWARD = 16 };

class BleMouse {
public:
    BleMouse(const char* name, const char* manufacturer, uint8_t battery);
    void begin();
    void setBatteryLevel(uint8_t level);
    bool isConnected() const { return link.connected.load(); }
    uint8_t diagnosticStatus() const { return link.diagnosticStatus(); }

    void resetButtons() { heldButtons = 0; }
    void click(uint8_t buttons);
    void release(uint8_t buttons);
    void moveWithButtons(uint8_t buttons, int8_t x, int8_t y, int8_t wheel, int8_t horizontal);
    void shortcut(uint8_t modifiers, uint8_t key);

    bool clearBonds();
    void pollAdvertising(uint32_t now);
    bool listHosts(std::vector<BleHost> &hosts) { return link.listHosts(hosts); }
    BleHostStatus hostStatus() { return link.hostStatus(); }
    bool selectHost(const BleHost &host, uint32_t now) { return link.selectHost(host, now); }
    bool startPairing(uint32_t now) { return link.startPairing(now); }
    void cancelHostRequest() { link.cancelHostRequest(); }

protected:
    virtual void onStarted(BLEServer*) {}

private:
    void pointerReport(uint8_t buttons, int8_t x, int8_t y, int8_t wheel, int8_t horizontal);
    void advertise();

    const std::string deviceName, deviceManufacturer;
    uint8_t batteryLevel;
    uint8_t heldButtons = 0;
    BleConnectionStatus link;
    BLEServer* server = nullptr;
    BLEHIDDevice* hid = nullptr;
    BLECharacteristic* pointer = nullptr;
    BLECharacteristic* keyboard = nullptr;
};
