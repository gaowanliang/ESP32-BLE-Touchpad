#include <DeviceConsole.h>
// touchpad_demo.ino
#include <ps2.h>
#include <synaptics.h>
#include "touch_gestures.h"
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <atomic>
#include <cstring>
#include <esp_timer.h>
#include <driver/gpio.h>
#include "device.h"
#include <BleMouse.h>
#include <BLEServer.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>

static void diagnosticCounters(uint8_t* out);
static void touchDiagnostics(uint8_t* out);

void readDeviceDiagnostics(uint8_t (&payload)[deviceDiagnosticsSize])
{
  uint8_t stages[3];
  readStages(stages);
  memcpy(payload, stages, sizeof(stages));
  uint8_t trace[4];
  ps2::readTrace(trace);
  memcpy(payload + 3, trace, sizeof(trace));
  diagnosticCounters(payload + 7);
  uint8_t ui[20];
  readUiDiagnostics(ui);
  memcpy(payload + 20, ui, sizeof(ui));
  touchDiagnostics(payload + 40);
}

class Diagnostics : public BLECharacteristicCallbacks
{
  void onRead(BLECharacteristic* characteristic) override
  {
    uint8_t payload[deviceDiagnosticsSize];
    readDeviceDiagnostics(payload);
    characteristic->setValue(payload, sizeof(payload));
  }
};
class ScreenTest : public BLECharacteristicCallbacks
{
  void onWrite(BLECharacteristic* characteristic) override
  {
    if (characteristic->getValue() == "t") requestScreenTest();
  }
};
class TouchpadMouse : public BleMouse
{
  void onStarted(BLEServer* server) override
  {
    static Diagnostics callbacks;
    auto service = server->createService("2737b95c-f4e4-49ad-bdc2-7b1d3282a411");
    auto state = service->createCharacteristic("2737b95c-f4e4-49ad-bdc2-7b1d3282a412",
                                               BLECharacteristic::PROPERTY_READ);
    state->setCallbacks(&callbacks);
    static ScreenTest screenTest;
    auto wake = service->createCharacteristic("2737b95c-f4e4-49ad-bdc2-7b1d3282a413",
                                              BLECharacteristic::PROPERTY_WRITE);
    wake->setAccessPermissions(ESP_GATT_PERM_WRITE_ENCRYPTED);
    wake->setCallbacks(&screenTest);
    service->start();
  }
public:
  TouchpadMouse() : BleMouse("S3 Touchpad", "ESP32-BLE-Touchpad", 0) {}
};
TouchpadMouse bleMouse;

constexpr int CLOCK_PIN = 4;
constexpr int DATA_PIN = 5;

static uint32_t receivedPackets = 0;
static uint32_t frameErrors = 0;
static uint32_t lostPackets = 0;
static uint32_t lostReports = 0;
static uint32_t hidDispatched = 0;
static uint32_t touchSamples[7]{};
static std::atomic<uint8_t> lastPrimary{0};
static std::atomic<uint8_t> clickpadType{0};
static std::atomic<bool> resetHid{false};
// Odd epochs block touchpad input. The startup animation starts blocked.
static std::atomic<uint32_t> touchpadEpoch{1};

static QueueHandle_t mouseEventQueue = nullptr;
static QueueHandle_t hidQueue = nullptr;
static SemaphoreHandle_t hidDispatchLock = nullptr;

struct TouchpadPacket
{
  uint64_t data;
  uint32_t epoch;
  uint32_t timeUs;
};

struct HidEvent
{
  TouchReport touch;
  uint32_t epoch;
  uint8_t shortcutButton;
};

static TouchpadPacket packetBuffer;
static int packetBytes;
static int64_t lastByte;

void IRAM_ATTR frame_error()
{
  packetBytes = 0;
  __atomic_add_fetch(&frameErrors, 1, __ATOMIC_RELAXED);
}

void IRAM_ATTR byte_received(uint8_t data)
{
  const int64_t now = esp_timer_get_time();
  if (packetBytes && now - lastByte > 4000) frame_error();
  lastByte = now;
  if (packetBytes == 3 && (data & 0xc8) != 0xc0) frame_error();
  if (packetBytes == 0)
  {
    if ((data & 0xc8) != 0x80) return;
    packetBuffer.data = 0;
    packetBuffer.epoch = touchpadEpoch.load(std::memory_order_relaxed);
  }
  packetBuffer.data |= static_cast<uint64_t>(data) << (packetBytes * 8);
  if (++packetBytes == 6)
  {
    packetBytes = 0;
    packetBuffer.timeUs = static_cast<uint32_t>(now);
    __atomic_add_fetch(&receivedPackets, 1, __ATOMIC_RELAXED);
    BaseType_t higherPriority = pdFALSE;
    if (xQueueSendFromISR(mouseEventQueue, &packetBuffer, &higherPriority) != pdPASS)
      __atomic_add_fetch(&lostPackets, 1, __ATOMIC_RELAXED);
    if (higherPriority) portYIELD_FROM_ISR();
  }
}

static void dispatch(const HidEvent &item)
{
  if (item.shortcutButton)
  {
    bleMouse.click(item.shortcutButton);
    return;
  }

  const auto &touch = item.touch;
  if (touch.hasMouseReport())
  {
    const int direction = scrollReversed() ? -1 : 1;
    if (touch.buttonsChanged && (touch.x || touch.y))
      bleMouse.moveWithButtons(touch.buttons, 0, 0, 0, 0);
    bleMouse.moveWithButtons(touch.buttons, touch.x, touch.y,
                             direction * touch.wheel, direction * touch.horizontalWheel);
  }
  if (touch.click) bleMouse.click(touch.click);
  if (touch.key) bleMouse.shortcut(touch.modifiers, touch.key);
}

static void hidTask(void *)
{
  bool connected = false;
  HidEvent item{};
  for (;;)
  {
    if (xQueueReceive(hidQueue, &item, portMAX_DELAY) != pdPASS) continue;
    xSemaphoreTake(hidDispatchLock, portMAX_DELAY);
    if (resetHid.exchange(false))
    {
      if (bleMouse.isConnected()) bleMouse.release(MOUSE_LEFT | MOUSE_RIGHT);
      xQueueReset(hidQueue);
      xSemaphoreGive(hidDispatchLock);
      continue;
    }
    if (connected != bleMouse.isConnected())
    {
      connected = bleMouse.isConnected();
      bleMouse.resetButtons();
    }
    const uint32_t epoch = touchpadEpoch.load();
    if (connected && (item.shortcutButton || (!(epoch & 1) && item.epoch == epoch)))
    {
      dispatch(item);
      __atomic_add_fetch(&hidDispatched, 1, __ATOMIC_RELAXED);
    }
    xSemaphoreGive(hidDispatchLock);
  }
}

void setTouchpadInputBlocked(bool blocked)
{
  if (hidDispatchLock) xSemaphoreTake(hidDispatchLock, portMAX_DELAY);
  const uint32_t epoch = touchpadEpoch.load();
  if (bool(epoch & 1) != blocked)
  {
    touchpadEpoch.store(epoch + 1);
    if (blocked) bleMouse.release(MOUSE_LEFT | MOUSE_RIGHT);
  }
  if (hidDispatchLock) xSemaphoreGive(hidDispatchLock);
}

static void sendReport(const HidEvent &item)
{
  if (xQueueSend(hidQueue, &item, 0) != pdPASS)
  {
    __atomic_add_fetch(&lostReports, 1, __ATOMIC_RELAXED);
    resetHid.store(true);
  }
}

static void touchpadTask(void *)
{
  setStage(DeviceStage::Touchpad, 1);
  ps2::begin(CLOCK_PIN, DATA_PIN, byte_received, frame_error);
  vTaskDelay(pdMS_TO_TICKS(350));
  int status = 0;
  uint32_t retryDelayMs = 120;
  while (status != 2)
  {
    status = ps2::reset() ? 1 : 0;
    if (status == 1) setStage(DeviceStage::Touchpad, 2);
    if (status == 1 && synaptics::init()) status = 2;
    if (status != 2)
    {
      setStage(DeviceStage::Touchpad, status == 1 ? 3 : 4);
      vTaskDelay(pdMS_TO_TICKS(retryDelayMs));
      retryDelayMs = retryDelayMs < 5000 ? retryDelayMs * 2 : 10000;
    }
  }

  TouchGestures gestures;
  gestures.configure(synaptics::units_per_mm_x, synaptics::units_per_mm_y);
  clickpadType.store(synaptics::clickpad_type, std::memory_order_relaxed);
  ps2::listen();
  setStage(DeviceStage::Touchpad, 5);
  setTouchpadReady(true);
  console.printf("TM2334 ready, PS/2 task core %d\n", xPortGetCoreID());

  TouchpadPacket received;
  uint32_t parserEpoch = touchpadEpoch.load();
  bool contactActive = false;
  bool waitForLift = false;
  for (;;)
  {
    const TickType_t wait = gestures.waitingForTap() ? pdMS_TO_TICKS(10) : portMAX_DELAY;
    const bool havePacket = xQueueReceive(mouseEventQueue, &received, wait) == pdPASS;
    const uint32_t epoch = touchpadEpoch.load();
    if (parserEpoch != epoch)
    {
      parserEpoch = epoch;
      gestures.reset();
      waitForLift = contactActive;
    }
    if (!havePacket)
    {
      const auto touch = gestures.poll(static_cast<uint32_t>(esp_timer_get_time()));
      if (!(epoch & 1) && !touch.empty()) sendReport({touch, epoch, 0});
      continue;
    }
    const TouchFrame frame = decodeTouchFrame(received.data);
    const bool primary = frame.kind == TouchPacketKind::Contact;
    if (primary)
    {
      contactActive = frame.pressure || frame.pressed;
      const unsigned switchBits = (received.data & 1) | ((received.data >> 23) & 2);
      if (switchBits) __atomic_add_fetch(&touchSamples[switchBits - 1], 1, __ATOMIC_RELAXED);
      if (frame.pressure >= 7 && frame.fingers >= 2)
        __atomic_add_fetch(&touchSamples[frame.fingers == 2 ? 3 : 4], 1, __ATOMIC_RELAXED);
      lastPrimary.store(switchBits | ((frame.pressure ? frame.fingers : 0) << 2),
                        std::memory_order_relaxed);
    }
    if (frame.kind == TouchPacketKind::ContactCount && frame.fingers >= 3)
      __atomic_add_fetch(&touchSamples[5], 1, __ATOMIC_RELAXED);
    if ((epoch & 1) || received.epoch != epoch || waitForLift)
    {
      if (primary) waitForLift = contactActive;
      continue;
    }

    const auto touch = gestures.process(frame, received.timeUs, pointerGain(),
                                        gestureShortcuts(), touchDragMode());
    if ((touch.buttons & TouchReport::Left) && (touch.x || touch.y))
      __atomic_add_fetch(&touchSamples[6], 1, __ATOMIC_RELAXED);
    if (!touch.empty()) sendReport({touch, epoch, 0});
  }
}

static void diagnosticCounters(uint8_t* out)
{
  const uint16_t counts[] = {
    uint16_t(ps2::receivedEdges()),
    uint16_t(__atomic_load_n(&receivedPackets, __ATOMIC_RELAXED)),
    uint16_t(__atomic_load_n(&frameErrors, __ATOMIC_RELAXED)),
    uint16_t(__atomic_load_n(&lostPackets, __ATOMIC_RELAXED)),
    uint16_t(__atomic_load_n(&lostReports, __ATOMIC_RELAXED)),
    uint16_t(__atomic_load_n(&hidDispatched, __ATOMIC_RELAXED))
  };
  for (unsigned i = 0; i < 6; ++i)
  {
    out[2 * i] = counts[i] & 255;
    out[2 * i + 1] = counts[i] >> 8;
  }
  out[12] = bleMouse.diagnosticStatus();
}

static void touchDiagnostics(uint8_t* out)
{
  for (unsigned i = 0; i < sizeof(touchSamples) / sizeof(touchSamples[0]); ++i)
  {
    const auto count = uint16_t(__atomic_load_n(&touchSamples[i], __ATOMIC_RELAXED));
    out[2 * i] = count & 255;
    out[2 * i + 1] = count >> 8;
  }
  out[14] = lastPrimary.load(std::memory_order_relaxed);
  out[15] = clickpadType.load(std::memory_order_relaxed) | (uint8_t(touchDragMode()) << 2);
}

void printTouchStatistics()
{
  console.printf("PS/2 packets=%lu frame_errors=%lu queue_drops=%lu HID_drops=%lu\n",
                (unsigned long)__atomic_load_n(&receivedPackets, __ATOMIC_RELAXED),
                (unsigned long)__atomic_load_n(&frameErrors, __ATOMIC_RELAXED),
                (unsigned long)__atomic_load_n(&lostPackets, __ATOMIC_RELAXED),
                (unsigned long)__atomic_load_n(&lostReports, __ATOMIC_RELAXED));
}

void setup()
{
  console.begin();
  console.println("S3 Touchpad firmware");
  // Install the GPIO interrupt dispatcher on core 1 before either task attaches.
  gpio_install_isr_service(ESP_INTR_FLAG_IRAM);
  setStage(DeviceStage::Startup, 1);
  bleMouse.begin();
  setStage(DeviceStage::Startup, 2);

  mouseEventQueue = xQueueCreate(64, sizeof(TouchpadPacket));
  hidQueue = xQueueCreate(64, sizeof(HidEvent));
  hidDispatchLock = xSemaphoreCreateMutex();
  if (!mouseEventQueue || !hidQueue || !hidDispatchLock ||
      xTaskCreatePinnedToCore(hidTask, "HID", 4096, nullptr, 4, nullptr, 0) != pdPASS ||
      xTaskCreatePinnedToCore(touchpadTask, "PS2", 4096, nullptr, 6, nullptr, 1) != pdPASS)
    console.println("Could not start PS/2 and HID tasks");
  startDeviceUi(bleMouse);
  setStage(DeviceStage::Startup, 3);
}

void loop()
{
  vTaskDelete(nullptr);
}

void sendDeviceShortcut(uint8_t button)
{
  if (!hidQueue || !bleMouse.isConnected()) return;
  HidEvent item{};
  item.shortcutButton = button;
  sendReport(item);
}
