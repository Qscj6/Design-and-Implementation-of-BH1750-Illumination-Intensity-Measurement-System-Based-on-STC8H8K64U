# STC8H8K64U 光照强度测量系统固件开发与编译烧录指南

**项目名称**：基于 STC8H8K64U 与 BH1750 的光照强度测量系统设计与实现  
**设 计 者**：24自动化1班 崔景洋 (2024413245)  
**主控芯片**：STC8H8K64U-45I-LQFP48 @ 24.000MHz 内部高精度 IRC  
**固件镜像**：`build/bh1750_light_meter.hex`（Flash 实占 `5,226 B / 8.0%`，栈余 `169 B`，Intel HEX 共 `14,797 B` / `335` 行）

---

## 一、 硬件引脚分配表（与 `stc8h_compat.h` 及终版原理图完全一致）

| 引脚编号 | 引脚名称 | 硬件网络标识 | 连接外设与电气功能说明 |
| :---: | :---: | :---: | :--- |
| **Pin 5** | `P1.0/RxD2` | `UART_RX` | UART2 串口接收（接 `J4.4`，9600bps 调试与物联网扩展） |
| **Pin 6** | `P1.1/TxD2` | `UART_TX` | UART2 串口发送（接 `J4.3`，周期上报 `LUX/LIM/ALM` 报文） |
| **Pin 8** | `P1.4/SDA` | `I2C_SDA` | I2C 双向数据线（接 `J2.4` BH1750 与 `J3.4` OLED，配 `R2` 4.7kΩ 上拉） |
| **Pin 9** | `P1.5/SCL` | `I2C_SCL` | I2C 时钟总线（接 `J2.3` BH1750 与 `J3.3` OLED，配 `R1` 4.7kΩ 上拉） |
| **Pin 13** | `UCap` | `UCAP` | 芯片内部稳压滤波输出（外接 `C4` 100nF 贴片电容至 GND） |
| **Pin 14** | `P5.4/NRST` | `NRST` | `S4` 硬件复位按键（低电平复位，外接 `R9` 10kΩ 上拉电阻至 3V3） |
| **Pin 15/16** | `Vcc/ADC_VRef+` | `3V3` | 芯片核心 3.3V 供电输入（就近并联 `C2` 10μF 与 `C9` 100nF 退耦电容） |
| **Pin 17** | `Gnd/AGnd` | `GND` | 芯片公共参考地平面 |
| **Pin 19/20** | `P3.0/P3.1` | `USB D-/D+` | 原生 USB 全速数据接口（经 `R5/R6` 22Ω 阻抗匹配接 Type-C `J1`） |
| **Pin 21** | `P3.2/INT0` | `ISP` | `S3` 一键下载按键（外接 `R10` 10kΩ 上拉，20ms 消抖落盘后 `IAP_CONTR=0x60` 软复位进 USB-HID 下载） |
| **Pin 22** | `P3.3/INT1` | `KEY_UP` | `S1` 报警阈值递增按键（短按 `+50 lx`，长按约 `1.2~1.4s` 加速至 `+500 lx`，限幅 `50~54000 lx`，片内 `P3PU` 上拉，停按约 `1.0s` 写 EEPROM） |
| **Pin 23** | `P3.4/T0` | `KEY_DN` | `S2` 报警阈值递减按键（短按 `-50 lx`，长按约 `1.2~1.4s` 加速至 `-500 lx`，限幅 `50~54000 lx`，片内 `P3PU` 上拉，停按约 `1.0s` 写 EEPROM） |
| **Pin 26** | `P3.5` | `LED_ALM` | `D1` 红色报警指示灯（经 `R3` 1kΩ 限流电阻，强推挽高电平点亮） |
| **Pin 27** | `P3.6` | `BUZZ` | 经 `R4` 1kΩ 驱动 `Q1` (SS8050) + 5V 有源蜂鸣器 `BZ1`（并接 `D3` 1N4148W 续流保护），高电平鸣叫 |

---

## 二、 核心算法与终版固件优化特性

1. **纯整数定点照度换算与 4 阶滑动平均滤波**：
   - BH1750 连续高分辨率模式（`0x10`，手册标称 `1～65535 lx` / `1 lx` 档位；默认 `MTreg=69` 下 16 位计数可换算上限 `54612 lx`）采用四舍五入定点公式 `Lux = (raw * 10UL + 6UL) / 12UL` 无浮点换算，依靠传感器硬件积分抑制 50/60Hz 工频频闪，再经 4 点环形滑动平均滤波 `(sum + 2UL) >> 2` 平滑帧间随机毛刺。
2. **15 lx 报警回差防抖（Hysteresis）**：
   - 滤波照度 `≥ threshold_lux` 时触发声光报警，仅当回落至 `< threshold_lux - 15 lx` 时解除，彻底消除临界光强处红灯与蜂鸣器的反复抖动。
3. **STC8H 片内 EEPROM 掉电保存阈值（IAP）**：
   - 通过 `IAP_DATA/ADDR/CMD/TRIG/CONTR` 与 `IAP_TPS = 24`（`@24.000 MHz`）读写第 0 扇区 `0x0000..0x0004`（含魔数 `0xA5/0x5A` 与异或校验），按键停止约 `1.0 s`（`25` 拍 × `~41 ms`）后自动延迟防磨损落盘，断电及 `S4` 复位后自动恢复设定阈值。
4. **OLED 清爽界面与实时占比进度条**：
   - 第 1 行居中显示无版本号标题 `Light Meter`；第 2、3 行 `Lux` 与 `Limit` 右对齐并自动去除前导零；第 4 行左侧显示 `NORMAL` / `ALARM!!`，右侧绘制 `64 px` 实时照度/阈值占比进度条 `oled_show_bar()`。

---

## 三、 系统运行核心流程图

```mermaid
graph TD
    Start([上电复位]) --> Init[GPIO/UART2初始化 & EEPROM读阈值 & 80ms自检 & 9脉冲I2C恢复]
    Init --> DevInit[OLED 0x78 / BH1750 0x10 初始化 & 绘制无前导零界面与进度条]
    DevInit --> LoopEntry((主循环入口: 初始化下方))
    LoopEntry --> KeyScan[scan_keys: S1/S2 短按±50 长按±500 / S3 ISP软复位 & 约1.0s延迟写EEPROM]
    KeyScan --> ReadLux[bh1750_read_lux & 4阶滑动平均滤波]
    ReadLux --> Comp{15lx回差判决:<br/>超限>=阈值 / <阈值-15?}
    Comp -- 报警 --> AlarmOn[P3.5=1 D1亮 / P3.6翻转蜂鸣 / OLED ALARM!!]
    Comp -- 正常 --> AlarmOff[P3.5=0 D1灭 / P3.6=0 静音 / OLED NORMAL]
    AlarmOn --> RefreshDisp[OLED去前导零数值+64px进度条刷新 & UART2 约1.0s遥测(实测1.02s)]
    AlarmOff --> RefreshDisp
    RefreshDisp --> Delay[30ms延时(实测~41ms/拍, ~205ms采样周期)]
    Delay --> LoopEntry
```

---

## 四、 编译构建与 STC-ISP 烧录

### 1. SDCC / Keil C51 双平台编译
源码通过 `src/stc8h_compat.h` 兼容 **SDCC 4.5.0** 与 **Keil uVision5 (C51)**。正式固件使用 SDCC 编译打包：
```powershell
sdcc -mmcs51 --model-small --std-c99 --out-fmt-ihx -Isrc src/main.c -o build/bh1750_light_meter.ihx
packihx build/bh1750_light_meter.ihx > build/bh1750_light_meter.hex
```
实测构建结果：`0 Error, 0 Warning`，Flash 跨度占用 `5,226 B`（`8.0%`），栈起始 `0x57`（剩余可用栈 `169 B`），Intel HEX 共 `335` 行（`14,797 B`，有效机器码 `5,221 B`）。

### 2. STC-ISP (V6.97C) 烧录步骤
1. 打开 **STC-ISP (V6.97C)**，芯片型号选 **`STC8H8K64U`**，用户运行内部 IRC 频率设 **`24.000 MHz`**，用户 EEPROM 保持 `0.5 K` 及以上。
2. **重要**：取消勾选硬件选项中的 **“复位脚用作I/O口”**，确保 `S4 (NRST)` 硬件复位按键生效；若希望以后重烧固件时也保留已存阈值，可同时取消勾选 **“下次下载用户程序时擦除用户EEPROM区”**。
3. 打开程序文件选择 `build/bh1750_light_meter.hex`。
4. 断电按住 **S3 (`ISP`)** 插入 Type-C 线（或运行中短按 `S3` 一键软复位），识别 `STC USB Writer (HID1)`（实测参考电压 `1190 mV`）后点击“下载/编程”即可完成烧录。
