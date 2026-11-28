# ESP32-S3 版硬件

[English](README.md) · 简体中文

![ESP32-S3 触摸板接线示意图](wiring/s3-wiring.png)

[可编辑 SVG](wiring/s3-wiring.svg) · [外壳、STL 与装配步骤](enclosure/README.zh-CN.md) · [固件与操作](../s3/README.zh-CN.md)

图按模块丝印和 GPIO 名称连接。不同 SuperMini 的板型、焊盘位置和板载充电电路可能不同，先核对实物。TM2334 首样的 FPC 1／2／3／4 分别为 +3VS／CLK／DATA／GND，以实际模组的 Pin 1 标记为准。MSP0961 丝印的 SCL／SDA 在这里对应 SPI SCK／MOSI。

## 物料

| 数量 | 部件 | 规格及用途 |
| ---: | --- | --- |
| 1 | 主控 | ESP32-S3 SuperMini，USB-C、单节电池充电电路，首样为 4 MB Flash |
| 1 | 触摸板 | Synaptics TM2334，3.3 V PS/2，保留原触摸面和机械点击 |
| 1 | 显示屏 | MSP0961，0.96 英寸 IPS，ST7735S，80 × 160，8 针 SPI，无排针 |
| 1 | 电池 | 423450，单节 3.7 V 标称、800 mAh，带保护板，首样含保护板约 51 × 34 × 4.2 mm |
| 2 | 轻触开关 | 6 × 6 × 2.5 mm，A 和 B。外壳另有原 C 键位置 |
| 1 | 电源开关 | 三脚两档 SPDT，公共端接电池正极，一个档接 B+，另一档悬空 |
| 各 1 | 电量采样 | 220 kΩ、100 kΩ 和 100 nF。分压接开关后的 B+ |
| 按需 2 | PS/2 上拉 | 4.7 kΩ。CLK 和 DATA 缺少合适的上拉时分别接到 3V3 |
| 4 | 后盖螺钉 | M2 × 4，90° 沉头，含头总长 4 mm |
| 按需 | 装配耗材 | 细绝缘导线、薄绝缘软垫、可拆的电池固定胶条 |

## 装配顺序

<p align="center">
  <a href="../assets/3.jpeg"><img src="../assets/3.jpeg" alt="实物开盖后可见电池、主控、轻触开关和手焊线束" width="400"></a>
</p>

<p align="center"><em>开盖实物参考。电池和屏幕引线留有拆盖余量。</em></p>

1. 先用 USB 给主控烧录，确认蓝牙广播和串口，再断电接屏幕与触摸板。第一次上电先检查 3V3 和 GND，确认 TFT 颜色、方向和四边完整。
2. 接 A、B，并测试短按和长按。四脚轻触开关从两个不同的触点组各接一脚，一脚接 GPIO，另一脚接 GND。GPIO13 是原 C 键位置，这版固件停用，复刻时可空着。
3. 断开 USB 后接电池、拨动开关及分压。电池负极接 B−／GND，USB 与电池正极经板载充电电路相连。开机档接通电池才能充电。关机档断开电池，USB 仍可供电。确认充电芯片、极性、充电电流及 3.3 V 稳压器负载能力与所用电池和模块匹配。
4. 分压应满足 `V_BAT ≈ V_ADC × 3.2`。用实测电池端电压校准 ADC。固件有电量显示曲线，充电终止和过充保护由硬件负责。
5. 正常使用后再装壳。检查轻触开关可以回弹、线束避开舌片及触摸板活动面，电池与盖板留有装配空间。CAD 名义厚度为 9.20 mm，以打印实物为准。

MSP0961 的 BLK 接到模组板载背光控制输入。其他屏幕模组须核对 BLK 电路和电流，再决定 GPIO8 的驱动接法。[MSP0961 模组资料](https://www.lcdwiki.com/zh/0.96inch_IPS_Module) · [厂家原理图](https://www.lcdwiki.com/res/MSP0961/0.96inch_IPS_Schematic.pdf)

默认充电动画可从电脑 USB 数据帧检测外部供电。墙插和充电宝要自动触发动画时，需另外接入 3.3 V 逻辑级 VBUS 检测信号，共地，并设置固件的 `TOUCHPAD_VBUS_SENSE_GPIO`。检测电路须区分 USB VBUS 与电池回灌。USB 5 V 禁止直接接到 ESP32-S3 GPIO。[Espressif VBUS 检测说明](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/peripherals/usb_device.html)

[外壳及接线图许可证](LICENSE)。
