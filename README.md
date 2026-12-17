<div align="center">

# 基于 STC8H8K64U 的 BH1750 光照强度测量系统设计与实现
### Design and Implementation of BH1750 Illumination Intensity Measurement System Based on STC8H8K64U

[![MCU](https://img.shields.io/badge/MCU-STC8H8K64U--45I--LQFP48-0066CC?style=flat-square)](#核心规格与引脚定义)
[![Sensor](https://img.shields.io/badge/Sensor-ROHM%20BH1750FVI%20(I2C)-16A34A?style=flat-square)](#核心规格与引脚定义)
[![PCB](https://img.shields.io/badge/PCB-V3.1%202--Layer%20ENIG%2080×60mm-D97706?style=flat-square)](#硬件设计与制造交付)
[![Firmware](https://img.shields.io/badge/Firmware-SDCC%204.5.0%20%7C%20Keil%20C51-7C3AED?style=flat-square)](#快速上手编译与烧录)
[![License](https://img.shields.io/badge/License-MIT-slate?style=flat-square)](LICENSE)

> **重庆工商大学 · 人工智能学院 · 2024 级自动化 1 班 · 课程设计结题开源仓库**  
> 本仓库完整开源**硬件原理图 / 2 层 1 μinch 沉金 PCB 制造文件（Gerber / ODB++ / BOM / 坐标 / 3D STEP）、STC8H8K64U C51 单片机固件源码与 HEX 镜像、50 页课程设计大论文、68 页 PCB 设计实验报告合订版、分次实验报告（1–8）、答辩 PPT 及实物演示视频**。

</div>

---

## 📖 项目简介 | Overview

针对传统光敏电阻（LDR）非线性严重、温漂明显及需繁琐人工标定的缺陷，本系统以国产增强型 1T 8051 微控制器 **STC8H8K64U-45I-LQFP48** 为主控核心，搭配 **ROHM BH1750FVI** 16 位数字式环境光强传感器与 **0.96 寸 SSD1306 I2C OLED** 显示屏，构建了一套紧凑化、模块化 USB 供电高精度光照强度测量与超限报警系统。

* **English Summary**: This project implements a compact, USB Type-C powered digital lux meter based on the **STC8H8K64U** 1T-8051 MCU (`24.000 MHz` internal calibrated IRC, native USB-HID ISP without an external crystal or CH340 bridge) and the **BH1750FVI** 16-bit ambient light sensor. Both the BH1750 module (`13.9×18.5 mm`) and 0.96" OLED (`27.7×27.9 mm`) plug directly into an **80×60 mm 2-layer 1 μinch ENIG PCB** without messy DuPont jumper wires. The firmware integrates pure-integer fixed-point rounding `Lux = (raw × 10 + 6) / 12`, 4-tap moving average filtering, 15 lx hysteresis alarm debouncing, short/long-press threshold tuning (`50~54000 lx`) persisted to internal IAP EEPROM, 9-pulse I2C bus deadlock recovery, and 27-byte UART2 telemetry (`9600 bps`), occupying only **5,226 B Flash (8.0%)**.

---

## ✨ 核心特性与工程亮点

1. **免杜邦线直插一体化沉金硬件（V3.1）**：实测 OLED（`GND-VDD-SCL-SDA`）与 BH1750（`VCC-ADDR-SCL-SDA-GND`）模块轮廓与真实引脚序，顶部规划专属丝印直插净空区；采用 **80.00 × 60.00 mm 双层 1 μinch 沉金（ENIG）工艺**，双面 GND 实心铺铜配 **30 个接地缝合过孔**，通过立创 EDA V4.1.105 **141 项 PCB DRC 全部 0 错 0 警**。
2. **极简免晶振 + 原生 USB-HID 下载架构**：启用 STC8H 出厂校准 **`24.000 MHz` 内部 IRC 时钟**，省去外部晶振及起振电容；利用 P3.0/P3.1 串联 22 Ω 匹配电阻直连 Type-C 16P（配双 5.1 kΩ CC 下拉），配合 **S3 一键软复位（`IAP_CONTR = 0x60`）**实现免拆线 USB-HID 极速烧录。
3. **纯整数定点四舍五入与 4 阶数字滤波**：规避 8051 浮点库开销，采用 **`Lux = (raw × 10 + 6) / 12`** 四舍五入换算（手册标称 `1~65535 lx` / `1 lx` 档；默认 `MTreg=69` 下 16 位计数可换算上限 `54612 lx`）；结合传感器 120 ms 硬件工频抑噪积分与 **4 阶环形滑动平均**（阶跃建立约 `0.8 s`）。
4. **15 lx 报警回差 + 掉电 EEPROM 记忆**：滤波照度 `≥ threshold_lux` 时触发 P3.5 红灯 `D1` 与 P3.6/SS8050+1N4148W 有源蜂鸣器 `BZ1` 声光报警，回落至 `< threshold_lux - 15 lx` 方可解除；S1/S2 支持短按 `±50 lx`、长按 `1.2~1.4 s` 加速至 `±500 lx`，停按约 `1.0 s` 自动校验写入 STC8H 片内 EEPROM。
5. **工业级总线容错与 27 字节串口遥测**：上电执行 **9 脉冲 SCL 释放恢复**解除 I2C 假死；J4（UART2 `9600 bps`）实测每 `1.02 s` 稳定上报 `LUX:xxxxx,LIM:xxxxx,ALM:0/1\r\n` 定长遥测报文，为智慧农业补光监测、博物馆文物照度监测（GB/T 23863—2024）与洁净车间监测（GB/T 50034—2024）预留物联网扩展接口。

---

## 📸 硬件实物与系统展示 | Showcase

| 正常测光（`128 lx / 800 lx / NORMAL`）与超限报警（`ALARM!!`）实拍 | 双层沉金 PCB 3D 装配视图（V3.1） |
| :---: | :---: |
| <img src="docs/images/board_normal_alarm.png" alt="Real board normal and alarm modes" width="100%"/> | <img src="docs/images/pcb_3d_preview.png" alt="PCB 3D preview" width="100%"/> |

| 系统总体架构框图 | 完整电路原理图（6 大规范功能分区） |
| :---: | :---: |
| <img src="docs/images/system_architecture.png" alt="System architecture" width="100%"/> | <img src="docs/images/schematic_full.png" alt="Full schematic" width="100%"/> |

| 立创 EDA PCB1 终版布局与 141 项 DRC 零错误实截 | 分层软件架构框图与 OLED `128×64` 界面设计图 |
| :---: | :---: |
| <img src="docs/images/pcb_layout_drc.png" alt="PCB layout and DRC zero errors" width="100%"/> | <img src="docs/images/oled_ui_layout.png" alt="OLED UI layout" width="100%"/> |

| CH340 USB-TTL (`COM11`) 与 OLED 同屏实时遥测验证 | 6 组多梯度照度实测一元线性回归拟合（`R² = 0.9971`） |
| :---: | :---: |
| <img src="docs/images/uart2_telemetry_live.png" alt="UART2 telemetry and OLED live verification" width="100%"/> | <img src="docs/images/linear_fit_r2.png" alt="Linear regression fit R2=0.9971" width="100%"/> |

> 🎬 **完整演示视频**：点击查看 [`media/demo_video.mp4`](media/demo_video.mp4)（涵盖上电自检、手掌遮光响应、阈值加减与长按加速、强光声光报警、断电重启 EEPROM 阈值恢复）。

---

## 🔌 核心规格与引脚定义

### 硬件电气与工艺规格
* **主控芯片**：`STC8H8K64U-45I-LQFP48`（1T 8051，24.000 MHz IRC，64 KB Flash / 8 KB SRAM，实占 **5,226 B / 8.0%**）
* **传感与显示**：`ROHM BH1750FVI`（7 位地址 `0x23`）+ `0.96" OLED SSD1306`（7 位地址 `0x3C`）共用 I2C 总线
* **PCB 工艺**：FR-4 双层板、`80.00 × 60.00 mm`、板厚 `1.6 mm`、铜厚 `1 oz`、表面处理 **`1 μinch` 沉金（ENIG）**、共 35 颗焊接器件
* **走线规则**：电源主干 `20~24 mil`（分支 `14 mil`）、信号线 `8~10 mil`、密集区最小间距 `6 mil`、双面实心 GND 铺铜 + `30` 个缝合过孔

### MCU 引脚映射表（与 `firmware/src/stc8h_compat.h` 及终版原理图完全一致）

| MCU 引脚 | 端口功能 | 网络标签 | 连接外设与电路说明 |
| :---: | :---: | :---: | :--- |
| **Pin 5** | `P1.0 / RxD2` | `UART_RX` | 接 `J4.4`（9600 bps 串口扩展接收） |
| **Pin 6** | `P1.1 / TxD2` | `UART_TX` | 接 `J4.3`（每 `~1.02 s` 上报 27 B `LUX/LIM/ALM` 遥测帧） |
| **Pin 8** | `P1.4 / SDA` | `I2C_SDA` | 共用 I2C 数据线（BH1750 `J2.4` & OLED `J3.4`，`R2` 4.7 kΩ 上拉） |
| **Pin 9** | `P1.5 / SCL` | `I2C_SCL` | 共用 I2C 时钟线（BH1750 `J2.3` & OLED `J3.3`，`R1` 4.7 kΩ 上拉） |
| **Pin 13** | `UCap` | `UCAP` | 内核稳压滤波脚（外接 `C4` 100 nF 至 GND） |
| **Pin 14** | `P5.4 / NRST` | `NRST` | `S4` 硬件复位按键（外接 `R9` 10 kΩ 上拉） |
| **Pin 19/20** | `P3.0 / P3.1` | `USB D-/D+` | 经 `R5/R6` 22 Ω 匹配电阻直连 Type-C `J1`（支持原生 USB-HID） |
| **Pin 21** | `P3.2 / INT0` | `ISP` | `S3` 一键下载按键（外接 `R10` 10 kΩ 上拉，软复位 `IAP_CONTR=0x60`） |
| **Pin 22** | `P3.3 / INT1` | `KEY_UP` | `S1` 阈值加键（短按 `+50 lx` / 长按 `+500 lx`，片内 `P3PU` 上拉） |
| **Pin 23** | `P3.4 / T0` | `KEY_DN` | `S2` 阈值减键（短按 `-50 lx` / 长按 `-500 lx`，片内 `P3PU` 上拉） |
| **Pin 26** | `P3.5` | `LED_ALM` | 经 `R3` 1 kΩ 驱动红灯 `D1`（强推挽高电平报警点亮） |
| **Pin 27** | `P3.6` | `BUZZ` | 经 `R4` 1 kΩ 驱动 `Q1` (SS8050) + 有源蜂鸣器 `BZ1`（并接 `D3` 1N4148W） |

---

## 📊 实测照度精度与线性拟合结果

在室内白光照明条件下，与手机照度计同平面比对测试 `6` 组不同照度梯度（阈值设定 `800 lx`）：

| 测试组 | 测试环境与工况 | 手机参考值 (lx) | 本机实测值 (lx) | 绝对偏差 Δ (lx) | 相对偏差 δ | 报警与响应状态 |
| :---: | :--- | :---: | :---: | :---: | :---: | :--- |
| **1** | 遮光暗处（手掌完全遮挡） | `4` | `2` | `-2` | — *(极低暗场量化区)* | `NORMAL`（绿灯亮、静音） |
| **2** | 室内弱光 / 背光阴影处 | `155` | `146` | `-9` | `-5.81%` | `NORMAL`（读数稳定） |
| **3** | 室内日常照明桌面 | `307` | `296` | `-11` | `-3.58%` | `NORMAL`（无频闪跳变） |
| **4** | 台灯近照 / 靠窗强自然光 | `436` | `465` | `+29` | `+6.65%` | `NORMAL`（平滑跟踪） |
| **5** | 同平面贴近对比实测 | `495` | `486` | `-9` | `-1.82%` | `NORMAL`（同框拍照核验） |
| **6** | 手机手电筒直射（超限测试） | `890` | `871` | `-19` | `-2.13%` | **`ALARM!!`**（D1亮 + 蜂鸣器响） |

* **统计结论**：第 2–6 组有效光照段平均绝对相对偏差为 **`4.00%`**（单点最大 `+6.65%`）；全部 6 组一元线性回归方程 `y = 0.9884x + 0.92`，**`R² = 0.9971`**（剔除暗场点后 `R² = 0.9955`）。

---

## 🚀 快速上手：编译、烧录与串口遥测

### 1. 固件编译（SDCC 4.5.0 / Keil C51 双兼容）
源码通过 [`firmware/src/stc8h_compat.h`](firmware/src/stc8h_compat.h) 同时兼容 SDCC 与 Keil C51。使用 SDCC 编译生成 HEX：
```powershell
cd firmware
sdcc -mmcs51 --model-small --std-c99 --opt-code-size -Isrc src/main.c -o build/bh1750_light_meter.ihx
packihx build/bh1750_light_meter.ihx > build/bh1750_light_meter.hex
```
编译实测：`0 Error, 0 Warning`，Flash 跨度 `5,226 B`（`0x0000~0x1469`，`8.0%`），栈余 `169 B`，HEX 共 `335` 行（`0146A`）。

### 2. STC-ISP (V6.97C) 免拆线 USB-HID 烧录
<details>
<summary>点击展开 STC-ISP 烧录参数与实物烧录实截</summary>

1. 芯片型号选择 **`STC8H8K64U`**，IRC 运行频率设定 **`24.000 MHz`**，用户 EEPROM 大小保持 `0.5 K` 及以上；
2. **务必取消勾选**“复位脚用作 I/O 口”（保证 `S4` 硬件复位键有效）；若需保留已保存阈值可同时取消勾选“下次下载时擦除用户 EEPROM 区”；
3. 打开固件 [`firmware/build/bh1750_light_meter.hex`](firmware/build/bh1750_light_meter.hex)；
4. 断电按住 **`S3 (ISP)`** 插入 Type-C 线（或上电后短按 `S3` 一键软复位），待识别 `STC USB Writer (HID1)` 后点击“下载/编程”。

<img src="docs/images/stcisp_flash_ok.png" alt="STC-ISP flashing screenshot" width="75%"/>

</details>

### 3. UART2 串口遥测报文格式
通过板载 `J4` 引出 `UART_TX (P1.1)`，`9600 bps, 8N1`，每 `5` 次采样（实测约 `1.02 s`）固定输出 `27` 字节 ASCII 帧：
```text
LUX:00142,LIM:00800,ALM:0\r\n
```

---

## 📁 仓库目录结构 | Repository Structure

```text
├── README.md                          # 项目中英文总览与工程文档（本文件）
├── LICENSE                            # MIT 开源协议
├── .gitignore                         # 屏蔽 SDCC/Keil 中间文件与 Office 临时锁文件
├── firmware/                          # 单片机固件工程（SDCC & Keil C51 双兼容）
│   ├── README.md                      # 固件引脚、算法、编译与烧录专项指南
│   ├── .vscode/                       # VS Code SDCC 一键编译与智能提示配置
│   ├── build/bh1750_light_meter.hex   # 终版固件 HEX 镜像（5,226 B Flash）
│   └── src/
│       ├── main.c                     # 主控、BH1750/OLED 驱动、滤波、EEPROM 与 UART2
│       └── stc8h_compat.h             # STC8H SFR 寄存器定义与 SDCC/Keil 兼容层
├── hardware/                          # 硬件原理图、PCB 生产制造与 3D 机械模型（V3.1）
│   ├── schematics/                    # 高清矢量 PDF 原理图 & PCB 版图
│   ├── manufacturing/                 # 嘉立创直接下单包（Gerber_PCB1.zip / ODB++ / BOM / 坐标 / 分层 Gerber）
│   └── 3d_model/                      # 整板 3D STEP 模型与渲染预览图
├── docs/                              # 全套课程设计文档与高质量展示图
│   ├── thesis/                        # 课程设计大论文（50 页 A4，含目录、文献上角标、拟合分析与源码）
│   ├── pcb_lab_reports/               # PCB 设计实验报告合订版（68 页）及分次实验报告（1–8）
│   ├── presentation/                  # 12 页结题答辩 PPTX 与 4 分钟逐字稿 + 19 题应答清单
│   ├── guides/                        # V3.1 沉金板焊接工艺与分段验收总计划
│   └── images/                        # 仓库 README 引用高清实拍图、仿真图与实测图
└── media/
    └── demo_video.mp4                 # 55 秒整机功能完整实拍演示视频
```

* 📘 **在线/下载查阅文档**：
  * [课程设计大论文 PDF（50 页）](docs/thesis/基于STC8H8K64U的BH1750光照强度测量系统设计与实现%28课程设计大论文%29.pdf)
  * [PCB 设计实验报告合订版 PDF（68 页）](docs/pcb_lab_reports/崔景洋_2024413245_PCB设计实验报告%28合订版%29.pdf)
  * [结题答辩 PPTX（12 页）](docs/presentation/基于STC8H8K64U与BH1750的光照强度测量系统设计与实现%28答辩PPT%29.pptx)
  * [答辩自述逐字稿与高频提问应答清单](docs/presentation/答辩自述逐字稿与高频提问应答清单.md)
  * [嘉立创 Gerber 生产压缩包](hardware/manufacturing/Gerber_PCB1.zip) | [BOM 物料清单](hardware/manufacturing/BOM_P1_PCB1.xlsx) | [3D STEP 模型](hardware/3d_model/3D_PCB1_V3.1.step)

---

## 📄 开源协议与致谢 | License & Acknowledgments

* 本项目基于 **[MIT License](LICENSE)** 开源，欢迎电子工程与单片机课程学习者参考硬件布线、软件模拟 I2C 容错及工程文档规范。
* **作者**：崔景洋（重庆工商大学人工智能学院 2024 级自动化 1 班，GitHub: [@Qscj6](https://github.com/Qscj6)）
* **指导教师**：刘永贵 老师
