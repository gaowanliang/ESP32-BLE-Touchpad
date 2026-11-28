#include <DeviceConsole.h>
#include "device.h"

#include "msp0961.h"
#include "touch_gestures.h"
#include "touch_ui.h"
#include <BleMouse.h>
#include <Preferences.h>
#include <SPI.h>
#include <algorithm>
#include <atomic>
#include <cstring>
#include <driver/gpio.h>
#include <soc/usb_serial_jtag_struct.h>

#ifndef TOUCHPAD_BLK_DIRECT
#define TOUCHPAD_BLK_DIRECT 1
#endif
#ifndef TOUCHPAD_TFT_ROTATION
#define TOUCHPAD_TFT_ROTATION 1
#endif
#ifndef TOUCHPAD_BATTERY_CAL_PERCENT
#define TOUCHPAD_BATTERY_CAL_PERCENT 100
#endif
#ifndef TOUCHPAD_VBUS_SENSE_GPIO
#define TOUCHPAD_VBUS_SENSE_GPIO -1
#endif

namespace {
constexpr int batteryPin = 1;
constexpr int buttonPins[] = {2, 9};
constexpr unsigned buttonCount = sizeof(buttonPins) / sizeof(buttonPins[0]);
constexpr int dcPin = 6, rstPin = 7, backlightPin = 8, csPin = 10;
constexpr int mosiPin = 11, sckPin = 12;
constexpr int backlightChannel = 0;
constexpr uint32_t screenTimeout = 4000;
constexpr uint32_t batteryInterval = 30000;
constexpr int batteryDisplayFullMv = 4248;
constexpr uint32_t usbHostTimeout = 2600;
SPIClass displayBus(FSPI);
Msp0961 display(displayBus, csPin, dcPin, rstPin);
GFXcanvas16 screenBuffer(touchui::width, touchui::height);
Preferences settings;
BleMouse* mouse;
TaskHandle_t uiTaskHandle;
std::atomic<bool> reverseScroll{true}, shortcuts{true}, padReady{false};
std::atomic<uint8_t> sensitivity{1};
std::atomic<TouchDragMode> dragMode{TouchDragMode::Tap};
std::atomic<uint8_t> stages[3];
std::atomic<bool> screenTestRequested{false};
constexpr float gains[] = {0.7F, 1.0F, 1.4F};

enum class Page : uint8_t { Status, Menu, Edit, Pair, Clear, Power };
enum class Action : uint8_t { Short, Long };
enum class Shortcut : uint8_t { Back, Forward, Status, Pair };
enum MenuItem : uint8_t {
    Bluetooth, Sensitivity, ScrollDirection, Gestures, Brightness,
    BShortcut, ForgetBonds, DragMode, Exit, MenuCount
};
const char* const menuLabels[] = {
    "Bluetooth", "Sensitivity", "Scroll direction", "Gestures", "Brightness",
    "B shortcut", "Forget bonds", "Drag mode", "Exit"
};
static_assert(sizeof(menuLabels) / sizeof(menuLabels[0]) == MenuCount, "Menu labels must match menu items");

Page page = Page::Status;
uint8_t menuIndex, editValue, brightness = 2;
uint8_t bShortcut = 0;
bool screenAwake, redraw = true, storageReady;
int batteryPercent = -1, batteryMv = 0;
int shownBattery = -2;
bool shownConnected, shownPad;
bool usbHostPresent, externalPower;
uint32_t lastUsbFrameAt;
uint16_t lastUsbFrame;
unsigned shownPowerFrame;
#if TOUCHPAD_VBUS_SENSE_GPIO >= 0
bool lastVbusSample, vbusPresent;
#endif
uint32_t screenActivity;
const char* note = nullptr;
std::vector<BleHost> pairedHosts;
BleHostStatus pairStatus;
size_t hostIndex = 0;

struct Button {
    bool raw, pressed, longSent, armed;
    uint32_t changed, down;
};
Button buttons[buttonCount];
uint32_t buttonEdges[buttonCount];
uint8_t shortPresses[buttonCount], longPresses[buttonCount];
uint8_t uiSnapshot[20];
portMUX_TYPE uiSnapshotLock = portMUX_INITIALIZER_UNLOCKED;

void IRAM_ATTR buttonEdge(void* context) {
    auto* edges = static_cast<uint32_t*>(context);
    __atomic_fetch_add(edges, 1, __ATOMIC_RELAXED);
    BaseType_t wake = pdFALSE;
    if (uiTaskHandle) vTaskNotifyGiveFromISR(uiTaskHandle, &wake);
    if (wake) portYIELD_FROM_ISR();
}

void publishUiDiagnostics() {
    uint8_t snapshot[20] = {};
    snapshot[0] = 1;
    snapshot[1] = (screenAwake ? 1 : 0) | (storageReady ? 2 : 0) |
                  (externalPower ? 4 : 0) | (usbHostPresent ? 8 : 0);
    snapshot[2] = static_cast<uint8_t>(page);
    snapshot[3] = menuIndex;
    // Keep the original diagnostic offsets; the C and combination fields stay zero.
    for (unsigned i = 0; i < buttonCount; ++i) {
        if (buttons[i].pressed) snapshot[4] |= 1 << i;
        snapshot[9 + i] = shortPresses[i];
        snapshot[12 + i] = longPresses[i];
    }
    snapshot[16] = batteryPercent < 0 ? 255 : batteryPercent;
    snapshot[17] = batteryMv & 255;
    snapshot[18] = batteryMv >> 8;
    snapshot[19] = brightness | (sensitivity.load() << 2) |
                   (reverseScroll.load() ? 16 : 0) | (shortcuts.load() ? 32 : 0);
    portENTER_CRITICAL(&uiSnapshotLock);
    memcpy(uiSnapshot, snapshot, sizeof(uiSnapshot));
    portEXIT_CRITICAL(&uiSnapshotLock);
}

void printUsbStatus() {
    constexpr char prefix[] = "S3_STATUS ";
    constexpr char hex[] = "0123456789ABCDEF";
    uint8_t data[deviceDiagnosticsSize];
    publishUiDiagnostics();
    readDeviceDiagnostics(data);
    uint8_t line[sizeof(prefix) - 1 + 2 * sizeof(data) + 2];
    memcpy(line, prefix, sizeof(prefix) - 1);
    size_t offset = sizeof(prefix) - 1;
    for (uint8_t byte : data) {
        line[offset++] = hex[byte >> 4];
        line[offset++] = hex[byte & 15];
    }
    line[offset++] = '\r';
    line[offset] = '\n';
    console.write(line, sizeof(line));
}

void backlight(bool on) {
#if TOUCHPAD_BLK_DIRECT
    constexpr uint8_t levels[] = {64, 115, 179, 255};
    ledcWrite(backlightChannel, on ? levels[brightness] : 0);
#endif
}

void wakeScreen(uint32_t now) {
    screenActivity = now;
    if (screenAwake) return;
    setTouchpadInputBlocked(true);
    display.sendCommand(ST77XX_SLPOUT);
    vTaskDelay(pdMS_TO_TICKS(120));
    display.applyColorMode();
    display.enableDisplay(true);
    screenAwake = true;
    redraw = true;
}

void sleepScreen() {
    backlight(false);
    display.enableDisplay(false);
    display.sendCommand(ST77XX_SLPIN);
    vTaskDelay(pdMS_TO_TICKS(120));
    screenAwake = false;
    page = Page::Status;
    note = nullptr;
    setTouchpadInputBlocked(false);
}

Adafruit_GFX &screenCanvas() {
    if (screenBuffer.getBuffer()) return screenBuffer;
    return display;
}

void presentRows(int y, int rows) {
    auto* pixels = screenBuffer.getBuffer();
    if (!pixels) return;
    display.startWrite();
    display.setAddrWindow(0, y, touchui::width, rows);
    display.writePixels(pixels + y * touchui::width, touchui::width * rows);
    display.endWrite();
}

void drawStatus(bool force) {
    const bool connected = mouse->isConnected();
    const bool ready = padReady.load();
    auto &view = screenCanvas();
    if (force) {
        touchui::status(view, batteryPercent, connected, ready);
    } else {
        if (shownBattery != batteryPercent) {
            touchui::battery(view, batteryPercent);
            presentRows(0, touchui::headerRows);
        }
        if (shownConnected != connected) {
            touchui::link(view, connected);
            presentRows(touchui::linkTop, touchui::linkRows);
        }
        if (shownPad != ready) {
            touchui::pad(view, ready);
            presentRows(touchui::footerTop, touchui::height - touchui::footerTop);
        }
    }
    shownBattery = batteryPercent;
    shownConnected = connected;
    shownPad = ready;
}

void drawPower(uint32_t now, bool force) {
    const unsigned frame = (now / 160) % touchui::powerFrames;
    if (force) {
        touchui::power(screenCanvas(), batteryPercent, frame);
    } else if (frame != shownPowerFrame || shownBattery != batteryPercent) {
        touchui::powerMeter(screenCanvas(), batteryPercent, frame);
        presentRows(touchui::linkTop, touchui::linkRows);
    }
    shownBattery = batteryPercent;
    shownPowerFrame = frame;
}

const char* valueName(uint8_t index, uint8_t value) {
    static const char* const speed[] = {"Low", "Normal", "High"};
    static const char* const level[] = {"25%", "45%", "70%", "100%"};
    static const char* const actions[] = {"Back", "Forward", "Status", "Pair"};
    static const char* const dragModes[] = {"3 fingers", "Tap + drag", "Press only"};
    switch (index) {
        case Sensitivity: return speed[value];
        case ScrollDirection: return value ? "Reversed" : "Standard";
        case Gestures: return value ? "On" : "Off";
        case Brightness: return level[value];
        case DragMode: return dragModes[value];
        default: return actions[value];
    }
}

void drawPairPage(Adafruit_GFX &view) {
    char label[24], detail[24];
    switch (pairStatus.request) {
        case BleHostRequest::Pair:
            snprintf(detail, sizeof(detail), "Add on host  %us", pairStatus.seconds);
            touchui::pair(view, "S3 Touchpad", detail, nullptr, false, true);
            return;
        case BleHostRequest::Switch:
            snprintf(detail, sizeof(detail), "Open Bluetooth  %us", pairStatus.seconds);
            touchui::pair(view, "Connecting", detail, nullptr, false, true);
            return;
        case BleHostRequest::Idle:
            break;
    }
    if (hostIndex >= pairedHosts.size()) {
        touchui::pair(view, "Add device", "Pair a new host", note, false, false);
        return;
    }
    const auto &host = pairedHosts[hostIndex];
    const bool connected = host == pairStatus.active;
    snprintf(label, sizeof(label), "Host %u  %02X%02X", unsigned(hostIndex + 1), host[4], host[5]);
    touchui::pair(view, label, connected ? "Connected" : host == pairStatus.selected ? "Selected" : "Paired",
                  note, connected, false);
}

void drawPage(uint32_t now) {
    auto &view = screenCanvas();
    switch (page) {
        case Page::Status:
            drawStatus(true);
            break;
        case Page::Menu:
            touchui::menu(view, menuLabels, MenuCount, menuIndex);
            break;
        case Page::Edit:
            touchui::edit(view, menuLabels[menuIndex], valueName(menuIndex, editValue));
            break;
        case Page::Pair:
            drawPairPage(view);
            break;
        case Page::Clear:
            touchui::clearBonds(view, note);
            break;
        case Page::Power:
            drawPower(now, true);
            break;
    }
    presentRows(0, touchui::height);
    backlight(true);
    redraw = false;
}

void loadSettings() {
    storageReady = settings.begin("s3-touchpad", false);
    if (!storageReady) return;
    sensitivity.store(min(uint8_t(2), settings.getUChar("gain", 1)));
    reverseScroll.store(settings.getBool("reverse", true));
    shortcuts.store(settings.getBool("gestures", true));
    brightness = min(uint8_t(3), settings.getUChar("brightness", 2));
    bShortcut = min(uint8_t(3), settings.getUChar("shortcut-b", 0));
    dragMode.store(static_cast<TouchDragMode>(min(uint8_t(2), settings.getUChar(
        "drag-mode", static_cast<uint8_t>(TouchDragMode::Tap)))));
}

uint8_t currentValue() {
    switch (menuIndex) {
        case Sensitivity: return sensitivity.load();
        case ScrollDirection: return reverseScroll.load();
        case Gestures: return shortcuts.load();
        case Brightness: return brightness;
        case BShortcut: return bShortcut;
        case DragMode: return static_cast<uint8_t>(dragMode.load());
        default: return 0;
    }
}

void saveValue() {
    switch (menuIndex) {
        case Sensitivity: sensitivity.store(editValue); if (storageReady) settings.putUChar("gain", editValue); break;
        case ScrollDirection: reverseScroll.store(editValue); if (storageReady) settings.putBool("reverse", editValue); break;
        case Gestures: shortcuts.store(editValue); if (storageReady) settings.putBool("gestures", editValue); break;
        case Brightness: brightness = editValue; if (storageReady) settings.putUChar("brightness", editValue); break;
        case BShortcut: bShortcut = editValue; if (storageReady) settings.putUChar("shortcut-b", editValue); break;
        case DragMode:
            dragMode.store(static_cast<TouchDragMode>(editValue));
            if (storageReady) settings.putUChar("drag-mode", editValue);
            break;
    }
}

void refreshHostList() {
    if (!mouse->listHosts(pairedHosts)) {
        pairedHosts.clear();
        note = "Could not read hosts";
    }
    hostIndex = std::find(pairedHosts.begin(), pairedHosts.end(), pairStatus.selected) - pairedHosts.begin();
    if (hostIndex == pairedHosts.size() && !pairedHosts.empty()) hostIndex = 0;
}

void enterPair() {
    note = nullptr;
    page = Page::Pair;
    pairStatus = mouse->hostStatus();
    refreshHostList();
}

void pollPairPage(uint32_t now) {
    const auto status = mouse->hostStatus();
    const bool finished = pairStatus.request != BleHostRequest::Idle && status.request == BleHostRequest::Idle;
    if (finished || status.selected != pairStatus.selected || status.active != pairStatus.active ||
        status.request != pairStatus.request || status.seconds != pairStatus.seconds) redraw = true;
    pairStatus = status;
    if (finished) {
        screenActivity = now;
        note = status.timedOut ? "Timed out" : nullptr;
        refreshHostList();
    }
}

void handlePairButton(unsigned index, int step) {
    if (pairStatus.request != BleHostRequest::Idle) {
        if (!index) mouse->cancelHostRequest();
        return;
    }
    note = nullptr;
    if (index) {
        const size_t count = pairedHosts.size() + 1;
        hostIndex = (hostIndex + count + step) % count;
    } else if (hostIndex < pairedHosts.size()) {
        if (!mouse->selectHost(pairedHosts[hostIndex], millis())) note = "Host unavailable";
    } else if (!mouse->startPairing(millis())) {
        note = pairedHosts.size() >= CONFIG_BT_SMP_MAX_BONDS ? "Pairing list full" : "Could not start pairing";
    }
}

void handleButton(unsigned index, Action action) {
    const bool wasAwake = screenAwake;
    wakeScreen(millis());
    redraw = true;
    const bool longPress = action == Action::Long;
    if (page == Page::Status || page == Page::Power) {
        if (index == 0) {
            if (longPress) page = Page::Menu;
            else if (page == Page::Power) page = Page::Status;
            else if (!wasAwake && externalPower) page = Page::Power;
            return;
        }
        if (longPress) {
            enterPair();
            return;
        }
        switch (static_cast<Shortcut>(bShortcut)) {
            case Shortcut::Back: sendDeviceShortcut(MOUSE_BACK); break;
            case Shortcut::Forward: sendDeviceShortcut(MOUSE_FORWARD); break;
            case Shortcut::Pair: enterPair(); break;
            case Shortcut::Status: break;
        }
        return;
    }
    if (longPress && index == 0) {
        page = Page::Status;
        return;
    }
    const int step = longPress ? -1 : 1;
    if (page == Page::Menu) {
        if (index) menuIndex = (menuIndex + MenuCount + step) % MenuCount;
        else if (menuIndex == Bluetooth) enterPair();
        else if (menuIndex == ForgetBonds) { page = Page::Clear; note = nullptr; }
        else if (menuIndex == Exit) page = Page::Status;
        else { editValue = currentValue(); page = Page::Edit; }
    } else if (page == Page::Edit) {
        if (index == 0) { saveValue(); page = Page::Menu; }
        else {
            const int choices = (menuIndex == Sensitivity || menuIndex == DragMode) ? 3 :
                                (menuIndex == ScrollDirection || menuIndex == Gestures) ? 2 : 4;
            editValue = (editValue + choices + step) % choices;
        }
    } else if (page == Page::Pair) {
        handlePairButton(index, step);
    } else if (page == Page::Clear) {
        if (index || note) { page = Page::Menu; note = nullptr; }
        else if (mouse->isConnected()) note = "Disconnect host first";
        else note = mouse->clearBonds() ? "Removal requested" : "Could not remove";
    }
}

bool scanButtons(uint32_t now) {
    uint8_t released = 0, held = 0;
    bool settling = false;
    for (unsigned i = 0; i < buttonCount; ++i) {
        auto &button = buttons[i];
        const bool raw = digitalRead(buttonPins[i]) == LOW;
        if (raw != button.raw) { button.raw = raw; button.changed = now; }
        // Require a stable release before acting on a button held during boot.
        if (!button.armed) {
            if (!raw && now - button.changed >= 25) button.armed = true;
            else if (!raw) settling = true;
            continue;
        }
        if (raw != button.pressed) {
            if (now - button.changed < 25) settling = true;
            else {
                button.pressed = raw;
                if (raw) {
                    button.down = now;
                    button.longSent = false;
                    screenActivity = now;
                } else if (!button.longSent) released |= 1 << i;
            }
        }
        if (button.pressed) held |= 1 << i;
    }
    bool waitingForLongPress = false;
    for (unsigned i = 0; i < buttonCount; ++i) {
        if ((held & (1 << i)) && !buttons[i].longSent) {
            if (now - buttons[i].down >= 650) {
                buttons[i].longSent = true;
                ++longPresses[i];
                handleButton(i, Action::Long);
            } else {
                waitingForLongPress = true;
            }
        } else if (released & (1 << i)) {
            ++shortPresses[i];
            handleButton(i, Action::Short);
        }
    }
    return waitingForLongPress || settling;
}

void updateBattery() {
    uint32_t sum = 0;
    for (int i = 0; i < 12; ++i) sum += analogReadMilliVolts(batteryPin);
    batteryMv = (sum * 32 * TOUCHPAD_BATTERY_CAL_PERCENT + 6000) / 12000;
    if (batteryMv < 2850 || batteryMv > 4350) {
        batteryPercent = -1;
        return;
    }
    // Convert the measured voltage to a display percentage.
    constexpr int mv[] = {3300, 3550, 3700, 3800, 4000, batteryDisplayFullMv};
    constexpr int pct[] = {0, 5, 20, 50, 80, 100};
    int level = 100;
    if (batteryMv < mv[0]) level = 0;
    else for (unsigned i = 1; i < sizeof(mv) / sizeof(mv[0]); ++i) {
        if (batteryMv <= mv[i]) {
            level = pct[i - 1] + (batteryMv - mv[i - 1]) * (pct[i] - pct[i - 1]) /
                                 (mv[i] - mv[i - 1]);
            break;
        }
    }
    if (batteryPercent != level) mouse->setBatteryLevel(level);
    batteryPercent = level;
}

void initDisplay() {
    pinMode(backlightPin, INPUT_PULLUP);
#if TOUCHPAD_BLK_DIRECT
    ledcSetup(backlightChannel, 5000, 8);
    ledcAttachPin(backlightPin, backlightChannel);
    backlight(false);
#endif
    setStage(DeviceStage::Ui, 2);
    displayBus.begin(sckPin, -1, mosiPin, csPin);
    setStage(DeviceStage::Ui, 3);
    display.init(TOUCHPAD_TFT_ROTATION);
    setStage(DeviceStage::Ui, 4);


    auto &view = screenCanvas();
    touchui::boot(view);
    touchui::bootMotion(view, 0);
    presentRows(0, touchui::height);
    backlight(true);
    for (unsigned frame = 1; frame < touchui::bootFrames; ++frame) {
        vTaskDelay(pdMS_TO_TICKS(44));
        touchui::bootMotion(view, frame);
        presentRows(touchui::bootMotionTop, touchui::bootMotionRows);
    }
    vTaskDelay(pdMS_TO_TICKS(550));
    sleepScreen();
}

void pollPower(uint32_t now) {
    // A data host sends USB start-of-frame packets. A power-only source does not.
    const uint16_t frame = USB_SERIAL_JTAG.fram_num.sof_frame_index;
    if (frame != lastUsbFrame) {
        lastUsbFrame = frame;
        lastUsbFrameAt = now;
        usbHostPresent = true;
    } else if (now - lastUsbFrameAt >= usbHostTimeout) {
        usbHostPresent = false;
    }

    bool detected = usbHostPresent;
#if TOUCHPAD_VBUS_SENSE_GPIO >= 0
    const bool vbusSample = digitalRead(TOUCHPAD_VBUS_SENSE_GPIO) == HIGH;
    if (vbusSample == lastVbusSample) vbusPresent = vbusSample;
    lastVbusSample = vbusSample;
    detected = detected || vbusPresent;
#endif
    if (detected == externalPower) return;
    externalPower = detected;
    if (externalPower && page == Page::Status) {
        page = Page::Power;
        wakeScreen(millis());
        redraw = true;
    } else if (!externalPower && page == Page::Power) {
        page = Page::Status;
        redraw = true;
    }
}

void wakeTestScreen(uint32_t now) {
    if (!screenAwake && externalPower) page = Page::Power;
    wakeScreen(now);
}

void uiTask(void*) {
    setStage(DeviceStage::Ui, 1);
    loadSettings();
    analogSetPinAttenuation(batteryPin, ADC_6db);
#if TOUCHPAD_VBUS_SENSE_GPIO >= 0
    pinMode(TOUCHPAD_VBUS_SENSE_GPIO, INPUT_PULLDOWN);
#endif
    for (unsigned i = 0; i < buttonCount; ++i) {
        const int pin = buttonPins[i];
        pinMode(pin, INPUT_PULLUP);
        const auto gpio = static_cast<gpio_num_t>(pin);
        gpio_set_intr_type(gpio, GPIO_INTR_ANYEDGE);
        gpio_isr_handler_add(gpio, buttonEdge, &buttonEdges[i]);
    }
    lastUsbFrame = USB_SERIAL_JTAG.fram_num.sof_frame_index;
    initDisplay();
    setStage(DeviceStage::Ui, 5);
    updateBattery();
    uint32_t lastBattery = millis();
    setStage(DeviceStage::Ui, 6);
    console.printf("UI ready, core %d; TFT asleep, BLK direct=%d\n",
                  xPortGetCoreID(), TOUCHPAD_BLK_DIRECT);
    for (;;) {
        pollPower(millis());
        const bool busy = scanButtons(millis());
        if (screenTestRequested.exchange(false)) wakeTestScreen(millis());
        const uint32_t now = millis();
        mouse->pollAdvertising(now);
        if (page == Page::Pair) pollPairPage(now);
        if (now - lastBattery >= batteryInterval) {
            lastBattery = now;
            updateBattery();
        }
        for (int cmd = console.read(); cmd >= 0; cmd = console.read()) {
            if (cmd == '?') {
                console.printf("BLE=%s TM2334=%s battery=%d mV (%d%%) screen=%s USB=%d host=%d\n",
                    mouse->isConnected() ? "connected" : "advertising", padReady.load() ? "ready" : "offline",
                    batteryMv, batteryPercent, screenAwake ? "awake" : "asleep", externalPower, usbHostPresent);
                console.printf("buttons A/B: raw=%d%d edges=%u/%u short=%u/%u long=%u/%u\n",
                    !digitalRead(buttonPins[0]), !digitalRead(buttonPins[1]),
                    __atomic_load_n(&buttonEdges[0], __ATOMIC_RELAXED),
                    __atomic_load_n(&buttonEdges[1], __ATOMIC_RELAXED),
                    shortPresses[0], shortPresses[1], longPresses[0], longPresses[1]);
                const auto host = mouse->hostStatus();
                console.printf("BLE hosts=%d active=%02X%02X selected=%02X%02X request=%u seconds=%u\n",
                    esp_ble_get_bond_device_num(), host.active[4], host.active[5],
                    host.selected[4], host.selected[5], unsigned(host.request), host.seconds);
                printTouchStatistics();
            } else if (cmd == 's') {
                printUsbStatus();
            } else if (cmd == 't') {
                wakeTestScreen(millis());
            }
        }
        if (screenAwake) {
            const uint32_t displayNow = millis();
            const bool waitingForHost = page == Page::Pair && pairStatus.request != BleHostRequest::Idle;
            if (!busy && !waitingForHost && displayNow - screenActivity >= screenTimeout) sleepScreen();
            else if (redraw) drawPage(displayNow);
            else if (page == Page::Status) drawStatus(false);
            else if (page == Page::Power) drawPower(displayNow, false);
        }
        publishUiDiagnostics();
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(busy ? 15 : screenAwake ? 80 : 800));
    }
}
}

void startDeviceUi(BleMouse &ble) {
    mouse = &ble;
    if (xTaskCreatePinnedToCore(uiTask, "Display_UI", 5120, nullptr, 2, &uiTaskHandle, 0) != pdPASS)
        console.println("Could not start UI task");
}
void setTouchpadReady(bool ready) { padReady.store(ready); }
bool scrollReversed() { return reverseScroll.load(); }
bool gestureShortcuts() { return shortcuts.load(); }
TouchDragMode touchDragMode() { return dragMode.load(); }
float pointerGain() { return gains[sensitivity.load()]; }





void setStage(DeviceStage field, uint8_t value) {
    stages[static_cast<uint8_t>(field)].store(value);
}
void readStages(uint8_t (&snapshot)[3]) {
    for (int i = 0; i < 3; ++i) snapshot[i] = stages[i].load();
}

void requestScreenTest() { screenTestRequested.store(true); if (uiTaskHandle) xTaskNotifyGive(uiTaskHandle); }

void readUiDiagnostics(uint8_t (&payload)[20]) {
    portENTER_CRITICAL(&uiSnapshotLock);
    memcpy(payload, uiSnapshot, sizeof(uiSnapshot));
    portEXIT_CRITICAL(&uiSnapshotLock);
    if (!payload[0]) return;
    for (unsigned i = 0; i < buttonCount; ++i) {
        if (digitalRead(buttonPins[i]) == LOW) payload[5] |= 1 << i;
        payload[6 + i] = __atomic_load_n(&buttonEdges[i], __ATOMIC_RELAXED);
    }
}
