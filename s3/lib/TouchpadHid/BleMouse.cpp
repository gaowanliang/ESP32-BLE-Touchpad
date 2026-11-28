#include "BleMouse.h"
#include <BLEDevice.h>
#include <DeviceConsole.h>

namespace {
constexpr uint8_t mouseId = 1, keyboardId = 2;

// HID Usage Tables: mouse buttons, relative X/Y, wheel and AC Pan.
// Report 2 follows the eight-byte keyboard layout used by the host shortcuts.
const uint8_t reportMap[] = {
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x09, 0x01, 0xA1, 0x00, 0x85, mouseId,
    0x05, 0x09, 0x19, 0x01, 0x29, 0x05, 0x15, 0x00, 0x25, 0x01,
    0x75, 0x01, 0x95, 0x05, 0x81, 0x02,
    0x75, 0x03, 0x95, 0x01, 0x81, 0x03,
    0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x38, 0x15, 0x81, 0x25, 0x7F,
    0x75, 0x08, 0x95, 0x03, 0x81, 0x06,
    0x05, 0x0C, 0x0A, 0x38, 0x02, 0x15, 0x81, 0x25, 0x7F,
    0x75, 0x08, 0x95, 0x01, 0x81, 0x06, 0xC0, 0xC0,
    0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x85, keyboardId,
    0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0x00, 0x25, 0x01,
    0x75, 0x01, 0x95, 0x08, 0x81, 0x02,
    0x75, 0x08, 0x95, 0x01, 0x81, 0x01,
    0x19, 0x00, 0x29, 0x65, 0x25, 0x65, 0x95, 0x06, 0x81, 0x00, 0xC0,
};
}

BleMouse::BleMouse(const char* name, const char* manufacturer, uint8_t battery)
    : deviceName(name), deviceManufacturer(manufacturer), batteryLevel(battery) {}

void BleMouse::begin() {
    BLEDevice::init(deviceName);
    server = BLEDevice::createServer();
    server->setCallbacks(&link);
    hid = new BLEHIDDevice(server);
    pointer = hid->inputReport(mouseId);
    keyboard = hid->inputReport(keyboardId);
    hid->manufacturer()->setValue(deviceManufacturer);
    hid->pnp(0x02, 0xE502, 0xA111, 0x0300);
    hid->hidInfo(0x00, 0x02);

    link.bind(pointer, keyboard);
    BLEDevice::setSecurityCallbacks(&link);
    BLESecurity security;
    security.setAuthenticationMode(ESP_LE_AUTH_BOND);
    security.setCapability(ESP_IO_CAP_NONE);
    constexpr uint8_t keyMask = ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK;
    security.setInitEncryptionKey(keyMask);
    security.setRespEncryptionKey(keyMask);
    BLEDevice::setEncryptionLevel(ESP_BLE_SEC_ENCRYPT_NO_MITM);

    hid->reportMap(const_cast<uint8_t*>(reportMap), sizeof(reportMap));
    hid->startServices();
    onStarted(server);
    auto* advertising = server->getAdvertising();
    advertising->setAppearance(HID_MOUSE);
    advertising->addServiceUUID(hid->hidService()->getUUID());
    advertising->setMinInterval(160);
    advertising->setMaxInterval(240);
    hid->setBatteryLevel(batteryLevel);
    advertise();
    console.println("BLE advertising: S3 Touchpad");
}

void BleMouse::pointerReport(uint8_t buttons, int8_t x, int8_t y, int8_t wheel, int8_t horizontal) {
    if (!link.mouseNotificationsEnabled()) return;
    uint8_t bytes[] = {buttons, uint8_t(x), uint8_t(y), uint8_t(wheel), uint8_t(horizontal)};
    pointer->setValue(bytes, sizeof(bytes));
    pointer->notify();
}

void BleMouse::moveWithButtons(uint8_t buttons, int8_t x, int8_t y, int8_t wheel, int8_t horizontal) {
    heldButtons = buttons;
    pointerReport(buttons, x, y, wheel, horizontal);
}

void BleMouse::click(uint8_t buttons) {
    pointerReport(heldButtons | buttons, 0, 0, 0, 0);
    pointerReport(heldButtons, 0, 0, 0, 0);
}

void BleMouse::release(uint8_t buttons) {
    if (heldButtons & buttons) moveWithButtons(heldButtons & ~buttons, 0, 0, 0, 0);
}

void BleMouse::shortcut(uint8_t modifiers, uint8_t key) {
    if (!link.encrypted.load()) return;
    uint8_t bytes[8] = {modifiers, 0, key};
    keyboard->setValue(bytes, sizeof(bytes));
    keyboard->notify();
    bytes[0] = bytes[2] = 0;
    keyboard->setValue(bytes, sizeof(bytes));
    keyboard->notify();
}

void BleMouse::setBatteryLevel(uint8_t level) {
    batteryLevel = level;
    if (hid) hid->setBatteryLevel(level);
}

void BleMouse::advertise() {
    if (server && !isConnected()) server->startAdvertising();
}

void BleMouse::pollAdvertising(uint32_t now) {
    if (link.poll(now)) advertise();
}

bool BleMouse::clearBonds() {
    if (!server || link.hostStatus().request != BleHostRequest::Idle) return false;
    int count = esp_ble_get_bond_device_num();
    if (count < 0 || isConnected()) return false;
    std::vector<esp_ble_bond_dev_t> bonds(count);
    if (count && esp_ble_get_bond_device_list(&count, bonds.data()) != ESP_OK) return false;
    bool ok = true;
    for (int i = 0; i < count; ++i)
        if (esp_ble_remove_bond_device(bonds[i].bd_addr) != ESP_OK) ok = false;
    if (ok) link.forgetSubscriptions();
    return ok;
}
