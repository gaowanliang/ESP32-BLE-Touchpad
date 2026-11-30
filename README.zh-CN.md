[English](readme.md) · 简体中文

# ESP32-BLE-Touchpad

基于 ESP32-S3 SuperMini 和 Synaptics TM2334 的超薄蓝牙触摸板。内置彩色状态屏、两颗功能键和锂电池，支持蓝牙主机切换，外壳可 3D 打印。

## 起因

我从淘宝上买了个旧的联想 S41 笔记本上的拆机触摸板 TM2334，带邮费只要 16 块钱。我想做一个蓝牙触摸板，可以连接到手机或者电脑上使用。这个触摸板属于点击板（clickpad），不是传统的按键式触摸板，所以我需要一个模块来模拟鼠标左键和右键。最近看ESP32 S3 SuperMini也太小了，之前想用普通的ESP32来着，做出来的成品比较大，不喜欢，再加上AI能力也不行，现在基本上都让AI干就行了。

目前的大多数笔记本触控板由 Synaptics 制造，通常使用 PS/2 接口。默认情况下（即在没有任何特殊驱动程序的情况下），它们通常可以模拟常规的 PS/2 鼠标，即可以报告手指移动和按钮点击，但仅此而已。要实现我们通常在笔记本电脑上用到的多指手势，我们需要自己实现。

## 实物演示

<p align="center">
  <a href="assets/demo.mp4"><img src="assets/demo-preview.webp" alt="触摸板实物演示的动图预览" width="560"></a>
</p>

<p align="center"><a href="assets/demo.mp4">打开完整有声视频（39 秒 · MP4）</a></p>

<p align="center">
  <a href="assets/1.webp"><img src="assets/1.webp" alt="触摸板正面" width="240"></a>
  <a href="assets/2.webp"><img src="assets/2.webp" alt="带状态屏和按键的后盖" width="240"></a>
</p>

<p align="center"><em>左图是完整触摸面，右图是后盖、彩屏与按键。</em></p>

<p align="center">
  <a href="assets/prototype-display-and-buttons.webp"><img src="assets/prototype-display-and-buttons.webp" alt="透明后盖样机的彩屏亮起，旁边是三个按键位置" width="560"></a>
</p>

<p align="center"><em>透明后盖样机，彩屏显示蓝牙已连接。</em></p>

## 功能清单

### 触摸操作

- [x] 指针移动，支持速度自适应与误触抑制。
- [x] 单指、双指和三指轻点，分别发送左键、右键和中键。
- [x] 单指轻点后再落指拖动，以及机械按住拖动，可选文字和拖窗口。
- [x] 双指横向与纵向滚动，支持方向锁定。
- [x] 双指捏合缩放快捷键、三指滑动快捷键和可选的三指拖动模式。

### 设备功能

- [x] BLE HID 鼠标与键盘、配对记录、自动重连和主机选择。实机已通过多设备添加及切换测试。
- [x] 彩屏状态、A／B 设置、配置持久化和亮屏时屏蔽触摸。
- [x] 电池供电、USB-C 充电和 BLE 电量上报。
- [x] USB 网页状态读取与命令发送。
- [x] 可打印外壳、可编辑 CAD 与接线示意图。

### 待实机验证

- [ ] 验证 TM2334 的可选三指拖动，以及 macOS、Linux 上的指针、滚动和配对。
- [ ] 接入可选 VBUS 检测后，验证墙插和充电宝识别。
- [ ] 测量充电电流、空闲电流与续航。

## 接线与物料

**S3 接线以这组引脚为准。TM2334 的 CLK 接 GPIO4，DATA 接 GPIO5。** 图中的位置用于标识信号名，焊盘布局以实物丝印为准。排线座和测试焊盘的对应关系见下方 TM2334 标注。MSP0961 的 SCL 和 SDA 分别是 SPI SCK 和 MOSI。

![ESP32-S3 超薄蓝牙触摸板接线示意图](hardware/wiring/s3-wiring.webp)

[可编辑接线图（SVG）](hardware/wiring/s3-wiring.svg)

| 模块 | ESP32-S3 SuperMini 引脚 |
| --- | --- |
| TM2334 PS/2 | CLK → **GPIO4**，DATA → **GPIO5** |
| MSP0961 SPI | SCL → GPIO12，SDA → GPIO11，CS → GPIO10，DC → GPIO6，RES → GPIO7，BLK → GPIO8 |
| 按键 | A → GPIO2，B → GPIO9，按下时接 GND。GPIO13 对应第三个机械位置，可留空 |
| 电量检测 | GPIO1 接 220 kΩ／100 kΩ 分压中点，100 nF 并接到 GND |
| 电源 | TFT VCC 和 TM2334 +3VS 接 3V3。所有模块共地 |
PS: 上面有三个按钮，但是只有lian

### 认识 TM2334

首样用的是联想 **S41 拆机触摸板**。购买时可以搜 `联想 S41 TM2334 触摸板` 或 PCB 编号 `920-002382-01`，并让卖家提供背面照片核对。下面标注的是 **920-002382-01 Rev A**，板上保留了原有的机械点击开关 **SW1**。这块板使用 **3.3 V PS/2**，接到 SuperMini 的 3V3 和两个 GPIO 后，由固件读取坐标、触点和点击。

[![TM2334 背面蓝图，标出测试焊盘、右侧长条 GND 和 J1 引脚](assets/tm2334-blueprint.webp)](assets/tm2334-blueprint.webp)

[![TM2334 背面高清实拍，标出测试焊盘、排线座和右侧长条 GND](assets/tm2334-pinout-photo.webp)](assets/tm2334-pinout-photo.webp)

*点击实拍图查看 4096 × 3072 原尺寸。*

可以用六芯、1.0 mm 间距的 FPC 排线接 **J1**，也可以飞线焊到对应测试焊盘。按图中 **PCB 背面朝上** 的视角，J1 的 **Pin 1 在最右侧**。换一块板时先对照丝印和照片，再断电用通断档核对焊盘。[拆机与 PS/2 协议记录](https://gwliang.com/posts/esp32-touchpad/)

| 信号 | 测试焊盘 | J1 | ESP32-S3 SuperMini |
| --- | --- | --- | --- |
| VCC | **T22** | 1 | **3V3** |
| PS/2 CLK | **T6** | 2 | **GPIO4** |
| PS/2 DATA | **T8** | 3 | **GPIO5** |
| GND | **T23**（方形焊盘）或 **PCB 右侧长条焊盘** | 4 | **GND** |
| SMB CLK | — | 5 | 悬空 |
| SMB DATA | — | 6 | 悬空 |

### 物料

每台所需的物料如下。表中型号是首样参考，选替代件时请核对接口、外形和外壳配合尺寸。

| 数量 | 部件 | 外形与选型要点 |
| ---: | --- | --- |
| 1 | 主控板 | ESP32-S3 SuperMini 小型矩形开发板，带 USB-C、单节锂电充电电路和电池焊盘，装配时不焊排针。首样为 4 MB Flash。 |
| 1 | 触摸板 | 联想 S41 拆机 Synaptics TM2334，保留完整触摸面和原机械点击开关，使用 3.3 V PS/2。 |
| 1 | IPS 彩屏模组 | 0.96 英寸、80 × 160、8 针 SPI、3.3 V，蓝色小 PCB，不焊排针。首样为 MSP0961（ST7735S），外壳按 30.00 × 24.04 mm 的 PCB 设计。 |
| 1 | 锂电池 | 带引线和保护板的扁平软包，单节 3.7 V 标称。首样为 423450、800 mAh，含保护板约 51 × 34 × 4.2 mm。 |
| 2 | 轻触开关 | **6 × 6 × 2.5 mm**，低矮方形本体，顶部圆形按头，两侧共四个贴片焊脚。A、B 各装一颗，第三个键位可留空。 |
| 1 | 电源滑动开关 | 三脚两档 SPDT，金属外壳直插款，本体约 8.8 × 4.5 mm，黑色拨杆长 4 mm，从外壳侧面伸出。 |
| 各 1 | 220 kΩ、100 kΩ 电阻 | 有引脚的小型轴向电阻。两颗组成电池电量检测分压，接在开关后的 B+。 |
| 1 | 100 nF 陶瓷电容 | 小型有引脚瓷片电容，可用标有 104 的款式，接在 ADC 输入与 GND 之间。 |
| 0–2 | 4.7 kΩ 电阻 | 可选。CLK 或 DATA 缺少合适的上拉时，各用一颗接到 3V3。 |
| 按需 | 细绝缘导线 | 用于焊接模块和开关。触摸板 J1 也可以用一条 6 芯、1.0 mm 间距的 FPC 排线。 |
| 1 套 | 3D 打印外壳 | 中框和后盖各一件。 |
| 4 | 后盖螺钉 | M2 × 4 mm、90° 沉头，4 mm 为含螺钉头的总长。 |
| 按需 | 薄绝缘软垫和胶带 | 主控顶柱用约 0.2 mm 的薄绝缘软垫。固定屏幕用可拆绝缘胶带，电池用可拉胶条。 |

**器件外观**（点击查看原图）

<p align="center">
  <a href="assets/bom-reference/display-module-zh-CN.webp"><img src="assets/bom-reference/display-module-zh-CN.webp" alt="IPS 彩屏模组正反面、引脚和适配尺寸" width="270"></a>
  <a href="assets/bom-reference/power-slide-switch-zh-CN.webp"><img src="assets/bom-reference/power-slide-switch-zh-CN.webp" alt="电源滑动开关的外形和拨杆尺寸" width="270"></a>
  <a href="assets/bom-reference/tactile-switch-zh-CN.webp"><img src="assets/bom-reference/tactile-switch-zh-CN.webp" alt="轻触开关顶面、底面和 2.5 mm 高度" width="270"></a>
</p>

## 编译与烧录

使用 PlatformIO。命令在仓库根目录运行。

~~~powershell
pio run -d s3 -e s3-supermini
pio run -d s3 -e s3-supermini -t upload --upload-port COM5
~~~

将 `COM5` 换成系统识别的端口。标准烧录适用于使用本项目分区配置的板子。已有其他固件且需要保留时，先核对实际 Flash 大小、分区表和启动分区，再选择写入地址。USB 串口为 115200。

## 外壳打印与装配

四螺钉版外壳 CAD 外廓为 **106.62 × 71.67 × 9.20 mm**，含拨杆的宽度为 72.37 mm。外壳有三个机械按键位置，这版固件使用 A 和 B。

MakerWorld 已发布外壳打印文件，可在[中国站](https://makerworld.com.cn/zh/models/3354208-lan-ya-hong-mo-ban-wai-ke)或[国际站](https://makerworld.com/en/models/3701928-bluetooth-touchpad-case)下载。

<<<<<<< HEAD
[中框 STL](hardware/enclosure/Case_frame.stl) · [后盖 STL](hardware/enclosure/Service_cover.stl) · [中框 STEP](hardware/enclosure/Case_frame.step) · [后盖 STEP](hardware/enclosure/Service_cover.step) · [屏窗 DXF](hardware/enclosure/LCD_Window.dxf) · [CadQuery 源文件](hardware/enclosure/tm2334_case.py) · [CAD 预览](hardware/enclosure/preview.webp) · [Blender 文件](hardware/enclosure/TM2334_Three_Button.blend)
=======
[中框 STL](hardware/enclosure/Case_frame.stl) · [后盖 STL](hardware/enclosure/Service_cover.stl) · [中框 STEP](hardware/enclosure/Case_frame.step) · [后盖 STEP](hardware/enclosure/Service_cover.step) · [屏窗 DXF](hardware/enclosure/LCD_Window.dxf) · [CadQuery 源文件](hardware/enclosure/tm2334_case.py) · [CAD 预览](hardware/enclosure/preview.webp)
>>>>>>> f572f954f32487bbbd84aafedac64cc3b13532c7

### 装配顺序

<p align="center">
  <a href="assets/3.webp"><img src="assets/3.webp" alt="实物开盖后可见电池、主控、轻触开关和手焊线束" width="400"></a>
</p>

<p align="center"><em>早期样机的开盖照片。现版使用 A、B 两键。电池和屏幕引线留有拆盖余量。</em></p>

1. 先用 USB 给主控烧录，确认蓝牙广播和串口，再断电接屏幕与触摸板。第一次上电先检查 3V3 和 GND，确认 TFT 颜色、方向和四边完整。
2. 接 A、B，并测试短按和长按。四脚轻触开关从两个不同的触点组各接一脚，一脚接 GPIO，另一脚接 GND。GPIO13 是原 C 键位置，这版固件停用，复刻时可空着。
3. 断开 USB 后接电池、拨动开关及分压。电池负极接 B−／GND，USB 与电池正极经板载充电电路相连。开机档接通电池才能充电。关机档断开电池，USB 仍可供电。确认充电芯片、极性、充电电流及 3.3 V 稳压器负载能力与所用电池和模块匹配。
4. 分压应满足 `V_BAT ≈ V_ADC × 3.2`。用实测电池端电压校准 ADC。首样固件在估算为 4.248 V 时显示 100%。充电终止和过充保护由硬件负责。
5. 正常使用后再装壳。检查轻触开关可以回弹、线束避开舌片及触摸板活动面，电池与盖板留有装配空间。CAD 名义厚度为 9.20 mm，以打印实物为准。

MSP0961 的 BLK 接到模组板载背光控制输入。其他屏幕模组须核对 BLK 电路和电流，再决定 GPIO8 的驱动接法。[MSP0961 模组资料](https://www.lcdwiki.com/zh/0.96inch_IPS_Module) · [厂家原理图](https://www.lcdwiki.com/res/MSP0961/0.96inch_IPS_Schematic.pdf)

默认充电动画可从电脑 USB 数据帧检测外部供电。墙插和充电宝要自动触发动画时，需另外接入 3.3 V 逻辑级 VBUS 检测信号，共地，并设置固件的 `TOUCHPAD_VBUS_SENSE_GPIO`。检测电路须区分 USB VBUS 与电池回灌。USB 5 V 禁止直接接到 ESP32-S3 GPIO。[Espressif VBUS 检测说明](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/peripherals/usb_device.html)

### 打印与装配

1. 按 STL 现有方向切片。首样可用普通 PETG、0.4 喷嘴、0.16 左右层高。给中框弹片、轻触开关托座和 USB‑C 上沿局部支撑。清理后盖舌片槽、屏窗及四角螺钉孔，逐颗确认舌片能独立回弹。安装电气件前完成中框四个盲孔的攻牙和清屑。
2. 中框中放原触摸板。用约 0.13 的薄双面胶固定后缘两个定位台和前区两个弹片岛，周边活动缝保持畅通。先将 S3 背面电池管理焊点的引线沿中央空区引出，再将 SuperMini 放到定位台上，从内侧把 USB‑C 推到中框下半槽。合盖后用薄绝缘软垫轻压 PCB 边缘。压合前试按触摸板，确认实际焊点与线束不会擦到触摸板背面。
3. 用约 0.16 mm 的绝缘胶层将 A、B 轻触开关分别平装在中框托座。第三个位置可留空。焊脚朝舌片的两个长边，导线沿托座间的空档进入中央走线区，避开触头和舌片末端的止挡。拨动开关按凹槽对中后固定，先检查两个端位。屏幕从后盖内侧直放，排线朝左并保持原折弯形状，PCB 用角部定位和可拆绝缘胶固定。按 PCB 实厚调整胶垫厚度，模型名义值约 0.20，以屏幕正面和后盖齐平为准。
4. 电池用可拉胶条定位在后盖，导线沿中间走线区布置，屏幕和电池留出开盖需要的线长。将后盖与中框的四个孔对齐后垂直放下，先将四颗螺钉各旋入少许，再对角轻拧到贴合。拆卸时先拔线缆，卸下四颗螺钉，再垂直提起后盖。
5. 空壳先试点击。在原圆形开关正下方，承压柱可用薄 PET 垫片微调，每次约 0.05。两侧止挡应在开关已经触发、弹片仍能回弹时接触板底。逐颗试按后盖功能键，确认每颗能在碰到止挡前触发并复位。放到桌面上，已安装的功能键应保持释放。

<details>
<summary>结构尺寸与配合间隙</summary>

| 位置 | 结构与名义值 |
| --- | --- |
| 触摸板机械点击 | 后缘两块定位台固定触摸板，前区两片弹片托住 PCB。按触摸板前缘，原圆形开关向后盖上的承压柱移动。静态触发间隙 0.10，限位台给板底约 0.39 的下压空间。两片弹片均与中框一体打印。 |
| 后盖三颗功能键 | 三颗 6 × 6 × 2.50 轻触开关沿屏幕所在长边一字排开，中心间距 18。每颗开关平装在独立托座上。舌片参考 Radxa X4 外壳的细长比例和圆角收口，正面宽 4.0，U 形槽宽 0.64，薄区厚 0.87，外表面与后盖齐平。触头初始间隙 0.18，每个舌片末端各有一道止挡。 |
| 电源拨杆 | 侧面拨槽，按 8.8 × 4.5 本体和 4.0 长拨柄建模。拨柄外端伸出侧壁 0.70，可用指腹横拨。左右各检查了 1.7 的行程，三个接脚朝壳内。 |
| USB‑C | 外口按插座端面收为 8.75 × 3.10，四角 R1.15。外侧塑料遮边挡住 PCB，内侧 9.54 × 3.76 让出插座壳体。插座端面在侧壁内约 0.49，开口上沿由后盖补齐，插座原金属屏蔽壳保留。 [GCT USB4105 机械图](https://gct.co/files/drawings/usb4105.pdf) |
| S3 背面走线 | SuperMini 安装面抬高 0.74。PCB 背面与触摸板静态间距 1.52，触摸板压到限位时，PCB 覆盖范围内最小约 1.15。朝电池的中间通道通过 2.5 宽 × 1.0 高包络检查，可从 S3 背面引到中央走线区。 |
| S3 顶柱与限位 | 底板内侧的 4.30 × 3.90 圆角顶柱对准 S3 芯片中心，柱端与芯片面之间留 0.15，装配时贴约 0.20 厚的薄绝缘软垫。板尾使用独立的 1.45 × 2.85 圆角矩形挡块，位置朝壳体中央移了 4.11，沿 USB‑C 轴向留 0.10 名义间隙。 |
| 电池 | 含保护板 51 × 34 × 4.2 名义包络。用后盖围挡和可拉胶条定位。与触摸板之间最薄处剩约 1.6 的名义空间，走线从保护板端进中央空区。 |
| IPS 彩屏 | PCB 按 30.00 × 24.04 建模，四个 Ø2.0 安装孔中心距 24.80 × 18.80。含左侧排线的安装外廓为 28.40 × 13.50，后盖外窗为 28.80 × 13.90，四周各留 0.20。屏幕正面直接与后盖齐平。屏幕正面至 PCB 背面为实测 3.00，PCB 厚度按 1.10 估计。 |
| 屏幕背面元件 | PCB 背后按元件及排线最多凸出 1.50 校核，照片中的贴片和排线在模型中用估算占位表示。 |
| 天线 | SuperMini 的天线朝中央净空，和新增加的屏幕及电池金属件在 XY 平面上留开。原触摸板跨过天线上方，整机蓝牙距离需要实测。 [Espressif ESP32‑S3 天线布局指南](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32s3/pcb-layout-design.html) |
| 后盖固定 | 四角用 M2 × 4、90° 沉头螺钉，4 mm 为含头总长，按头径 Ø3.80 选。后盖有 Ø2.30 通孔与沉头孔，中框为 Ø1.65 × 3.55 盲底孔，按 M2 × 0.4 攻牙。CAD 中螺钉头比外表面低 0.17，名义啮合深度 2.82。拆下四颗螺钉即可将后盖直提。 [M2 × 4 沉头螺钉尺寸参考](https://www.ettinger.de/en/product-datasheet/64f6f687cba51886b09c6386e61ebb11/create) |

</details>

<details>
<summary>从参数源重新生成外壳</summary>

在仓库根目录执行。CadQuery 2.8.0 可直接生成两件外壳和屏窗 DXF。

~~~powershell
python -m pip install cadquery==2.8.0
python hardware/enclosure/tm2334_case.py --out export
~~~

如需生成含元件包络的整机装配，请自行准备适配的 TM2334 和 SuperMini STEP，再同时提供两个参数。

~~~powershell
python hardware/enclosure/tm2334_case.py --touch path/to/tm2334.step --esp path/to/supermini.step --out export
~~~

</details>

## 按键与蓝牙

TM2334 的 PS/2 接收、HID 上报和屏幕分开调度。屏幕亮起时暂停触摸输入，熄屏后如果手指还在触摸面上，先抬手再操作。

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

打开 [本机控制台](http://127.0.0.1:8765/)，连接对应串口，读取状态或发送数据。`t` 唤醒屏幕，`s` 读取原始诊断，`?` 读取文字诊断。

网页前台每 2 秒刷新一次状态，发送内容支持 UTF-8 和 HEX。端口占用时可以用 `python s3/web/serve.py --port 8766`。烧录前先断开网页串口。`S3_STATUS` 行携带 56 字节状态包的十六进制文本。

## 可选配置与验证

可在 `s3/platformio.ini` 的 `build_flags` 加入对应的 `-D` 宏。

| 宏 | 默认值 | 用途 |
| --- | ---: | --- |
| `TOUCHPAD_TFT_ROTATION` | 1 | 横屏朝向，倒转安装可用 3 |
| `TOUCHPAD_TFT_X_OFFSET` / `TOUCHPAD_TFT_Y_OFFSET` | 0 / 24 | MSP0961 首样的显示偏移 |
| `TOUCHPAD_TFT_INVERT` | 0 | 屏幕颜色极性 |
| `TOUCHPAD_BLK_DIRECT` | 1 | 在 MSP0961 上用 GPIO8 控制背光 |
| `TOUCHPAD_BATTERY_CAL_PERCENT` | 100 | ADC 电压校准比例 |
| `TOUCHPAD_VBUS_SENSE_GPIO` | -1 | 可选 VBUS 检测输入，按实际接线选择 |

### 手势回归测试

~~~powershell
g++ -std=c++11 -Wall -Wextra -Is3/src s3/src/touch_gestures.cpp s3/test/host/gesture_tests.cpp -o gesture-tests
.\gesture-tests
~~~

原型实机已验证 Windows 自动回连、单指移动和轻点、轻点拖选、双指滚动、A／B 菜单、配对窗口取消后保留旧记录，以及亮屏时屏蔽触摸。添加多台蓝牙主机并在配对设备之间切换也已通过实机测试。实际充电电流、整机续航和其他系统兼容性仍待验证。

## 致谢与许可证

固件使用 [MIT](LICENSE)，外壳及接线图使用[硬件 MIT 许可证](hardware/LICENSE)。组件资料及依赖归属见[致谢](s3/NOTICE.md)。
