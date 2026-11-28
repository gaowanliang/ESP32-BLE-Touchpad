English · [简体中文](README.zh-CN.md)

# ESP32-BLE-Touchpad

A slim Bluetooth touchpad built around the ESP32-S3 SuperMini and Synaptics TM2334, with a color status display, two buttons, a rechargeable battery, quick Bluetooth host selection and a 3D-printable enclosure.

## Motivation

I bought a used TM2334 touchpad pulled from a Lenovo S41 laptop on Taobao for 16 yuan, including shipping. I wanted to turn it into a Bluetooth touchpad for a phone or computer. The TM2334 is a clickpad with a pressable surface, so I needed electronics to translate its input into left and right mouse clicks. The earlier build with a regular ESP32 was bulkier than I wanted. Seeing how small the ESP32-S3 SuperMini was made me revisit the project. The AI tools I had back then were also less capable. This time I could let AI handle much of the work.

Many laptop touchpads of that generation, including this Synaptics unit, used PS/2. In basic mouse mode they report pointer movement and clicks. The firmware reads the touchpad's extended reports to implement the multitouch gestures I wanted.

## Prototype demo

<p align="center">
  <a href="assets/demo.mp4"><img src="assets/demo-preview.webp" alt="Animated preview of the touchpad demo" width="560"></a>
</p>

<p align="center"><a href="assets/demo.mp4">Open the full demo with sound (39 seconds · MP4)</a></p>

<p align="center">
  <a href="assets/1.jpg"><img src="assets/1.jpg" alt="Front touch surface" width="240"></a>
  <a href="assets/2.jpg"><img src="assets/2.jpg" alt="Rear cover with the status screen and buttons" width="240"></a>
</p>

<p align="center"><em>The touch surface is on the left. The rear cover, display and buttons are on the right.</em></p>

## Feature checklist

### Touch input

- [x] Pointer movement with speed-dependent sensitivity and palm rejection.
- [x] Single-, two- and three-finger taps for left, right and middle click.
- [x] Tap drag and mechanical press drag for selecting text and moving windows.
- [x] Two-finger vertical and horizontal scrolling with axis lock.
- [x] Pinch-to-zoom shortcuts, three-finger swipe shortcuts and an optional three-finger drag mode.

### Device

- [x] BLE HID mouse and keyboard, saved pairing, reconnection and host selection. Adding multiple hosts and switching between them have been tested on the prototype.
- [x] Color status display, A/B settings menu, persistent settings and touch suppression while the display is on.
- [x] Battery operation, USB-C charging and battery level reporting over BLE.
- [x] Local USB status and command console.
- [x] Printable case, editable CAD and wiring diagram.

### To verify on hardware

- [ ] Verify optional three-finger drag on the TM2334 and test pointer, scrolling and pairing on macOS and Linux.
- [ ] Verify wall-adapter and power-bank detection with the optional VBUS input.
- [ ] Measure charge current, idle current and battery life.

## Wiring and parts

**Use these PS/2 pins for the S3 build. Connect TM2334 CLK to GPIO4 and DATA to GPIO5.** Use the silkscreen to locate the physical pads. See the TM2334 pinout below for the connector and test pads. MSP0961 SCL and SDA are SPI SCK and MOSI.

![ESP32-S3 slim Bluetooth touchpad wiring diagram](hardware/wiring/s3-wiring.en.png)

[Editable wiring diagram (SVG)](hardware/wiring/s3-wiring.en.svg)

| Module | ESP32-S3 SuperMini pins |
| --- | --- |
| TM2334 PS/2 | CLK → **GPIO4**, DATA → **GPIO5** |
| MSP0961 SPI | SCL → GPIO12, SDA → GPIO11, CS → GPIO10, DC → GPIO6, RES → GPIO7, BLK → GPIO8 |
| Buttons | A → GPIO2, B → GPIO9. Press to ground. GPIO13 is the third mechanical position and can be left open |
| Battery sense | GPIO1 connects to the 220 kΩ / 100 kΩ divider midpoint, bypassed to ground by 100 nF |
| Power | TFT VCC and TM2334 +3VS connect to 3V3. All modules share ground |

### Identifying the TM2334

The prototype uses a **Lenovo S41 donor touchpad**. Look for `Lenovo S41 TM2334 touchpad` or PCB number `920-002382-01`, and ask for a back-side photo to confirm the layout. The board shown here is **920-002382-01 Rev A**, with its original mechanical **SW1** click switch. This board uses **3.3 V PS/2**. The firmware reads its coordinates, contacts and click input through two SuperMini GPIOs.

[![TM2334 PCB blueprint with the test pads, right-side ground strip and J1 pinout](assets/tm2334-blueprint.webp)](assets/tm2334-blueprint.webp)

[![Annotated TM2334 PCB photo with the test pads, FPC connector and right-side ground strip](assets/tm2334-pinout-photo.webp)](assets/tm2334-pinout-photo.webp)

*Click the photo to view it at 4096 × 3072.*

Use either a six-conductor, 1.0 mm-pitch FPC cable on **J1** or solder wires to the corresponding test pads. With the **back of the PCB facing up** as shown, **Pin 1 is at the far right of J1**. For another board, compare the silkscreen and layout, then check continuity with power disconnected. [Original teardown and PS/2 notes](https://gwliang.com/en/posts/esp32-touchpad/)

| Signal | Test pad | J1 | ESP32-S3 SuperMini |
| --- | --- | --- | --- |
| VCC | **T22** | 1 | **3V3** |
| PS/2 CLK | **T6** | 2 | **GPIO4** |
| PS/2 DATA | **T8** | 3 | **GPIO5** |
| GND | **T23** (square pad) or the **long strip on the right side** | 4 | **GND** |
| SMB CLK | — | 5 | Leave unconnected |
| SMB DATA | — | 6 | Leave unconnected |

### Parts

| Qty. | Part | Specification |
| ---: | --- | --- |
| 1 | Controller | ESP32-S3 SuperMini with USB-C and a single-cell charger. The prototype has 4 MB of flash |
| 1 | Touchpad | Synaptics TM2334, 3.3 V PS/2, with its original touch surface and mechanical click |
| 1 | Display | MSP0961, 0.96-inch IPS, ST7735S, 80 × 160, eight-pin SPI, without headers |
| 1 | Battery | Protected 423450, single-cell 3.7 V nominal, 800 mAh. Prototype pack with protection board is approximately 51 × 34 × 4.2 mm |
| 2 | Tactile switches | 6 × 6 × 2.5 mm for A and B. The case also has a location for the former C button |
| 1 | Power switch | SPDT. Battery positive goes to common, one throw to B+, and the other is left open |
| 1 each | ADC divider | 220 kΩ, 100 kΩ and 100 nF. Connect the divider after the switch |
| 2 if needed | PS/2 pull-ups | Separate 4.7 kΩ resistors from CLK and DATA to 3V3 if the module lacks suitable pull-ups |
| 4 | Cover screws | M2 × 4, 90° countersunk, 4 mm overall length including the head |
| As needed | Assembly supplies | Thin insulated wire, thin insulating pad and removable battery tape |

## Build and flash

With PlatformIO installed, run the following commands from the repository root.

~~~powershell
pio run -d s3 -e s3-supermini
pio run -d s3 -e s3-supermini -t upload --upload-port COM5
~~~

Replace `COM5` with the device's port. The standard upload uses the project's partition configuration. When preserving an existing flash image, verify the flash size, partition table and boot slot before choosing a write address. The USB serial rate is 115200.

## Enclosure and assembly

The four-screw case measures **106.62 × 71.67 × 9.20 mm**, or 72.37 mm wide including the slider. The shell has three mechanical button positions. The firmware uses A and B.

MakerWorld print files are available on the [international site](https://makerworld.com/en/models/3701928-bluetooth-touchpad-case) and the [mainland China site](https://makerworld.com.cn/zh/models/3354208-lan-ya-hong-mo-ban-wai-ke).

[Frame STL](hardware/enclosure/Case_frame.stl) · [Cover STL](hardware/enclosure/Service_cover.stl) · [Frame STEP](hardware/enclosure/Case_frame.step) · [Cover STEP](hardware/enclosure/Service_cover.step) · [Display DXF](hardware/enclosure/LCD_Window.dxf) · [CadQuery source](hardware/enclosure/tm2334_case.py) · [CAD preview](hardware/enclosure/preview.jpg)

### Assembly order

<p align="center">
  <a href="assets/3.jpeg"><img src="assets/3.jpeg" alt="Opened prototype showing the battery, controller, switches and hand wiring" width="400"></a>
</p>

<p align="center"><em>Prototype with the cover lifted. Leave service slack in the display and battery leads.</em></p>

1. Flash the controller over USB and check BLE and serial. Power down before adding the display and touchpad. After powering up, check the 3V3 and GND rails, then check the display colors, orientation and edges.
2. Wire A and B, then test short and long presses. A four-pin tactile switch has two contact groups. Use one terminal from each group, with one connected to GPIO and the other to ground. New builds can leave the former C input, GPIO13, unconnected.
3. Disconnect USB before attaching the battery, switch and divider. Battery negative goes to B− and common ground. Switch ON connects the battery to the charger. With the switch OFF, USB can still power the controller. Verify that your board's charge IC, polarity, charge current and regulator capacity suit the battery and modules.
4. The divider gives `V_BAT ≈ V_ADC × 3.2`. Calibrate the ADC reading against a battery-terminal measurement. The prototype firmware displays 100% at an estimated 4.248 V. The board's hardware handles charge termination and overcharge protection.
5. Enclose the unit after the electronics work. Check button return, keep wires clear of moving parts, and allow space around the battery. Nominal CAD thickness is 9.20 mm. Confirm it on the print.

GPIO8 drives the MSP0961 backlight control input. Verify the BLK circuit and current before substituting another display module. [MSP0961 documentation](https://www.lcdwiki.com/zh/0.96inch_IPS_Module) · [Module schematic](https://www.lcdwiki.com/res/MSP0961/0.96inch_IPS_Schematic.pdf)

The stock firmware detects a computer's USB data frames for the charging animation. Automatic detection with a wall adapter or power bank requires a separate 3.3 V logic-level VBUS sense signal and the firmware's `TOUCHPAD_VBUS_SENSE_GPIO` option. Use a common ground and a sense circuit that distinguishes USB VBUS from battery backfeed. Keep USB 5 V off all ESP32-S3 GPIOs. [Espressif VBUS sensing documentation](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/peripherals/usb_device.html)

### Print and assemble

1. Import the STLs in millimeters. As a starting point, use PETG, a 0.4 nozzle and about 0.16 layer height. Support the flexures, switch seats and upper USB-C cutout locally. Clear the slots and test spring return. Tap and clean the four blind holes before fitting electronics.
2. Fit the touchpad and place thin tape at the two rear locators and front support islands. Leave the perimeter gap free. Route wires from the S3 rear pads through the central opening. Seat the board with the USB-C face in the lower cutout and use an insulating pad at the retaining post.
3. Install the power slider and tactile switches. Keep wires out of the plunger paths and stops. Drop the display into the inner side of the cover with the flex toward the left. Use removable insulating tape and adjust it until the display face sits flush.
4. Fix the battery to the cover with removable tape. Leave enough slack to lift the cover straight up. Seat all four screws, then tighten them lightly in a diagonal pattern.
5. Test the mechanical click. Use thin PET shims under the stop in about 0.05 increments if the click gap needs adjustment. Check that A and B trigger before the stops and return freely when released.

CAD checks confirmed closed solids, watertight STLs and mechanical clearances. Check actual switch travel, solder and wire height, battery dimensions, USB-C plug fit and BLE range on the print.

<details>
<summary>Mechanical dimensions and clearances</summary>

| Area | Nominal configuration in millimeters |
| --- | --- |
| Mechanical click | Rear tabs locate the touchpad. Two integral front flexures support it. The front moves toward a post on the cover, with a 0.10 static gap and about 0.39 travel to the stops |
| Cover buttons | 6 × 6 × 2.50 switches on separate seats, 18 center spacing. Flush cantilever leaves are 4.0 wide, with a 0.64 slot, 0.87 thin section, 0.18 plunger gap and an individual stop |
| Power slider | Fit based on an 8.8 × 4.5 body and a 4.0 slider. The tip extends 0.70 beyond the sidewall. The model accommodates 1.7 travel in each direction |
| USB-C | Outer aperture 8.75 × 3.10, R1.15. Inner clearance 9.54 × 3.76. The connector face sits 0.49 inboard, and the cover supplies the upper edge of the port cutout |
| S3 underside | Mounting surfaces are raised by 0.74. Static board-to-pad gap is 1.52, with about 1.15 minimum at the click stop. The wire route to the center accepts a 2.5 × 1.0 envelope |
| S3 locating features | A 4.30 × 3.90 rounded post faces the processor with a 0.15 gap. Fit an approximately 0.20 thin insulating pad. The 1.45 × 2.85 board-end stop leaves 0.10 along the USB-C axis |
| Battery | Nominal protected pack 51 × 34 × 4.2. The thinnest clearance toward the touchpad is about 1.6. Route from the protection-board end into the center |
| Display | 30.00 × 24.04 PCB. Four Ø2.0 holes are spaced 24.80 × 18.80. The 28.40 × 13.50 panel and left flex-tail envelope fit a 28.80 × 13.90 window. Screen face to PCB back is 3.00 on the prototype |
| Display back | Rear parts and the cable are modeled with up to 1.50 protrusion. Check the actual board before assembly |
| Antenna | The antenna faces the open center, away from the screen and battery in plan view. The touchpad overlaps it vertically, so range needs an assembled test |
| Cover fasteners | Use four 90° M2 × 4 countersunk screws. Cover has Ø2.30 holes. Each frame pilot is Ø1.65 × 3.55 for an M2 × 0.4 thread. Nominal head recess is 0.17 and engagement is 2.82 |

</details>

<details>
<summary>Regenerate from the parametric source</summary>

Run from the repository root. CadQuery 2.8.0 can export the two case parts and the display DXF directly.

~~~powershell
python -m pip install cadquery==2.8.0
python hardware/enclosure/tm2334_case.py --out export
~~~

To generate a full assembly with third-party component envelopes, provide your own compatible TM2334 and SuperMini STEP references together.

~~~powershell
python hardware/enclosure/tm2334_case.py --touch path/to/tm2334.step --esp path/to/supermini.step --out export
~~~

</details>

## Buttons and Bluetooth

PS/2 reception, HID dispatch and the display run in separate tasks. Touch input pauses while the screen is lit. If a finger remains on the surface after it turns off, lift the finger before resuming.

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

Open the [local console](http://127.0.0.1:8765/), select the serial port and connect. Send `t` to wake the screen, `s` for the raw status frame or `?` for readable diagnostics.

The console refreshes every two seconds while visible and accepts UTF-8 and HEX. Use `python s3/web/serve.py --port 8766` if the port is busy. Disconnect serial before flashing. `S3_STATUS` is a 56-byte status frame encoded as hex.

## Configuration and verification

Add `-D` values to `build_flags` in `s3/platformio.ini`.

| Macro | Default | Use |
| --- | ---: | --- |
| `TOUCHPAD_TFT_ROTATION` | 1 | Landscape orientation. Use 3 for reversed mounting |
| `TOUCHPAD_TFT_X_OFFSET` / `TOUCHPAD_TFT_Y_OFFSET` | 0 / 24 | Display offsets verified on the prototype MSP0961 |
| `TOUCHPAD_TFT_INVERT` | 0 | Display color polarity |
| `TOUCHPAD_BLK_DIRECT` | 1 | Control MSP0961 backlight via GPIO8 |
| `TOUCHPAD_BATTERY_CAL_PERCENT` | 100 | ADC voltage scale calibration |
| `TOUCHPAD_VBUS_SENSE_GPIO` | -1 | Optional external VBUS sense input |

### Gesture regression test

~~~powershell
g++ -std=c++11 -Wall -Wextra -Is3/src s3/src/touch_gestures.cpp s3/test/host/gesture_tests.cpp -o gesture-tests
.\gesture-tests
~~~

The prototype was checked with Windows for automatic reconnection, pointer movement, taps, tap drag, two-finger scrolling, A/B menus, bond retention after canceling the pairing window, and suppression of touch while the display is lit. Adding multiple Bluetooth hosts and switching between paired hosts were also tested on the prototype. Actual charge current, battery life and compatibility with other systems await hardware validation.

## Credits and licenses

Firmware is provided under the [MIT license](LICENSE). The enclosure and wiring art use the [hardware MIT license](hardware/LICENSE). See [credits](s3/NOTICE.md) for component documentation and dependency attribution.
