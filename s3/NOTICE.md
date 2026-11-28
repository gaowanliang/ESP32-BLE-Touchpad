# Credits and licenses / 致谢与许可证

- The original ESP32 project and S3 firmware use the project's [MIT license](../LICENSE). The S3 BLE transport uses Arduino-ESP32's BLE APIs, with a wire-compatible HID report map and the S3 host-selection implementation in this repository.
- 原 ESP32 项目和 S3 固件沿用项目的 [MIT 许可证](../LICENSE)。S3 蓝牙实现使用 Arduino-ESP32 BLE 接口，并保留原型的 HID 报告格式和多主机选择功能。
- The TM2334 protocol port builds on the [original project](https://github.com/gaowanliang/ESP32-BLE-Touchpad) and protocol research from [synaptics_touchpad](https://github.com/delingren/synaptics_touchpad). The [Linux Synaptics driver](https://github.com/torvalds/linux/blob/master/drivers/input/mouse/synaptics.c) provides protocol reference for extended coordinates and contact counts.
- TM2334 协议移植基于[原项目](https://github.com/gaowanliang/ESP32-BLE-Touchpad)与 [synaptics_touchpad](https://github.com/delingren/synaptics_touchpad) 的协议记录。扩展坐标及触点数可参考 [Linux Synaptics 驱动](https://github.com/torvalds/linux/blob/master/drivers/input/mouse/synaptics.c)。
- The [MSP0961 manufacturer documentation](https://www.lcdwiki.com/zh/0.96inch_IPS_Module) describes the module and register settings. Adafruit libraries and Arduino-ESP32 are installed through PlatformIO under their respective licenses.
- [MSP0961 厂家资料](https://www.lcdwiki.com/zh/0.96inch_IPS_Module)提供模组信息和寄存器配置。Adafruit 库及 Arduino-ESP32 由 PlatformIO 按各自许可证安装。
- This version uses a project-drawn mascot in the TFT UI and USB console. The enclosure, parametric CAD and wiring art are under the [hardware MIT license](../hardware/LICENSE). Manufacturer component models are separate inputs for optional assembly generation.
- 本版 TFT 和网页使用项目自绘像素形象。外壳、参数 CAD 和接线图采用[硬件目录的 MIT 许可证](../hardware/LICENSE)。可选整机装配所用的元件参考模型由使用者另行提供。
