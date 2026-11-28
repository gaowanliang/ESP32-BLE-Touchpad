#include "DeviceConsole.h"
#include <HWCDC.h>

DeviceConsole console;

void DeviceConsole::begin() {
    USBSerial.setRxBufferSize(256);
    USBSerial.setTxBufferSize(1024);
    USBSerial.begin(115200);
    USBSerial.setTxTimeoutMs(10);
}

int DeviceConsole::read() {
    return USBSerial.read();
}

size_t DeviceConsole::write(uint8_t value) { return write(&value, 1); }
size_t DeviceConsole::write(const uint8_t* data, size_t size) {
    return USBSerial.write(data, size);
}
