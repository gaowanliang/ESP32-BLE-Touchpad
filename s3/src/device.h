#pragma once
#include <Arduino.h>

class BleMouse;
enum class TouchDragMode : uint8_t;

void startDeviceUi(BleMouse &mouse);
void setTouchpadReady(bool ready);
bool scrollReversed();
bool gestureShortcuts();
TouchDragMode touchDragMode();
float pointerGain();
void printTouchStatistics();
void sendDeviceShortcut(uint8_t button);
void setTouchpadInputBlocked(bool blocked);

enum class DeviceStage : uint8_t { Startup, Ui, Touchpad };
void setStage(DeviceStage field, uint8_t value);
void readStages(uint8_t (&snapshot)[3]);
void requestScreenTest();
void readUiDiagnostics(uint8_t (&payload)[20]);
constexpr size_t deviceDiagnosticsSize = 56;
void readDeviceDiagnostics(uint8_t (&payload)[deviceDiagnosticsSize]);
