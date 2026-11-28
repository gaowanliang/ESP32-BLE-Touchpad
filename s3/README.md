# ESP32-S3 SuperMini firmware

English · [简体中文](README.zh-CN.md)

TM2334 touch input over PS/2, with a BLE HID mouse and keyboard and a BLE Battery Service. Reception, HID dispatch and the display run in separate tasks. Input supports tapping, tap dragging, mechanical drag, two-finger scrolling and gestures. The touchpad pauses while the screen is lit. Lift all fingers after the screen turns off to resume input.

[Wiring, parts and assembly](../hardware/README.md) · [Enclosure files](../hardware/enclosure/README.md)

## Build and flash

With PlatformIO installed, run from the repository root:

~~~powershell
pio run -d s3 -e s3-supermini
pio run -d s3 -e s3-supermini -t upload --upload-port COM5
~~~

Replace `COM5` with the device's port. The standard upload uses the project's partition configuration. When preserving an existing flash image, verify the flash size, partition table and boot slot before choosing a write address. The USB serial rate is 115200.

## Buttons

| Page | A short | A hold | B short | B hold |
| --- | --- | --- | --- | --- |
| Status | Show status or USB power animation | Settings | Configured shortcut | Bluetooth host list |
| Settings | Open or save | Return to status | Next | Previous |
| Bluetooth list | Select a host or add a new one | Return to status | Next | Previous |
| Bluetooth wait | Cancel | Return to status | — | — |

For initial pairing, select **Add device**, then add **S3 Touchpad** in the host's Bluetooth settings. Pairing keeps the countdown visible for up to 90 seconds. The result stays on screen for about four seconds. Saved hosts are identified by the last four digits of their BLE address. After selecting a host, allow it to initiate the connection or choose Connect in its Bluetooth settings. The previous selection is restored if the host fails to connect within 20 seconds. The firmware stores up to 15 bonds and controls one host at a time.

Settings include sensitivity, scroll direction, gestures, brightness, the B shortcut, drag mode and bond removal. The default tap drag is tap and lift, then touch down nearby and slide. **Drag mode** can also select three-finger drag or mechanical press only.

## USB web console

~~~powershell
python -m pip install -r s3/web/requirements.txt
python s3/web/serve.py
~~~

Open the [local console](http://127.0.0.1:8765/), select the serial port and connect. Send `t` to wake the screen, `s` for the raw status frame or `?` for readable diagnostics. [Console guide](web/README.md)

## Board options

Add `-D` values to `build_flags` in `platformio.ini`.

| Macro | Default | Use |
| --- | ---: | --- |
| `TOUCHPAD_TFT_ROTATION` | 1 | Landscape orientation. Use 3 for reversed mounting |
| `TOUCHPAD_TFT_X_OFFSET` / `TOUCHPAD_TFT_Y_OFFSET` | 0 / 24 | Display offsets verified on the prototype MSP0961 |
| `TOUCHPAD_TFT_INVERT` | 0 | Display color polarity |
| `TOUCHPAD_BLK_DIRECT` | 1 | Control MSP0961 backlight via GPIO8 |
| `TOUCHPAD_BATTERY_CAL_PERCENT` | 100 | ADC voltage scale calibration |
| `TOUCHPAD_VBUS_SENSE_GPIO` | -1 | Optional external VBUS sense input |

## Verification

~~~powershell
g++ -std=c++11 -Wall -Wextra -Is3/src s3/src/touch_gestures.cpp s3/test/host/gesture_tests.cpp -o gesture-tests
.\gesture-tests
~~~

The prototype was checked with Windows for automatic reconnection, pointer movement, taps, tap drag, two-finger scrolling, A/B menus, bond retention after canceling the pairing window, and suppression of touch while the display is lit. Two-host switching, actual charge current, battery life and compatibility with other systems await hardware validation.

[Credits and licenses](NOTICE.md).
