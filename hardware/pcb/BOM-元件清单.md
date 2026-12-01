# 像素Hub75矩阵屏时钟 — 电子元件清单 (BOM) / Bill of Materials

- **PCB 尺寸 / Board Dimensions**: `99.975 × 50.089 × 1.6 mm` (approx. `100 × 50 mm`, 2-layer FR-4)
- **安装孔 / Mounting Holes**: 4× `Ø3.2 mm` (`P1..P4`, coordinates in `PCB安装孔坐标.csv`)
- **主控 / MCU**: ESP32-S3-DevKitC-1 (`N16R8`, 16MB Flash + 8MB OPI PSRAM)

| # | 位号 (Ref) | 元件名称 (中文) | Component (English) | 规格参数 (Spec / Value) | 封装 (Footprint) | 数量 (Qty) | 引脚 / 网络 (GPIO / Net) | 备注 (Notes) |
|---:|---|---|---|---|---|---:|---|---|
| 1 | `PANEL` | 64×64 P2.5 全彩点阵屏 | 64×64 P2.5 HUB75 RGB LED Matrix | 64×64 px, 1/32 scan, 160×160 mm, 5V | HUB75-16P | 1 | `J2_HUB75` + `J3_PWR` | 自带 16P 排线与 5V 电源线 |
| 2 | `U1_ESP32` | ESP32-S3 开发板 | ESP32-S3-DevKitC-1 (N16R8) | 16MB Flash / 8MB OPI PSRAM, 44-pin | 2×22P (25.4 mm row pitch) | 1 | MCU | 推荐插接排母方便维护 |
| 3 | `U1_SOCKET` | 22P 单排排母 | 22-Pin Female Header Socket | 2.54 mm pitch, body height 8.5 mm | 1×22P 2.54 mm | 2 | `U1_ESP32` | 两排行中心距 25.4 mm |
| 4 | `J2_HUB75` | HUB75 16P 简牛座 | 2×8P Shrouded Box Header | 2.54 mm pitch, 16-pin | 2×8P 2.54 mm | 1 | R1=`4`, G1=`5`, B1=`6`, R2=`7`, G2=`15`, B2=`16`, A=`18`, B=`8`, C=`9`, D=`10`, E=`17`, CLK=`13`, LAT=`11`, OE=`12` | 点阵屏数据接口 |
| 5 | `J1_DC005` | DC 电源座 | DC-005 Barrel Jack | 5.5×2.1 mm, 5V DC | DC-005 THT | 1 | `VIN` / `GND` | 朝屏幕侧长边出线 |
| 6 | `J3_PWR` | 屏幕供电端子 | 2-Pin 5V Power Output Header | 5.08 mm pitch, 2-pin | 2P 5.08 mm THT | 1 | `VIN` / `GND` | 输出 5V 给点阵屏 |
| 7 | `J4_I2C` | I2C 扩展接口 | 4-Pin I2C Header | 2.54 mm pitch, 4-pin | 1×4P 2.54 mm | 1 | `3V3`, `GPIO2`, `GPIO21`, `GND` | 预留外部传感器 / RTC |
| 8 | `D1_1N5819` | 肖特基二极管 | Schottky Diode 1N5819 | 40V / 1A | DO-41 THT | 1 | `VIN` → `5V_ESP` | 电源隔离与防倒灌 |
| 9 | `C1_1000U` | 电解电容 | Electrolytic Capacitor | 1000 µF / 10V–16V (Ø10 mm) | THT 5.08 mm | 1 | `VIN` / `GND` | 5V 主电源大电容滤波 |
| 10 | `C2_100N` | 贴片去耦电容 | SMD MLCC Capacitor | 100 nF (0.1 µF), 16V+ X7R | 0603 | 1 | `5V_ESP` / `GND` | MCU 电源高频退耦 |
| 11 | `C_ADC` | ADC 滤波电容 | SMD MLCC Capacitor | 100 nF (0.1 µF), 16V+ X7R | 0603 | 1 | `BTN_ADC` (`GPIO3`) / `GND` | 按键分压抗抖动滤波 |
| 12 | `UP`, `DOWN`, `LEFT`, `RIGHT`, `A_SET`, `B_BACK` | 轻触开关 | Tactile Push Switch | 6×6 mm, 4-pin THT | 6×6 mm THT | 6 | 方向键→`GPIO3` ADC分压；`A_SET`=`GPIO47`；`B_BACK`=`GPIO42` | 前置 6 键操作 |
| 13 | `R_PULL` | ADC 上拉电阻 | SMD Resistor | 10 kΩ (±1%) | 0603 | 1 | `3V3` → `GPIO3` | 四向键分压上拉 |
| 14 | `R_UP` | 上键分压电阻 | SMD Resistor | 33 kΩ (±1%) | 0603 | 1 | `UP` → `GND` | 下键 `DOWN` 直连 GND (0 Ω) |
| 15 | `R_RIGHT` | 右键分压电阻 | SMD Resistor | 10 kΩ (±1%) | 0603 | 1 | `RIGHT` → `GND` | ADC 梯形分压 |
| 16 | `R_LEFT` | 左键分压电阻 | SMD Resistor | 3.3 kΩ (±1%) | 0603 | 1 | `LEFT` → `GND` | ADC 梯形分压 |
| 17 | `LDR1` | 光敏电阻 | Photoresistor (LDR) | GL5528 / Ø5 mm | THT 3.4 mm | 1 | `3V3` → `GPIO1` | 环境光自动亮度调节 |
| 18 | `R2_LDR` | 光敏下拉电阻 | SMD Resistor | 10 kΩ (±1%) | 0603 | 1 | `GPIO1` → `GND` | 与 `LDR1` 组成分压 |
| 19 | `BZ1` | 5V 蜂鸣器 | 5V Buzzer (Active / Optional Passive) | Ø12×9.5 mm, 7.6 mm pitch | 12095 THT | 1 | `VIN` → `BZ_N` | 默认有源；可原位换 16Ω 无源 |
| 20 | `Q1_S8050` | NPN 三极管 | NPN Transistor S8050 | 40V / 0.5A+ | TO-92 THT | 1 | `B=BZ_B`, `C=BZ_N`, `E=GND` | 低侧驱动蜂鸣器 |
| 21 | `R1_BZ` | 基极限流电阻 | SMD Resistor | 1 kΩ (±5%) | 0603 | 1 | `GPIO14` → `BZ_B` | 限制三极管基极电流 |
| 22 | `PSU` | 5V 电源适配器 | 5V 3A–4A DC Power Adapter | 5V 3A–4A, 5.5×2.1 mm 中心正极 | 外置配件 | 1 | `J1_DC005` | 推荐 ≥3A |
| 23 | `SCREWS` | M2.5×6 / M3×6 螺丝（可选） | Optional Wafer-Head Screws | M2.5×6 (PCB) / M3×6 (屏背) | 五金件 | 4–6 | `P2`/`P3` & 屏背孔 | 外壳支持 0 螺丝卡扣装配 |
