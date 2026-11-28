from threading import Lock
from time import monotonic

import serial
from serial.tools import list_ports


def touchpad_ports():
    return sorted(port.device for port in list_ports.comports()
                  if (port.vid, port.pid) == (0x303A, 0x1001))


class UsbConsole:
    def __init__(self):
        self.lock = Lock()
        self.port = None

    def devices(self):
        with self.lock:
            return {"ports": touchpad_ports(), "connected": self.port.port if self.port else None}

    def _close(self):
        if self.port:
            port, self.port = self.port, None
            port.close()

    def disconnect(self):
        with self.lock:
            self._close()

    def _require_port(self):
        if not self.port:
            raise ConnectionError("请先连接 USB 串口。")
        return self.port

    def _snapshot(self):
        port = self._require_port()
        port.reset_input_buffer()
        port.write(b"s")
        deadline = monotonic() + 2.4
        buffer = bytearray()
        while monotonic() < deadline:
            buffer.extend(port.read(port.in_waiting or 1))
            while b"\n" in buffer:
                line, _, remaining = buffer.partition(b"\n")
                buffer = bytearray(remaining)
                marker = b"S3_STATUS "
                start = line.find(marker)
                if start < 0:
                    continue
                value = line[start + len(marker):].strip()
                if len(value) != 112:
                    continue
                try:
                    frame = bytes.fromhex(value.decode("ascii"))
                except (ValueError, UnicodeError):
                    continue
                if len(frame) == 56:
                    return {"port": port.port, "frame": frame.hex()}
            if len(buffer) > 4096:
                del buffer[:-128]
        raise TimeoutError("未收到状态包。请确认已烧录 USB 控制台固件，设备已启动。")

    def connect(self, name):
        with self.lock:
            if name not in touchpad_ports():
                raise ConnectionError("未找到该 ESP32-S3 USB 串口。")
            if self.port:
                if self.port.port != name:
                    raise ConnectionError("请先断开当前串口。")
                return self._snapshot()
            port = serial.Serial(baudrate=115200, timeout=0.08, write_timeout=0.8)
            port.port = name
            port.dtr = True
            port.rts = False
            self.port = port
            try:
                port.open()
                return self._snapshot()
            except OSError:
                self._close()
                raise

    def status(self):
        with self.lock:
            try:
                return self._snapshot()
            except serial.SerialException:
                self._close()
                raise

    def send(self, payload):
        with self.lock:
            port = self._require_port()
            try:
                port.reset_input_buffer()
                written = port.write(payload)
                deadline = monotonic() + 1.05
                response = bytearray()
                while monotonic() < deadline and len(response) < 2048:
                    chunk = port.read(min(port.in_waiting or 1, 2048 - len(response)))
                    if response and not chunk:
                        break
                    response.extend(chunk)
                return {"written": written, "response": response.decode("utf-8", errors="replace").strip()}
            except serial.SerialException:
                self._close()
                raise
