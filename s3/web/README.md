# S3 Touchpad USB console

English · [简体中文](README.zh-CN.md)

From this directory, install pyserial and start the localhost server.

~~~powershell
python -m pip install -r requirements.txt
python serve.py
~~~

Open [http://127.0.0.1:8765/](http://127.0.0.1:8765/) and connect the touchpad with a USB data cable. Select its serial port, then click **连接 USB** (Connect USB). Closing the server stops the console. Use `python serve.py --port 8766` to change the port if needed.

- The console polls battery estimate, power, screen, touchpad, settings and transport counters every two seconds while its tab is visible.
- Use the send box for UTF-8 or space-separated HEX. The firmware takes single-byte commands. `t` (hex `74`) wakes the screen, `s` returns the `S3_STATUS` frame, and `?` returns readable diagnostics.
- **扫描串口** rescans ports and **断开 USB** releases the connection before flashing. If the port is busy, close any serial monitor using it.

The serial baud rate is 115200. `S3_STATUS` encodes a 56-byte status frame as hex. Field offsets and payload limits are in [protocol.mjs](protocol.mjs).
