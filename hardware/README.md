# ESP32-S3 hardware

English · [简体中文](README.zh-CN.md)

![ESP32-S3 Touchpad wiring diagram](wiring/s3-wiring.en.png)

[Editable SVG](wiring/s3-wiring.en.svg) · [Enclosure and assembly](enclosure/README.md) · [Firmware and controls](../s3/README.md)

Identify each connection by the module's silkscreen or pin documentation. SuperMini boards vary in pad layout and charging circuit. On the prototype TM2334, FPC pins 1 to 4 are +3VS, CLK, DATA and GND. Confirm Pin 1 on your module. The MSP0961 pins labeled SCL and SDA carry SPI SCK and MOSI.

## Parts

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

## Assembly order

<p align="center">
  <a href="../assets/3.jpeg"><img src="../assets/3.jpeg" alt="Opened prototype showing the battery, controller, switches and hand wiring" width="400"></a>
</p>

<p align="center"><em>Prototype with the cover lifted. Leave service slack in the display and battery leads.</em></p>

1. Flash the controller over USB and check BLE and serial. Power down before adding the display and touchpad. After powering up, check the 3V3 and GND rails, then check the display colors, orientation and edges.
2. Wire A and B, then test short and long presses. A four-pin tactile switch has two contact groups. Use one terminal from each group, with one connected to GPIO and the other to ground. New builds can leave the former C input, GPIO13, unconnected.
3. Disconnect USB before attaching the battery, switch and divider. Battery negative goes to B− and common ground. Switch ON connects the battery to the charger. With the switch OFF, USB can still power the controller. Verify that your board's charge IC, polarity, charge current and regulator capacity suit the battery and modules.
4. The divider gives `V_BAT ≈ V_ADC × 3.2`. Calibrate the ADC reading against a battery-terminal measurement. The board's hardware handles charge termination and overcharge protection.
5. Enclose the unit after the electronics work. Check button return, keep wires clear of moving parts, and allow space around the battery. Nominal CAD thickness is 9.20 mm. Confirm it on the print.

GPIO8 drives the MSP0961 backlight control input. Verify the BLK circuit and current before substituting another display module. [MSP0961 documentation](https://www.lcdwiki.com/zh/0.96inch_IPS_Module) · [Module schematic](https://www.lcdwiki.com/res/MSP0961/0.96inch_IPS_Schematic.pdf)

The stock firmware detects a computer's USB data frames for the charging animation. Automatic detection with a wall adapter or power bank requires a separate 3.3 V logic-level VBUS sense signal and the firmware's `TOUCHPAD_VBUS_SENSE_GPIO` option. Use a common ground and a sense circuit that distinguishes USB VBUS from battery backfeed. Keep USB 5 V off all ESP32-S3 GPIOs. [Espressif VBUS sensing documentation](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/peripherals/usb_device.html)

[Enclosure and hardware wiring license](LICENSE).
