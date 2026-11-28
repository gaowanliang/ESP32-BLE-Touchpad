# ESP32-S3 SuperMini 固件

[English](README.md) · 简体中文

TM2334 蓝牙触摸板，使用 BLE HID 鼠标、键盘和电量服务。触摸数据接收、HID 上报及屏幕界面分别调度。支持轻点、拖选、机械按住拖动、双指滚动和手势。屏幕亮起期间暂停触摸输入，熄屏后如仍有接触，抬手再继续。

[硬件接线图、物料与装配](../hardware/README.zh-CN.md) · [外壳打印文件](../hardware/enclosure/README.zh-CN.md)

## 编译与烧录

使用 PlatformIO。在仓库根目录运行：

~~~powershell
pio run -d s3 -e s3-supermini
pio run -d s3 -e s3-supermini -t upload --upload-port COM5
~~~

将 `COM5` 换成系统识别的端口。标准烧录适用于使用本项目分区配置的板子。已有其他固件且需要保留时，先核对实际 Flash 大小、分区表和启动分区，再选择写入地址。USB 串口为 115200。

## 按键

| 场景 | A 短按 | A 长按 | B 短按 | B 长按 |
| --- | --- | --- | --- | --- |
| 状态页 | 查看状态，USB 供电时可查看供电动画 | 打开设置 | 可配置快捷功能 | 打开蓝牙设备列表 |
| 设置 | 进入或保存 | 回到状态页 | 下一项 | 上一项 |
| 蓝牙列表 | 确认设备或添加设备 | 回到状态页 | 下一项 | 上一项 |
| 蓝牙等待 | 取消 | 返回状态页 | — | — |

首配时从蓝牙列表选 **Add device**，在主机设置中添加 **S3 Touchpad**。配对窗口与倒计时亮屏最多 90 秒，完成或取消后显示结果约 4 秒。已配对主机按地址末四位区分。选择主机后等待它发起重连，必要时在该主机的设置中点连接。等待 20 秒无结果时恢复原来的选择。最多保留 15 条配对记录，同时控制一台主机。

设置包含灵敏度、滚动方向、手势、亮度、B 键功能、拖动模式和清除配对。默认单指拖选操作为轻点抬手后在原位置附近再落指滑动。可通过 **Drag mode** 改用三指或机械按压。

## USB 网页控制台

~~~powershell
python -m pip install -r s3/web/requirements.txt
python s3/web/serve.py
~~~

打开 [本机控制台](http://127.0.0.1:8765/)，连接对应串口，读取状态或发送数据。`t` 唤醒屏幕，`s` 读取原始诊断，`?` 读取文字诊断。[控制台说明](web/README.zh-CN.md)

## 板型选项

可在 `platformio.ini` 的 `build_flags` 加入对应的 `-D` 宏。

| 宏 | 默认值 | 用途 |
| --- | ---: | --- |
| `TOUCHPAD_TFT_ROTATION` | 1 | 横屏朝向，倒转安装可用 3 |
| `TOUCHPAD_TFT_X_OFFSET` / `TOUCHPAD_TFT_Y_OFFSET` | 0 / 24 | MSP0961 首样的显示偏移 |
| `TOUCHPAD_TFT_INVERT` | 0 | 屏幕颜色极性 |
| `TOUCHPAD_BLK_DIRECT` | 1 | 在 MSP0961 上用 GPIO8 控制背光 |
| `TOUCHPAD_BATTERY_CAL_PERCENT` | 100 | ADC 电压校准比例 |
| `TOUCHPAD_VBUS_SENSE_GPIO` | -1 | 可选 VBUS 检测输入，按实际接线选择 |

## 验证

~~~powershell
g++ -std=c++11 -Wall -Wextra -Is3/src s3/src/touch_gestures.cpp s3/test/host/gesture_tests.cpp -o gesture-tests
.\gesture-tests
~~~

原型实机已验证 Windows 自动回连、单指移动和轻点、轻点拖选、双指滚动、A／B 菜单、配对窗口取消后保留旧记录，以及亮屏时屏蔽触摸。双主机切换、实际充电电流、整机续航和其他系统兼容性仍待验证。

[致谢与许可证](NOTICE.md)。
