#include <DeviceConsole.h>
#include "BleConnectionStatus.h"
#include <BLEDevice.h>
#include <algorithm>
#include <cstring>
#include <esp_idf_version.h>
#include <mbedtls/aes.h>

// Arduino-ESP32 2.0.17 bundles ESP-IDF 4.4 Bluedroid. It reports fresh pairing
// on GAP but can omit AUTH_CMPL when the peer reuses an existing encryption key.
#if ESP_IDF_VERSION_MAJOR != 4 || ESP_IDF_VERSION_MINOR != 4
#error Verify the Bluedroid link security API before updating ESP-IDF
#endif
extern "C" uint8_t BTM_GetSecurityFlagsByTransport(uint8_t*, uint8_t*, uint8_t);

namespace {
constexpr uint8_t leTransport = 2;
constexpr uint8_t linkEncrypted = 0x04;
constexpr uint8_t pairingSeconds = 90, switchingSeconds = 20;
constexpr uint32_t retirementTimeout = 5000;
constexpr char selectedKey[] = "selected-host";
const BleHost noHost{};

BleHost addressOf(const uint8_t *address) {
    BleHost host;
    std::copy_n(address, host.size(), host.begin());
    return host;
}

bool readBonds(std::vector<esp_ble_bond_dev_t> &bonds) {
    int count = esp_ble_get_bond_device_num();
    if (count < 0) return false;
    bonds.resize(count);
    if (count && esp_ble_get_bond_device_list(&count, bonds.data()) != ESP_OK) return false;
    bonds.resize(count);
    return true;
}

bool resolvesPrivateAddress(const uint8_t *address, const uint8_t *irk) {
    // Bluedroid stores the IRK little-endian. The address is prand || hash.
    uint8_t key[16], input[16] = {}, output[16];
    std::reverse_copy(irk, irk + sizeof(key), key);
    std::copy_n(address, 3, input + 13);
    mbedtls_aes_context aes;
    mbedtls_aes_init(&aes);
    const bool ok = mbedtls_aes_setkey_enc(&aes, key, 128) == 0 &&
                    mbedtls_aes_crypt_ecb(&aes, MBEDTLS_AES_ENCRYPT, input, output) == 0;
    mbedtls_aes_free(&aes);
    return ok && memcmp(address + 3, output + 13, 3) == 0;
}

BleHost findBond(const std::vector<esp_ble_bond_dev_t> &bonds, const uint8_t *address,
                 esp_ble_addr_type_t type) {
    const BleHost peer = addressOf(address);
    for (const auto &bond : bonds) {
        const auto &keys = bond.bond_key;
        if (peer == addressOf(bond.bd_addr) || ((keys.key_mask & ESP_BLE_ID_KEY_MASK) &&
            peer == addressOf(keys.pid_key.static_addr))) return addressOf(bond.bd_addr);
    }
    if (type == BLE_ADDR_TYPE_RANDOM && (address[0] & 0xc0) == 0x40) {
        for (const auto &bond : bonds)
            if ((bond.bond_key.key_mask & ESP_BLE_ID_KEY_MASK) &&
                resolvesPrivateAddress(address, bond.bond_key.pid_key.irk)) return addressOf(bond.bd_addr);
    }
    return noHost;
}

void formatPeerKey(char (&key)[13], const BleHost &address) {
    snprintf(key, sizeof(key), "%02x%02x%02x%02x%02x%02x",
             address[0], address[1], address[2], address[3], address[4], address[5]);
}
}

void BleConnectionStatus::bind(BLECharacteristic *mouse, BLECharacteristic *keyboard) {
    const BLEUUID cccd(uint16_t(0x2902));
    reports[0] = static_cast<BLE2902*>(mouse->getDescriptorByUUID(cccd));
    reports[1] = static_cast<BLE2902*>(keyboard->getDescriptorByUUID(cccd));
    for (auto descriptor : reports) if (descriptor) descriptor->setCallbacks(this);
    storageReady = subscriptions.begin("hid-cccd", false);
    std::vector<BleHost> hosts;
    if (storageReady && subscriptions.isKey(selectedKey) && listHosts(hosts)) {
        BleHost saved{};
        if (subscriptions.getBytes(selectedKey, saved.data(), saved.size()) == saved.size() &&
            std::find(hosts.begin(), hosts.end(), saved) != hosts.end()) host.selected = saved;
    }
}

bool BleConnectionStatus::listHosts(std::vector<BleHost> &hosts) {
    std::vector<esp_ble_bond_dev_t> bonds;
    if (!readBonds(bonds)) return false;
    hosts.clear();
    for (const auto &bond : bonds) {
        const BleHost address = addressOf(bond.bd_addr);
        if (address != noHost) hosts.push_back(address);
    }
    std::sort(hosts.begin(), hosts.end());
    hosts.erase(std::unique(hosts.begin(), hosts.end()), hosts.end());
    return true;
}

BleHostStatus BleConnectionStatus::hostStatus() {
    const std::lock_guard<std::mutex> lock(subscriptionLock);
    return host;
}

bool BleConnectionStatus::selectHost(const BleHost &address, uint32_t now) {
    const std::lock_guard<std::mutex> lock(subscriptionLock);
    if (host.request != BleHostRequest::Idle) return false;
    std::vector<BleHost> hosts;
    if (!listHosts(hosts) || std::find(hosts.begin(), hosts.end(), address) == hosts.end()) return false;
    host.timedOut = false;
    if (host.active == address) return true;
    pendingHost = address;
    host.request = BleHostRequest::Switch;
    host.seconds = switchingSeconds;
    requestStarted = now;
    retireLink(now);
    return true;
}

bool BleConnectionStatus::startPairing(uint32_t now) {
    const std::lock_guard<std::mutex> lock(subscriptionLock);
    const int count = esp_ble_get_bond_device_num();
    if (host.request != BleHostRequest::Idle || count < 0 || count >= CONFIG_BT_SMP_MAX_BONDS) return false;
    host.request = BleHostRequest::Pair;
    host.seconds = pairingSeconds;
    host.timedOut = false;
    requestStarted = now;
    retireLink(now);
    return true;
}

void BleConnectionStatus::cancelHostRequest() {
    const std::lock_guard<std::mutex> lock(subscriptionLock);
    if (host.request == BleHostRequest::Idle) return;
    host.request = BleHostRequest::Idle;
    host.seconds = 0;
    retireLink(millis());
}

void BleConnectionStatus::retireLink(uint32_t now) {
    if (!linkOpen || closing || retireAfterEncryption) return;
    if (knownConnection && !encrypted.load()) {
        // Bluedroid 4.4 can delete a bond when an in-flight security procedure fails.
        // Let a saved host finish encrypting before we close it; withhold all HID reports.
        connected.store(false);
        retireAfterEncryption = true;
        retirementStarted = now;
        return;
    }
    disconnectLink(now);
}

void BleConnectionStatus::disconnectLink(uint32_t now) {
    if (!linkOpen) return;
    encrypted.store(false);
    connected.store(false);
    allowSecurity.store(false);
    host.active = noHost;
    retireAfterEncryption = false;
    closing = true;
    lastCloseAttempt = now;
    esp_ble_gap_disconnect(connectedAddress);
}

void BleConnectionStatus::onConnect(BLEServer *, esp_ble_gatts_cb_param_t *param) {
    const std::lock_guard<std::mutex> lock(subscriptionLock);
    auto &event = param->connect;
    auto &peer = event.remote_bda;
    if (linkOpen) {
        if (event.conn_id != connectionId) esp_ble_gap_disconnect(peer);
        return;
    }
    linkOpen = true;
    connectionId = event.conn_id;
    memcpy(connectedAddress, peer, sizeof(connectedAddress));
    connectedAddressType = event.ble_addr_type;
    encrypted.store(false);
    writtenMask = 0;
    peerKey[0] = '\0';
    for (auto report : reports) if (report) report->setNotifications(false);

    std::vector<esp_ble_bond_dev_t> bonds;
    const bool loaded = readBonds(bonds);
    linkHost = loaded ? findBond(bonds, peer, connectedAddressType) : noHost;
    knownConnection = linkHost != noHost;
    const BleHost &expected = host.request == BleHostRequest::Switch ? pendingHost : host.selected;
    const bool allowed = host.request == BleHostRequest::Pair ? !knownConnection :
                         knownConnection && (expected == noHost || linkHost == expected);
    if (!loaded || (!knownConnection && !allowed)) {
        securityStage.store(0);
        disconnectLink(millis());
        return;
    }

    connected.store(allowed);
    allowSecurity.store(true);
    if (!allowed) retireLink(millis());
    console.println(allowed ? "BLE connected" : "BLE retiring non-selected host");
    const auto result = esp_ble_set_encryption(peer, ESP_BLE_SEC_ENCRYPT_NO_MITM);
    securityStage.store(result == ESP_OK ? 0x10 : 0x20);
}

void BleConnectionStatus::onAuthenticationComplete(esp_ble_auth_cmpl_t result) {
    const std::lock_guard<std::mutex> lock(subscriptionLock);
    if (!connected.load() && !retireAfterEncryption) return;
    std::vector<esp_ble_bond_dev_t> bonds;
    const bool loaded = readBonds(bonds);
    const BleHost authenticated = loaded ? findBond(bonds, result.bd_addr, result.addr_type) : noHost;
    const bool sameAddress = addressOf(result.bd_addr) == addressOf(connectedAddress);
    const BleHost current = knownConnection ? linkHost :
                            loaded ? findBond(bonds, connectedAddress, connectedAddressType) : noHost;
    if (!sameAddress && (authenticated == noHost || authenticated != current)) return;
    if (retireAfterEncryption) {
        disconnectLink(millis());
        return;
    }
    securityStage.store(result.success ? 0x40 : 0x80);
    if (result.success && !knownConnection && host.request == BleHostRequest::Pair &&
        (result.auth_mode & ESP_LE_AUTH_BOND)) linkHost = authenticated != noHost ? authenticated : current;
    if (!result.success || linkHost == noHost) {
        disconnectLink(millis());
        return;
    }
    if (!encrypted.load()) restoreSubscriptions();
}

bool BleConnectionStatus::poll(uint32_t now) {
    const std::lock_guard<std::mutex> lock(subscriptionLock);
    if (host.request != BleHostRequest::Idle) {
        const uint32_t limit = host.request == BleHostRequest::Pair ? pairingSeconds : switchingSeconds;
        const uint32_t elapsed = (now - requestStarted) / 1000;
        host.seconds = elapsed < limit ? limit - elapsed : 0;
        if (!host.seconds) {
            host.request = BleHostRequest::Idle;
            host.timedOut = true;
            retireLink(now);
        }
    }
    if (closing && now - lastCloseAttempt >= 1000) disconnectLink(now);
    if (retireAfterEncryption || (connected.load() && !encrypted.load() && knownConnection)) {
        uint8_t flags = 0;
        const bool secured = BTM_GetSecurityFlagsByTransport(connectedAddress, &flags, leTransport) &&
                             (flags & linkEncrypted);
        if (retireAfterEncryption) {
            if (secured || now - retirementStarted >= retirementTimeout) disconnectLink(now);
        } else if (secured) {
            restoreSubscriptions();
        }
    }
    if (linkOpen || !needsAdvertising) return false;
    needsAdvertising = false;
    return true;
}

void BleConnectionStatus::restoreSubscriptions() {
    formatPeerKey(peerKey, linkHost);
    const uint8_t fallback = knownConnection ? 0x03 : 0;
    uint8_t saved = fallback;
    if (storageReady) {
        char legacyKey[13];
        formatPeerKey(legacyKey, addressOf(connectedAddress));
        saved = subscriptions.getUChar(peerKey, 0xff);
        if (saved == 0xff) saved = subscriptions.getUChar(legacyKey, fallback);
        if (host.selected != linkHost &&
            subscriptions.putBytes(selectedKey, linkHost.data(), linkHost.size()) != linkHost.size())
            console.println("BLE selected host could not be saved");
    }
    for (unsigned i = 0; i < 2; ++i)
        if (reports[i] && !(writtenMask & (1 << i))) reports[i]->setNotifications(saved & (1 << i));
    if (writtenMask) saveSubscriptions();
    host.active = host.selected = linkHost;
    host.request = BleHostRequest::Idle;
    host.seconds = 0;
    host.timedOut = false;
    if (knownConnection) securityStage.fetch_or(4);
    securityStage.fetch_or(8);
    encrypted.store(true);
    esp_ble_conn_update_params_t params{};
    memcpy(params.bda, connectedAddress, sizeof(params.bda));
    params.min_int = 9;   // 11.25 ms
    params.max_int = 12;  // 15 ms
    params.latency = 3;
    params.timeout = 400;
    esp_ble_gap_update_conn_params(&params);
}

void BleConnectionStatus::onWrite(BLEDescriptor *descriptor) {
    const std::lock_guard<std::mutex> lock(subscriptionLock);
    for (unsigned i = 0; i < 2; ++i)
        if (reports[i] && reports[i] == descriptor) writtenMask |= 1 << i;
    if (connected.load() && peerKey[0]) saveSubscriptions();
}

void BleConnectionStatus::saveSubscriptions() {
    if (!storageReady) return;
    uint8_t value = 0;
    for (unsigned i = 0; i < 2; ++i)
        if (reports[i] && reports[i]->getNotifications()) value |= 1 << i;
    if (subscriptions.getUChar(peerKey, 0xff) != value)
        subscriptions.putUChar(peerKey, value);
}
bool BleConnectionStatus::mouseNotificationsEnabled() const {
    return encrypted.load() && reports[0] && reports[0]->getNotifications();
}

void BleConnectionStatus::onDisconnect(BLEServer*, esp_ble_gatts_cb_param_t *param) {
    const std::lock_guard<std::mutex> lock(subscriptionLock);
    if (!linkOpen || param->disconnect.conn_id != connectionId) return;
    encrypted.store(false);
    connected.store(false);
    allowSecurity.store(false);
    host.active = noHost;
    linkOpen = closing = retireAfterEncryption = false;
    needsAdvertising = true;
    console.println("BLE disconnected");
}

void BleConnectionStatus::forgetSubscriptions() {
    const std::lock_guard<std::mutex> lock(subscriptionLock);
    if (storageReady) subscriptions.clear();
    host = {};
}


uint8_t BleConnectionStatus::diagnosticStatus() const {
    return securityStage.load() | (encrypted.load() ? 2 : 0) |
           (mouseNotificationsEnabled() ? 1 : 0);
}
