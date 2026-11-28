#pragma once

#include <BLE2902.h>
#include <BLEServer.h>
#include <BLESecurity.h>
#include <Preferences.h>
#include <array>
#include <atomic>
#include <mutex>
#include <vector>

using BleHost = std::array<uint8_t, ESP_BD_ADDR_LEN>;

enum class BleHostRequest : uint8_t { Idle, Switch, Pair };

struct BleHostStatus {
    BleHost selected{};
    BleHost active{};
    BleHostRequest request = BleHostRequest::Idle;
    uint8_t seconds = 0;
    bool timedOut = false;
};

class BleConnectionStatus : public BLEServerCallbacks,
                            public BLESecurityCallbacks,
                            public BLEDescriptorCallbacks {
public:
    void bind(BLECharacteristic *mouse, BLECharacteristic *keyboard);
    void forgetSubscriptions();
    bool listHosts(std::vector<BleHost> &hosts);
    BleHostStatus hostStatus();
    bool selectHost(const BleHost &host, uint32_t now);
    bool startPairing(uint32_t now);
    void cancelHostRequest();
    bool poll(uint32_t now);
    bool mouseNotificationsEnabled() const;
    uint8_t diagnosticStatus() const;

    std::atomic<bool> connected{false};
    std::atomic<bool> encrypted{false};
    std::atomic<uint8_t> securityStage{0};

    void onConnect(BLEServer *server, esp_ble_gatts_cb_param_t *param) override;
    void onDisconnect(BLEServer *server, esp_ble_gatts_cb_param_t *param) override;
    void onWrite(BLEDescriptor *descriptor) override;
    void onAuthenticationComplete(esp_ble_auth_cmpl_t result) override;
    bool onSecurityRequest() override { return allowSecurity.load(); }
    uint32_t onPassKeyRequest() override { return 0; }
    void onPassKeyNotify(uint32_t) override {}
    bool onConfirmPIN(uint32_t) override { return false; }

private:
    void restoreSubscriptions();
    void saveSubscriptions();
    void retireLink(uint32_t now);
    void disconnectLink(uint32_t now);
    std::mutex subscriptionLock;
    esp_bd_addr_t connectedAddress = {};
    esp_ble_addr_type_t connectedAddressType = BLE_ADDR_TYPE_PUBLIC;
    uint16_t connectionId = 0;
    bool linkOpen = false, closing = false, needsAdvertising = false;
    bool retireAfterEncryption = false;
    std::atomic<bool> allowSecurity{false};
    uint32_t retirementStarted = 0, lastCloseAttempt = 0, requestStarted = 0;
    BleHostStatus host;
    BleHost pendingHost{}, linkHost{};
    BLE2902 *reports[2] = {};
    Preferences subscriptions;
    bool storageReady = false;
    bool knownConnection = false;
    uint8_t writtenMask = 0;
    char peerKey[13] = {};
};
