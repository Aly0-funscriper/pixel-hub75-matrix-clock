# 像素Hub75矩阵屏时钟 / Pixel HUB75 Matrix Clock (ESP32-S3)

[![License: CC BY-NC-SA 4.0](https://img.shields.io/badge/License-CC%20BY--NC--SA%204.0-lightgrey.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/MCU-ESP32--S3%20N16R8-blue.svg)](#硬件与引脚--hardware--pinout)
[![Display](https://img.shields.io/badge/Display-64x64%20P2.5%20HUB75-orange.svg)](#硬件与引脚--hardware--pinout)

> **开源原型致谢 / Upstream Prototype**: 本项目原型基于 [jnthas/clockwise](https://github.com/jnthas/clockwise) (*do-it-yourself, full-featured and smart wall clock device*)，在此基础上针对 **ESP32-S3 N16R8 + 64×64 P2.5 HUB75 矩阵屏** 完成了全新固件重构、定制控制板 PCB、零支撑 3D 打印外壳及配套工具链。
>
> **开源非商用声明 / Non-Commercial Open-Source License**: 本仓库的所有原创固件代码、PCB 机械与网表工程文件、BOM 元件清单及 3D 打印外壳均采用 **[CC BY-NC-SA 4.0（署名-非商业性使用-相同方式共享）](LICENSE)** 协议开源，**仅供个人学习、DIY 复刻与交流，严禁用于任何形式的商业售卖或商业量产**。
>
> **版权合规说明 / IP Notice**: 为避免第三方角色版权争议，本公开仓库已移除所有第三方 IP 角色表盘资源，仅保留 19 款原创程序化像素动态表盘。

---

## 目录 / Table of Contents
- [中文介绍](#中文介绍)
  - [固件核心特性](#固件核心特性)
  - [按键与交互说明](#按键与交互说明)
  - [硬件、PCB 工程与引脚定义](#硬件pcb-工程与引脚定义)
  - [电子元件清单 (BOM)](#电子元件清单-bom)
  - [编译与烧录指南](#编译与烧录指南)
  - [3D 打印外壳](#3d-打印外壳)
- [English Documentation](#english-documentation)
  - [Firmware Features](#firmware-features)
  - [Hardware, PCB & Pinout](#hardware-pcb--pinout)
  - [Bill of Materials (BOM)](#bill-of-materials-bom)
  - [Build & Flash](#build--flash)
  - [License & Credits](#license--credits)

---

## 中文介绍

### 固件核心特性

1. **19 款原创 64×64 像素动态表盘**
   - 内置 19 款全动态像素场景表盘：`樱花 (Sakura)`、`冒险 (Quest)`、`方块 (Blocks)`、`乒乓 (Pong)`、`贪吃蛇 (Snake)`、`水族馆 (Aquarium)`、`城市 (City)`、`月夜 (Moon)`、`飞船 (Shooter)`、`指针 (Analog)`、`稻田 (Paddy)`、`雨巷 (Rain)`、`猫咪 (Cat)`、`屋顶 (Rooftop)`、`海鸥 (Gulls)`、`车站 (Station)`、`窗景 (Windows)`、`拱门 (Arch)`、`电线杆 (Pole)`。
   - 支持昼夜天色渐变、月相计算与平滑像素动画；开机直接点亮表盘，不因等待联网而黑屏卡顿。
2. **针对外壳深孔优化的 LDR 光敏自动亮度**
   - 内置滑动滤波与外壳适配默认阈值（`15..800`，解决光敏电阻装入外壳进光孔后读数偏低、画面过暗的问题）。
   - 在时钟 **`设置 → 阈值`** 中可直接用左右键按 `50` 步进实时调整光敏上限（`150..3000`，断电保存至 NVS），选中 `光敏` 或 `阈值` 时屏幕底行**实时显示 `光:<ADC> 亮:<输出亮度>`**，无需重新编译固件即可现场校准。
3. **有源蜂鸣器非阻塞节奏音效 + 夜间防打扰整点报时**
   - 独立非阻塞驱动（[buzzer_sfx.h](firmware/PixelClock/buzzer_sfx.h)），零阻塞、不掉动画帧：
     - 方向键短脉冲清脆“滴”（`18 ms`）、确认键 `A` 双短音、返回键 `B` 单音、开机三拍提示音、Wi-Fi 对时成功双音；
     - **整点报时**：经典复古电子表双音，**仅在 `8:00–22:00` 触发**，夜间自动静音；
     - **闹钟三段渐强响铃**：`0–10s` 双响 → `10–25s` 三响 → `>25s` 急促四响，不受界面静音开关影响。
   - 机内 **`设置`** 菜单提供 **`音效 开/关`** 与 **`报时 开/关`** 独立开关（写入 NVS）。
4. **实用日历、3 天实时天气与 8 组闹钟**
   - 中文像素化彩色菜单（64×64 精细点阵图标 + 自建 `BoutiqueBitmap7x7` 中文字模）；
   - 月历视图（含节假日/季节徽章）、Open-Meteo 实时天气与 3 日预报；
   - 8 组独立闹钟（每天 / 工作日 / 周末 / 仅一次 / 自定义星期）+ 可调贪睡时长。
5. **零依赖浏览器配网 & 局域网 REST API**
   - 支持手机直连设备热点 `PixelClock-XXXX`（自动弹出 Captive Portal 配网页面 `http://192.168.4.1/`），无需云账号；
   - 联网完成 NTP 校时与天气更新后自动进入 Wi-Fi 省电待机（每 15 分钟自动唤醒同步），大幅降低 RF 干扰与发热；
   - 提供局域网 `/api/v1/state`、`/api/v1/config`、`/api/v1/alarms`、`/api/v1/weather` 等完整 HTTP JSON 接口。
6. **显示稳定性与硬件适配**
   - 修正 8 MHz HUB75 时钟分频，降低 `CLK`/`LAT` 引脚驱动强度（`GPIO_DRIVE_CAP_0`）减少长排线串扰与闪点；
   - 支持 **`0°/90°/180°/270°` 旋转**与 **RGB/RBG 色序切换**；开机按住 `B` 键可进入三页屏幕硬件自检模式。

---

### 按键与交互说明

- **表盘界面**：`左/右` 切换表盘；`上` 打开月历；`下` 打开闹钟列表；`A (SET)` / `B (BACK)` 打开主菜单
- **主菜单**：`上/下` 选择功能（表盘 / 日历 / 天气 / 闹钟 / 联网 / 设置），`A` 确认，`B` 返回表盘
- **设置菜单（7 项滚屏）**：`亮度` → `旋转` → `色序` → `光敏 开/关` → `阈值` → `音效 开/关` → `报时 开/关`
- **闹钟响起**：按 `A` 稍后提醒（贪睡），按其余任意键停止

---

### 硬件、PCB 工程与引脚定义

PCB 与结构参考文件位于 [`hardware/pcb/`](hardware/pcb/) 目录：
- **直接打样 Gerber 压缩包（嘉立创 / JLCPCB）**：[`Gerber_PixelClock-S3-Horizontal-6Keys-RevB_2026-12-01.zip`](hardware/pcb/Gerber_PixelClock-S3-Horizontal-6Keys-RevB_2026-12-01.zip)（2 层板 `100×50 mm`，可直接上传板厂一键下单打样）
- **双面元件焊接与阻容数值图示**：[`PCB双面焊接图示.png`](hardware/pcb/PCB双面焊接图示.png)（标注正反面器件位置、**0603 电阻/电容精确阻容值**及**电源正负极 `+5V / GND`**）
- **完整装配参考模型**：`01-已装元件PCB-DC朝屏幕长边.3mf`、`01-已装元件PCB-空间占用简化.step`
- **屏幕 8 孔定位参考板**：`02-屏幕8孔定位参考板.step`、`屏幕8孔坐标.csv`、`屏幕孔位尺寸图.png`
- **PCB 尺寸与网表焊盘数据**：`PCB安装孔坐标.csv`、`尺寸与来源.json`、`eda-usb-pads.json`（含全部器件焊盘坐标与网络名）
- **实装预览图**：`已装元件PCB预览.png`

![PCB双面元件焊接图示](hardware/pcb/PCB双面焊接图示.png)

#### ESP32-S3 引脚映射（对应实测 PCB 网表）

| 功能模块 | 信号名 | ESP32-S3 GPIO | 说明 |
|---|---|---|---|
| **HUB75 数据** | `R1 / G1 / B1 / R2 / G2 / B2` | `4 / 5 / 6 / 7 / 15 / 16` | 64×64 P2.5 1/32 扫 |
| **HUB75 行选** | `A / B / C / D / E` | `18 / 8 / 9 / 10 / 17` | 5 线地址支持 64 行 |
| **HUB75 控制** | `CLK / LAT / OE` | `13 / 11 / 12` | 8 MHz，低驱动强度抗干扰 |
| **六键输入** | `UP / DOWN / LEFT / RIGHT` | `GPIO3` (ADC 分压) | 10k 上拉；上 33k / 右 10k / 左 3.3k / 下 0Ω |
| **功能键** | `A_SET / B_BACK` | `47 / 42` | 内部上拉，低电平触发 |
| **光敏电阻** | `LDR1` | `GPIO1` (ADC) | 3.3V—LDR1—GPIO1—10k—GND |
| **蜂鸣器** | `BZ1` (via `Q1_S8050`) | `GPIO14` | 1k 基极电阻驱动 NPN 三极管低侧开关 |
| **预留扩展** | `I2C (J4_I2C)` | `GPIO2 / GPIO21` | 3.3V / GND 引出 |

---

### 电子元件清单 (BOM)

完整可下载清单：
- **PDF 打印版（含完整型号表格 + 双面焊接图示）**：[`hardware/pcb/像素Hub75矩阵屏时钟-电子元件清单BOM.pdf`](hardware/pcb/像素Hub75矩阵屏时钟-电子元件清单BOM.pdf)
- **表格与 Markdown 版**：[`hardware/pcb/BOM-元件清单.csv`](hardware/pcb/BOM-元件清单.csv) · [`hardware/pcb/BOM-元件清单.md`](hardware/pcb/BOM-元件清单.md)

| 位号 | 元件名称 | 规格参数 | 封装 | 数量 | 说明 |
|---|---|---|---|---:|---|
| `PANEL` | 64×64 P2.5 RGB 点阵屏 | 64×64, 1/32扫, 160×160mm, 5V | HUB75-16P | 1 | 屏幕本体 |
| `U1_ESP32` | ESP32-S3 开发板 | ESP32-S3-DevKitC-1 N16R8 (16M+8M PSRAM) | 2×22P (行距 25.4mm) | 1 | 主控 |
| `U1_SOCKET` | 22P 单排排母 | 2.54mm 间距，塑高 8.5mm | 1×22P 2.54mm | 2 | 方便插拔开发板 |
| `J2_HUB75` | 16P 简牛座 | 2×8P 2.54mm 直插牛角座 | 2×8P 2.54mm | 1 | 接点阵屏数据线 |
| `J1_DC005` | DC 电源座 | 5.5×2.1mm 5V | DC-005 直插 | 1 | 主电源输入 |
| `J3_PWR` | 2P 电源输出端子 | 5.08mm 间距 2P | 2P 5.08mm | 1 | 给点阵屏供电 |
| `J4_I2C` | 4P 扩展排针 | 2.54mm 间距 4P | 1×4P 2.54mm | 1 | I2C 扩展预留 |
| `D1_1N5819` | 肖特基二极管 | 1N5819 (40V 1A) | DO-41 直插 | 1 | 电源隔离保护 |
| `C1_1000U` | 电解电容 | 1000µF 10V~16V (Ø10mm) | 直插 5.08mm | 1 | 5V 储能滤波 |
| `C2_100N`, `C_ADC` | 贴片电容 | 100nF (0.1µF) 16V+ X7R | 0603 | 2 | 电源退耦 & ADC 滤波 |
| `UP/DOWN/LEFT/RIGHT/A_SET/B_BACK` | 轻触按键开关 | 6×6mm 四脚直插 | 6×6mm THT | 6 | 前置六键 |
| `R_PULL`, `R_RIGHT`, `R2_LDR` | 贴片电阻 | 10kΩ ±1% | 0603 | 3 | 按键上拉/分压 & 光敏分压 |
| `R_UP` | 贴片电阻 | 33kΩ ±1% | 0603 | 1 | 上键 ADC 分压 |
| `R_LEFT` | 贴片电阻 | 3.3kΩ ±1% | 0603 | 1 | 左键 ADC 分压 |
| `R1_BZ` | 贴片电阻 | 1kΩ ±5% | 0603 | 1 | 蜂鸣器三极管基极限流 |
| `LDR1` | 光敏电阻 | GL5528 / Ø5mm | 直插 3.4mm | 1 | 自动亮度采样 |
| `BZ1` | 5V 蜂鸣器 | Ø12×9.5mm 脚距 7.6mm（默认有源，可换16Ω无源） | 12095 直插 | 1 | 提示音/整点报时/闹钟 |
| `Q1_S8050` | NPN 三极管 | S8050 (40V 0.5A+) | TO-92 直插 | 1 | 驱动蜂鸣器 |
| `PSU` | 5V 电源适配器 | 5V 3A~4A，5.5×2.1mm 内正外负 | 外置 | 1 | 推荐足额 3A+ |

---

### 编译与烧录指南

#### 方式一：直接烧录预编译整包固件（推荐）
使用 `esptool` 将 [`bin/PixelClock-OpenSource-v1.1.0-FULL-0x0.bin`](bin/PixelClock-OpenSource-v1.1.0-FULL-0x0.bin) 烧录到 `0x0` 地址：
```bash
esptool.py --chip esp32s3 --port COM10 --baud 460800 write_flash 0x0 bin/PixelClock-OpenSource-v1.1.0-FULL-0x0.bin
```

#### 方式二：PlatformIO 从源码编译
```bash
pio run
pio run -t upload --upload-port COM10
```
- 修改中文界面文字后，运行 `python tools/gen_font.py` 即可自动重新生成 `firmware/PixelClock/font.h` 最小字模子集。

---

### 3D 打印外壳

为方便拓竹切片与一键打印，3D 打印外壳模型（纯平前置 6 键布局、全件 0 支撑、卡扣装配、5 档可折叠仰角支架）请前往 **MakerWorld** 免费下载：

- 👉 **MakerWorld 模型直链**：[HUB75像素时钟 - 免费 3D 打印模型 - MakerWorld](https://makerworld.com.cn/zh/models/3374765-hub75xiang-su-shi-zhong#profileId-3994280) *(也可查看 [`hardware/enclosure/README.md`](hardware/enclosure/README.md))*

---

## English Documentation

### Firmware Features

**Pixel HUB75 Matrix Clock** is an ESP32-S3 firmware, custom PCB mechanical/netlist package, and zero-support 3D-printable enclosure inspired by the upstream prototype **[jnthas/clockwise](https://github.com/jnthas/clockwise)**.

- **19 Original 64×64 Animated Pixel Clock Faces**: `Sakura`, `Quest`, `Blocks`, `Pong`, `Snake`, `Aquarium`, `City`, `Moon`, `Shooter`, `Analog`, `Paddy`, `Rain`, `Cat`, `Rooftop`, `Gulls`, `Station`, `Windows`, `Arch`, and `Pole` (third-party IP character faces are intentionally excluded from this public release).
- **Enclosure-Tuned LDR Auto-Brightness**: Smoothed ambient light scaling calibrated for deep-aperture enclosures (`15..800` default ADC range), with **on-device threshold tuning (`150..3000`, step 50)** and **live `ADC / Output` telemetry** directly inside the `Settings` menu (persisted to NVS).
- **Non-Blocking Active Buzzer SFX & Daytime Hourly Chime**:
  - Crisp short-pulse tactile feedback for D-pad (`18 ms`), Confirm (`A`), Back (`B`), boot jingle, and NTP sync confirmation (`buzzer_sfx.h`);
  - Classic retro digital-watch double-beep hourly chime active **only between 08:00 and 22:00** (auto-silenced at night);
  - 3-stage progressive alarm cadence (always rings even if UI SFX is muted);
  - Independent on-device `Sound` and `Chime` toggles saved in NVS and exposed via HTTP API.
- **Offline-First Display + Captive Portal Wi-Fi Pairing & Weather**:
  - Boots straight to the watch face without blocking on Wi-Fi;
  - Built-in SoftAP (`PixelClock-XXXX`) with Captive Portal at `http://192.168.4.1/`, NTP time sync, 3-day Open-Meteo weather forecast, monthly calendar, and 8 configurable alarms;
  - Automatic Wi-Fi power-saving standby between 15-minute sync windows to minimize heat and RF noise.
- **Display Stability**: 8 MHz HUB75 timing with reduced `CLK`/`LAT` drive strength (`GPIO_DRIVE_CAP_0`), `0°/90°/180°/270°` rotation, RGB/RBG channel swap, and hold-`B`-on-boot 3-page panel diagnostic mode.

### Hardware, PCB & Pinout

- **Board**: `99.975 × 50.089 × 1.6 mm` custom carrier PCB for `ESP32-S3-DevKitC-1 (N16R8)` + `64×64 P2.5 HUB75` LED matrix panel.
- **Files in [`hardware/pcb/`](hardware/pcb/)**: Ready-to-manufacture JLCPCB Gerber zip (`Gerber_PixelClock-S3-Horizontal-6Keys-RevB_2026-12-01.zip`), double-sided soldering & R/C value guide (`PCB双面焊接图示.png`), printable 2-page BOM PDF (`像素Hub75矩阵屏时钟-电子元件清单BOM.pdf`), 3MF/STEP populated assembly reference, 8-hole screen mounting reference plate, mounting hole CSVs, full pad/netlist JSON (`eda-usb-pads.json`), and bilingual BOM (`BOM-元件清单.csv` / `BOM-元件清单.md`).
- **Key Pinout**:
  - HUB75: `R1=4, G1=5, B1=6, R2=7, G2=15, B2=16, A=18, B=8, C=9, D=10, E=17, CLK=13, LAT=11, OE=12`
  - Input: 4-way D-pad ADC resistor ladder on `GPIO3` (`10k` pull-up; `UP=33k`, `RIGHT=10k`, `LEFT=3.3k`, `DOWN=0Ω`), `A_SET=GPIO47`, `B_BACK=GPIO42`
  - Sensors & Audio: `LDR1=GPIO1` (`10k` divider), `BZ1=GPIO14` (via `1k` + `S8050` NPN low-side driver; compatible with 5V 12095 active or 16Ω passive buzzer)
  - Expansion: `J4_I2C` on `GPIO2 / GPIO21`

### Bill of Materials (BOM) & 3D Enclosure

- **Printable BOM PDF (with Double-Sided Soldering Guide)**: [`hardware/pcb/像素Hub75矩阵屏时钟-电子元件清单BOM.pdf`](hardware/pcb/像素Hub75矩阵屏时钟-电子元件清单BOM.pdf)
- **Markdown / CSV BOM**: [`hardware/pcb/BOM-元件清单.md`](hardware/pcb/BOM-元件清单.md) · [`hardware/pcb/BOM-元件清单.csv`](hardware/pcb/BOM-元件清单.csv)
- **3D-Printable Zero-Support Enclosure**: Download free on **[MakerWorld — HUB75 Pixel Clock](https://makerworld.com.cn/zh/models/3374765-hub75xiang-su-shi-zhong#profileId-3994280)** (see [`hardware/enclosure/README.md`](hardware/enclosure/README.md)).

### Build & Flash

- **Prebuilt merged binary (`0x0`)**:
  ```bash
  esptool.py --chip esp32s3 --port COM10 --baud 460800 write_flash 0x0 bin/PixelClock-OpenSource-v1.1.0-FULL-0x0.bin
  ```
- **Build from source (PlatformIO)**:
  ```bash
  pio run -t upload --upload-port COM10
  ```

### License & Credits

- **License**: Released under **[CC BY-NC-SA 4.0 (Attribution-NonCommercial-ShareAlike 4.0 International)](LICENSE)** — free for personal DIY, learning, and sharing; **strictly Non-Commercial**.
- **Prototype Attribution**: Built upon the inspiration and concept of **[jnthas/clockwise](https://github.com/jnthas/clockwise)**.
- **Third-Party Libraries**: See [THIRD_PARTY.md](THIRD_PARTY.md).
