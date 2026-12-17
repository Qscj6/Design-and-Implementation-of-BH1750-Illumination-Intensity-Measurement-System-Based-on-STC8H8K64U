/*
 * ============================================================================
 * 项目名称：基于 STC8H8K64U 与 BH1750 的光照强度测量系统设计与实现
 * 设 计 者：24自动化1班 崔景洋 (2024413245)
 * 主控芯片：STC8H8K64U-45I-LQFP48 @ 24.000MHz (内部高精度 IRC)
 * 编译环境：兼容 VS Code (SDCC 开源编译器) 与 Keil C51
 * ============================================================================
 * 硬件引脚对应关系 (STC8H8K64U-45I-LQFP48, 立创编号 C3013145)：
 *   - Pin 5  (P1.0/RxD2)  : UART_RX (UART2 调试串口接收，接 J4.4)
 *   - Pin 6  (P1.1/TxD2)  : UART_TX (UART2 调试串口发送，接 J4.3，9600bps 上报)
 *   - Pin 8  (P1.4/SDA)   : I2C_SDA (连接 J2 BH1750 与 J3 0.96寸 OLED 的 SDA)
 *   - Pin 9  (P1.5/SCL)   : I2C_SCL (连接 J2 BH1750 与 J3 0.96寸 OLED 的 SCL)
 *   - Pin 14 (P5.4/NRST)  : S4 (硬件复位按键，低电平复位)
 *   - Pin 19/20 (P3.0/P3.1): 原生 USB D-/D+ (经 R5/R6 22Ω 接 Type-C J1，免转串口芯片下载)
 *   - Pin 21 (P3.2/INT0)  : S3 (ISP 按键，上电前按住或运行中按下可一键进入 USB-HID 下载模式)
 *   - Pin 22 (P3.3/INT1)  : S1 (KEY_UP，报警阈值增加按键，低电平有效)
 *   - Pin 23 (P3.4/T0)    : S2 (KEY_DN，报警阈值减小按键，低电平有效)
 *   - Pin 26 (P3.5)       : LED_ALM (超限报警红灯 D1 1206，高电平点亮)
 *   - Pin 27 (P3.6)       : BUZZ    (有源蜂鸣器驱动 Q1 SS8050 + D3 1N4148W 续流保护，高电平鸣叫)
 * ============================================================================
 */

#include "stc8h_compat.h"

/* ==================== 系统参数宏定义 ==================== */
#define DEFAULT_LUX_THRESHOLD   800U    /* 默认光照报警阈值：800 lx */
#define LUX_STEP                50U     /* 短按阈值调整步长：50 lx  */
#define LUX_STEP_FAST           500U    /* 长按约 1.2~1.4s 加速步长：500 lx */
#define LUX_MIN                 50U     /* 阈值下限：50 lx          */
#define LUX_MAX                 54000U  /* 阈值上限：54000 lx (BH1750 16位计数换算上限 54612 lx) */
#define LUX_HYSTERESIS          15U     /* 报警解除回差：15 lx (防临界抖动) */

#define EEPROM_BASE_ADDR        0x0000U /* STC8H 片内 EEPROM 第 0 扇区首地址 */
#define EEPROM_MAGIC_0          0xA5U   /* EEPROM 有效标志字节 0 */
#define EEPROM_MAGIC_1          0x5AU   /* EEPROM 有效标志字节 1 */
#define IAP_CMD_IDLE            0x00U
#define IAP_CMD_READ            0x01U
#define IAP_CMD_PROGRAM         0x02U
#define IAP_CMD_ERASE           0x03U
#define IAP_TPS_24MHZ           24U     /* 24.000MHz 系统时钟对应 IAP_TPS */

#define OLED_I2C_ADDR           0x78    /* SSD1306 8位写地址 (7位 0x3C << 1) */
#define BH1750_ADDR_LOW         0x46    /* BH1750 ADDR=0 写地址 (7位 0x23 << 1) */
#define BH1750_ADDR_HIGH        0xB8    /* BH1750 ADDR=1 写地址 (7位 0x5C << 1) */

/* ==================== 全局变量 ==================== */
static uint8_t g_i2c_mode = 1;          /* 1: P1.4(Pin8 SDA)/P1.5(Pin9 SCL, 本板标准), 0/2: 兼容探测 */
static uint8_t g_bh1750_addr = BH1750_ADDR_LOW;
static uint16_t g_last_valid_lux = 0;

/* ==================== 软件延时函数 (@24.000MHz) ==================== */
void delay_us_i2c(void)
{
    uint8_t i = 18;
    while (--i);
}

void delay_ms(uint16_t ms)
{
    uint8_t i, j;
    while (ms--) {
        i = 24;
        do {
            j = 195;
            do {
                NOP();
            } while (--j);
        } while (--i);
    }
}

/* ==================== 自适应 I2C 底层驱动 (含总线恢复) ==================== */
static void sda_set(uint8_t val)
{
    if (g_i2c_mode == 0) {
        P4_7 = (val != 0);
    } else if (g_i2c_mode == 1) {
        P1_4 = (val != 0);
    } else {
        P4_4 = (val != 0);
    }
}

static void scl_set(uint8_t val)
{
    if (g_i2c_mode == 0) {
        P1_4 = (val != 0);
    } else {
        P1_5 = (val != 0);
    }
}

static uint8_t sda_read(void)
{
    if (g_i2c_mode == 0) return P4_7;
    if (g_i2c_mode == 1) return P1_4;
    return P4_4;
}

void i2c_start(void)
{
    sda_set(1);
    scl_set(1);
    delay_us_i2c();
    sda_set(0);
    delay_us_i2c();
    scl_set(0);
}

void i2c_stop(void)
{
    scl_set(0);
    sda_set(0);
    delay_us_i2c();
    scl_set(1);
    delay_us_i2c();
    sda_set(1);
    delay_us_i2c();
}

/* 9 脉冲 I2C 总线恢复：释放被从机意外拉低锁死的 SDA 数据线 */
void i2c_bus_recover(void)
{
    uint8_t i;
    sda_set(1);
    for (i = 0; i < 9; i++) {
        scl_set(0);
        delay_us_i2c();
        scl_set(1);
        delay_us_i2c();
    }
    i2c_stop();
}

/* 发送一个字节，返回 1 表示收到从机 ACK (低电平)，0 表示无应答 */
uint8_t i2c_write_byte(uint8_t dat)
{
    uint8_t i;
    uint8_t ack;
    for (i = 0; i < 8; i++) {
        sda_set((dat & 0x80) ? 1 : 0);
        delay_us_i2c();
        scl_set(1);
        delay_us_i2c();
        scl_set(0);
        dat <<= 1;
    }
    sda_set(1); /* 释放 SDA 读取 ACK */
    delay_us_i2c();
    scl_set(1);
    delay_us_i2c();
    ack = (sda_read() == 0) ? 1 : 0;
    scl_set(0);
    return ack;
}

uint8_t i2c_read_byte(uint8_t send_ack)
{
    uint8_t i, dat = 0;
    sda_set(1);
    for (i = 0; i < 8; i++) {
        dat <<= 1;
        scl_set(1);
        delay_us_i2c();
        if (sda_read()) {
            dat |= 0x01;
        }
        scl_set(0);
        delay_us_i2c();
    }
    sda_set(send_ack ? 0 : 1);
    delay_us_i2c();
    scl_set(1);
    delay_us_i2c();
    scl_set(0);
    sda_set(1);
    return dat;
}

/*
 * V1/V2 工程兼容探测：V3.1 终版固定使用 Mode 1 (Pin8 P1.4 SDA / Pin9 P1.5 SCL)，
 * 保留 Mode 0/2 仅用于兼容早期原型板脚位定义，未命中时自动回落至 Mode 1。
 */
void i2c_auto_probe(void)
{
    static const uint8_t order[3] = {1, 0, 2};
    uint8_t idx;
    for (idx = 0; idx < 3; idx++) {
        uint8_t ok = 0;
        g_i2c_mode = order[idx];
        i2c_bus_recover();
        i2c_start();
        if (i2c_write_byte(OLED_I2C_ADDR)) ok = 1;
        i2c_stop();

        i2c_start();
        if (i2c_write_byte(BH1750_ADDR_LOW)) {
            g_bh1750_addr = BH1750_ADDR_LOW;
            ok = 1;
        }
        i2c_stop();

        if (ok) return;
    }
    /* 默认回到 STC8H8K64U-LQFP48 本板物理引脚 Pin8(P1.4 SDA) / Pin9(P1.5 SCL) */
    g_i2c_mode = 1;
}

/* ==================== UART2 (P1.0/P1.1 -> J4) 9600bps 串口遥测 ==================== */
void uart2_init(void)
{
    /* S2_S=0: UART2 默认映射到 P1.0(RxD2) / P1.1(TxD2) */
    P_SW2 &= (uint8_t)(~0x01);
    S2CON = 0x50;       /* 8 位可变波特率模式, 允许接收 */
    AUXR |= 0x04;       /* Timer2 工作在 1T 模式 */
    T2H = 0xFD;         /* 24.000MHz 下 9600bps 重装值: 65536 - 625 = 64911 (0xFD8F) */
    T2L = 0x8F;
    AUXR |= 0x10;       /* 启动 Timer2 */
}

void uart2_send_byte(uint8_t c)
{
    S2BUF = c;
    while ((S2CON & 0x02) == 0);
    S2CON &= (uint8_t)(~0x02);
}

void uart2_send_str(const char *s)
{
    while (*s) {
        uart2_send_byte((uint8_t)(*s++));
    }
}

void uart2_send_uint5(uint16_t num)
{
    uart2_send_byte((uint8_t)('0' + (num / 10000U) % 10U));
    uart2_send_byte((uint8_t)('0' + (num / 1000U)  % 10U));
    uart2_send_byte((uint8_t)('0' + (num / 100U)   % 10U));
    uart2_send_byte((uint8_t)('0' + (num / 10U)    % 10U));
    uart2_send_byte((uint8_t)('0' + (num % 10U)));
}

void uart2_report_status(uint16_t lux, uint16_t limit, uint8_t alarm)
{
    uart2_send_str("LUX:");
    uart2_send_uint5(lux);
    uart2_send_str(",LIM:");
    uart2_send_uint5(limit);
    uart2_send_str(",ALM:");
    uart2_send_byte(alarm ? '1' : '0');
    uart2_send_str("\r\n");
}

/* ==================== BH1750 光照传感器驱动与 4 阶滑动平均滤波 ==================== */
void bh1750_write_cmd(uint8_t cmd)
{
    i2c_start();
    i2c_write_byte(g_bh1750_addr);
    i2c_write_byte(cmd);
    i2c_stop();
}

void bh1750_init(void)
{
    /* 自动检测 ADDR=0 (0x46) 或 ADDR=1 (0xB8) */
    i2c_start();
    if (i2c_write_byte(BH1750_ADDR_LOW)) {
        g_bh1750_addr = BH1750_ADDR_LOW;
        i2c_stop();
    } else {
        i2c_stop();
        i2c_start();
        if (i2c_write_byte(BH1750_ADDR_HIGH)) {
            g_bh1750_addr = BH1750_ADDR_HIGH;
        }
        i2c_stop();
    }
    bh1750_write_cmd(0x01); /* Power On */
    bh1750_write_cmd(0x10); /* 连续高分辨率模式 (1 lx 精度, 测量时间 ~120ms) */
}

uint16_t bh1750_read_lux(void)
{
    uint8_t msb, lsb;
    uint32_t raw;
    i2c_start();
    if (!i2c_write_byte(g_bh1750_addr | 0x01)) {
        i2c_stop();
        /* 从机无应答时尝试一次总线恢复并保持上次有效读数 */
        i2c_bus_recover();
        bh1750_write_cmd(0x01);
        bh1750_write_cmd(0x10);
        return g_last_valid_lux;
    }
    msb = i2c_read_byte(1); /* 发送 ACK */
    lsb = i2c_read_byte(0); /* 发送 NACK */
    i2c_stop();

    raw = ((uint32_t)msb << 8) | lsb;
    /* 默认 MTreg=69，raw=65535 对应 54612.5 lx，四舍五入输出 54613 lx；阈值上限取 54000 lx 留余量 */
    g_last_valid_lux = (uint16_t)((raw * 10UL + 6UL) / 12UL);
    return g_last_valid_lux;
}

/* 4 阶滑动平均数字滤波：与 BH1750 硬件积分配合，平滑帧间随机波动与毛刺 */
uint16_t lux_moving_avg_filter(uint16_t raw_lux)
{
    static uint16_t s_buf[4] = {0, 0, 0, 0};
    static uint8_t s_idx = 0;
    static uint8_t s_inited = 0;
    uint32_t sum;

    if (!s_inited) {
        s_buf[0] = raw_lux;
        s_buf[1] = raw_lux;
        s_buf[2] = raw_lux;
        s_buf[3] = raw_lux;
        s_inited = 1;
        return raw_lux;
    }

    s_buf[s_idx] = raw_lux;
    s_idx = (uint8_t)((s_idx + 1U) & 0x03U);
    sum = (uint32_t)s_buf[0] + (uint32_t)s_buf[1] + (uint32_t)s_buf[2] + (uint32_t)s_buf[3];
    return (uint16_t)((sum + 2UL) >> 2);
}

/* ==================== 0.96寸 OLED (SSD1306) 显示屏驱动 ==================== */
/* 精简标准 8x16 ASCII 点阵字库 (涵盖实验所需全部字符) */
static const uint8_t CODE_MEM font8x16[][16] = {
    /* 0: ' ' */ {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    /* 1: '0' */ {0x00,0xE0,0x10,0x08,0x08,0x10,0xE0,0x00,0x00,0x0F,0x10,0x20,0x20,0x10,0x0F,0x00},
    /* 2: '1' */ {0x00,0x10,0x10,0xF8,0x00,0x00,0x00,0x00,0x00,0x20,0x20,0x3F,0x20,0x20,0x00,0x00},
    /* 3: '2' */ {0x00,0x70,0x08,0x08,0x08,0x88,0x70,0x00,0x00,0x30,0x28,0x24,0x22,0x21,0x30,0x00},
    /* 4: '3' */ {0x00,0x30,0x08,0x88,0x88,0x48,0x30,0x00,0x00,0x18,0x20,0x20,0x20,0x11,0x0E,0x00},
    /* 5: '4' */ {0x00,0x00,0xC0,0x20,0x10,0xF8,0x00,0x00,0x00,0x07,0x04,0x24,0x24,0x3F,0x24,0x00},
    /* 6: '5' */ {0x00,0xF8,0x08,0x88,0x88,0x08,0x08,0x00,0x00,0x19,0x21,0x20,0x20,0x11,0x0E,0x00},
    /* 7: '6' */ {0x00,0xE0,0x10,0x88,0x88,0x18,0x00,0x00,0x00,0x0F,0x11,0x20,0x20,0x11,0x0E,0x00},
    /* 8: '7' */ {0x00,0x38,0x08,0x08,0xC8,0x38,0x08,0x00,0x00,0x00,0x00,0x3F,0x00,0x00,0x00,0x00},
    /* 9: '8' */ {0x00,0x70,0x88,0x08,0x08,0x88,0x70,0x00,0x00,0x1C,0x22,0x21,0x21,0x22,0x1C,0x00},
    /* 10:'9' */ {0x00,0xE0,0x10,0x08,0x08,0x10,0xE0,0x00,0x00,0x00,0x31,0x22,0x22,0x11,0x0F,0x00},
    /* 11:':' */ {0x00,0x00,0x00,0xC0,0xC0,0x00,0x00,0x00,0x00,0x00,0x00,0x30,0x30,0x00,0x00,0x00},
    /* 12:'.' */ {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x30,0x30,0x00,0x00,0x00,0x00,0x00},
    /* 13:'!' */ {0x00,0x00,0x00,0xF8,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x33,0x00,0x00,0x00,0x00},
    /* 14:'A' */ {0x00,0x00,0xC0,0x38,0xE0,0x00,0x00,0x00,0x20,0x3C,0x23,0x02,0x02,0x27,0x38,0x20},
    /* 15:'L' */ {0x08,0xF8,0x08,0x00,0x00,0x00,0x00,0x00,0x20,0x3F,0x20,0x20,0x20,0x20,0x30,0x00},
    /* 16:'M' */ {0x08,0xF8,0xF8,0x00,0xF8,0xF8,0x08,0x00,0x20,0x3F,0x00,0x3F,0x00,0x3F,0x20,0x00},
    /* 17:'N' */ {0x08,0xF8,0x30,0xC0,0x00,0x08,0xF8,0x08,0x20,0x3F,0x20,0x00,0x07,0x18,0x3F,0x00},
    /* 18:'O' */ {0xE0,0x10,0x08,0x08,0x10,0xE0,0x00,0x00,0x0F,0x10,0x20,0x20,0x10,0x0F,0x00,0x00},
    /* 19:'R' */ {0x08,0xF8,0x88,0x88,0x88,0x70,0x00,0x00,0x20,0x3F,0x20,0x00,0x03,0x0C,0x30,0x20},
    /* 20:'S' */ {0x00,0x70,0x88,0x08,0x08,0x08,0x38,0x00,0x00,0x38,0x20,0x21,0x21,0x22,0x1C,0x00},
    /* 21:'V' */ {0x08,0x78,0x88,0x00,0x00,0xC8,0x38,0x08,0x00,0x00,0x07,0x38,0x0E,0x01,0x00,0x00},
    /* 22:'a' */ {0x00,0x00,0x80,0x80,0x80,0x00,0x00,0x00,0x00,0x19,0x24,0x22,0x22,0x3F,0x20,0x00},
    /* 23:'e' */ {0x00,0x00,0x80,0x80,0x80,0x00,0x00,0x00,0x00,0x1F,0x22,0x22,0x22,0x22,0x13,0x00},
    /* 24:'g' */ {0x00,0x00,0x80,0x80,0x80,0x80,0x00,0x00,0x00,0x6B,0x94,0x94,0x94,0x7F,0x00,0x00},
    /* 25:'h' */ {0x08,0xF8,0x00,0x80,0x80,0x00,0x00,0x00,0x20,0x3F,0x21,0x00,0x00,0x3F,0x20,0x00},
    /* 26:'i' */ {0x00,0x80,0x98,0x98,0x00,0x00,0x00,0x00,0x00,0x20,0x20,0x3F,0x20,0x20,0x00,0x00},
    /* 27:'l' */ {0x00,0x08,0x08,0xF8,0x00,0x00,0x00,0x00,0x00,0x20,0x20,0x3F,0x20,0x20,0x00,0x00},
    /* 28:'m' */ {0x80,0x80,0x80,0x80,0x80,0x80,0x00,0x00,0x20,0x3F,0x20,0x3F,0x20,0x3F,0x20,0x00},
    /* 29:'r' */ {0x80,0x80,0x00,0x80,0x80,0x80,0x00,0x00,0x20,0x3F,0x21,0x00,0x00,0x01,0x00,0x00},
    /* 30:'t' */ {0x00,0x80,0x80,0xE0,0x80,0x80,0x00,0x00,0x00,0x00,0x00,0x1F,0x20,0x20,0x00,0x00},
    /* 31:'u' */ {0x80,0x80,0x00,0x00,0x80,0x80,0x00,0x00,0x00,0x1F,0x20,0x20,0x10,0x3F,0x20,0x00},
    /* 32:'x' */ {0x00,0x80,0x80,0x00,0x80,0x80,0x00,0x00,0x00,0x20,0x31,0x0E,0x31,0x20,0x00,0x00}
};

static uint8_t char_to_glyph_index(char c)
{
    if (c >= '0' && c <= '9') return (uint8_t)(1 + (c - '0'));
    switch (c) {
        case ':': return 11;
        case '.': return 12;
        case '!': return 13;
        case 'A': return 14;
        case 'L': return 15;
        case 'M': return 16;
        case 'N': return 17;
        case 'O': return 18;
        case 'R': return 19;
        case 'S': return 20;
        case 'V': return 21;
        case 'a': return 22;
        case 'e': return 23;
        case 'g': return 24;
        case 'h': return 25;
        case 'i': return 26;
        case 'l': return 27;
        case 'm': return 28;
        case 'r': return 29;
        case 't': return 30;
        case 'u': return 31;
        case 'x': return 32;
        default:  return 0;
    }
}

void oled_write_cmd(uint8_t cmd)
{
    i2c_start();
    i2c_write_byte(OLED_I2C_ADDR);
    i2c_write_byte(0x00); /* Co=0, D/C#=0 (Command) */
    i2c_write_byte(cmd);
    i2c_stop();
}

void oled_write_data(uint8_t dat)
{
    i2c_start();
    i2c_write_byte(OLED_I2C_ADDR);
    i2c_write_byte(0x40); /* Co=0, D/C#=1 (Data) */
    i2c_write_byte(dat);
    i2c_stop();
}

void oled_set_pos(uint8_t x, uint8_t page)
{
    oled_write_cmd(0xB0 + page);
    oled_write_cmd(((x & 0xF0) >> 4) | 0x10);
    oled_write_cmd(x & 0x0F);
}

void oled_clear(void)
{
    uint8_t page, col;
    for (page = 0; page < 8; page++) {
        oled_set_pos(0, page);
        i2c_start();
        i2c_write_byte(OLED_I2C_ADDR);
        i2c_write_byte(0x40);
        for (col = 0; col < 128; col++) {
            i2c_write_byte(0x00);
        }
        i2c_stop();
    }
}

void oled_init(void)
{
    delay_ms(100);
    oled_write_cmd(0xAE); /* 关闭显示 */
    oled_write_cmd(0x20); /* 设置内存寻址模式 */
    oled_write_cmd(0x10); /* 页寻址模式 */
    oled_write_cmd(0xB0);
    oled_write_cmd(0xC8); /* 行扫描方向 */
    oled_write_cmd(0x00);
    oled_write_cmd(0x10);
    oled_write_cmd(0x40);
    oled_write_cmd(0x81); /* 对比度设置 */
    oled_write_cmd(0xCF);
    oled_write_cmd(0xA1); /* 段重映射 */
    oled_write_cmd(0xA6); /* 正常显示 */
    oled_write_cmd(0xA8); /* 多路复用率 */
    oled_write_cmd(0x3F); /* 1/64 duty */
    oled_write_cmd(0xA4);
    oled_write_cmd(0xD3);
    oled_write_cmd(0x00);
    oled_write_cmd(0xD5);
    oled_write_cmd(0xF0);
    oled_write_cmd(0xD9);
    oled_write_cmd(0x22);
    oled_write_cmd(0xDA);
    oled_write_cmd(0x12);
    oled_write_cmd(0xDB);
    oled_write_cmd(0x20);
    oled_write_cmd(0x8D); /* 开启电荷泵 */
    oled_write_cmd(0x14);
    oled_write_cmd(0xAF); /* 开启显示 */
    oled_clear();
}

void oled_show_char(uint8_t x, uint8_t page, char c)
{
    uint8_t idx = char_to_glyph_index(c);
    uint8_t i;
    oled_set_pos(x, page);
    for (i = 0; i < 8; i++) {
        oled_write_data(font8x16[idx][i]);
    }
    oled_set_pos(x, page + 1);
    for (i = 0; i < 8; i++) {
        oled_write_data(font8x16[idx][i + 8]);
    }
}

void oled_show_str(uint8_t x, uint8_t page, const char *str)
{
    while (*str) {
        if (x > 120) break;
        oled_show_char(x, page, *str++);
        x += 8;
    }
}

/* 右对齐显示 0~65535 整数，自动去除前导零（如 "  800" / "    2"） */
void oled_show_uint5(uint8_t x, uint8_t page, uint16_t num)
{
    char buf[6];
    uint8_t i;
    buf[0] = (char)('0' + (num / 10000U) % 10U);
    buf[1] = (char)('0' + (num / 1000U)  % 10U);
    buf[2] = (char)('0' + (num / 100U)   % 10U);
    buf[3] = (char)('0' + (num / 10U)    % 10U);
    buf[4] = (char)('0' + (num % 10U));
    buf[5] = '\0';
    for (i = 0; i < 4; i++) {
        if (buf[i] == '0') {
            buf[i] = ' ';
        } else {
            break;
        }
    }
    oled_show_str(x, page, buf);
}

/* 在 OLED 底部右侧 (x=58..125, Page 6~7) 绘制实时照度占比进度条 (64px 内宽) */
void oled_show_bar(uint16_t lux, uint16_t limit)
{
    uint8_t fill_w;
    uint8_t col;
    uint8_t b;

    if (limit == 0U || lux >= limit) {
        fill_w = 64;
    } else {
        fill_w = (uint8_t)(((uint32_t)lux * 64UL) / (uint32_t)limit);
        if (fill_w > 64) {
            fill_w = 64;
        }
    }

    /* 绘制进度条上半部 (Page 6: 上框线 bit2=0x04, 填充 bit4..7=0xF0) */
    oled_set_pos(58, 6);
    i2c_start();
    i2c_write_byte(OLED_I2C_ADDR);
    i2c_write_byte(0x40);
    for (col = 0; col < 68; col++) {
        if (col == 0 || col == 67) {
            b = 0xFC;
        } else if (col >= 2 && col < (uint8_t)(2 + fill_w)) {
            b = 0xF4;
        } else {
            b = 0x04;
        }
        i2c_write_byte(b);
    }
    i2c_stop();

    /* 绘制进度条下半部 (Page 7: 下框线 bit5=0x20, 填充 bit0..3=0x0F) */
    oled_set_pos(58, 7);
    i2c_start();
    i2c_write_byte(OLED_I2C_ADDR);
    i2c_write_byte(0x40);
    for (col = 0; col < 68; col++) {
        if (col == 0 || col == 67) {
            b = 0x3F;
        } else if (col >= 2 && col < (uint8_t)(2 + fill_w)) {
            b = 0x2F;
        } else {
            b = 0x20;
        }
        i2c_write_byte(b);
    }
    i2c_stop();
}

/* ==================== STC8H 片内 EEPROM (IAP) 掉电保存驱动 ==================== */
static void iap_idle(void)
{
    IAP_CONTR = 0x00;
    IAP_CMD   = IAP_CMD_IDLE;
    IAP_TRIG  = 0x00;
    IAP_ADDRH = 0x80;
    IAP_ADDRL = 0x00;
}

static uint8_t iap_read_byte(uint16_t addr)
{
    uint8_t dat;
    IAP_CONTR = 0x80;
    IAP_TPS   = IAP_TPS_24MHZ;
    IAP_CMD   = IAP_CMD_READ;
    IAP_ADDRL = (uint8_t)(addr & 0xFFU);
    IAP_ADDRH = (uint8_t)(addr >> 8);
    IAP_TRIG  = 0x5A;
    IAP_TRIG  = 0xA5;
    NOP();
    NOP();
    dat = IAP_DATA;
    iap_idle();
    return dat;
}

static void iap_program_byte(uint16_t addr, uint8_t dat)
{
    IAP_CONTR = 0x80;
    IAP_TPS   = IAP_TPS_24MHZ;
    IAP_CMD   = IAP_CMD_PROGRAM;
    IAP_ADDRL = (uint8_t)(addr & 0xFFU);
    IAP_ADDRH = (uint8_t)(addr >> 8);
    IAP_DATA  = dat;
    IAP_TRIG  = 0x5A;
    IAP_TRIG  = 0xA5;
    NOP();
    NOP();
    iap_idle();
}

static void iap_erase_sector(uint16_t addr)
{
    IAP_CONTR = 0x80;
    IAP_TPS   = IAP_TPS_24MHZ;
    IAP_CMD   = IAP_CMD_ERASE;
    IAP_ADDRL = (uint8_t)(addr & 0xFFU);
    IAP_ADDRH = (uint8_t)(addr >> 8);
    IAP_TRIG  = 0x5A;
    IAP_TRIG  = 0xA5;
    NOP();
    NOP();
    iap_idle();
}

/* 上电从 EEPROM 读取上次保存的报警阈值，校验失败时回退默认值 800 lx */
uint16_t eeprom_load_threshold(void)
{
    uint8_t m0, m1, hi, lo, chk;
    uint16_t val;

    m0  = iap_read_byte(EEPROM_BASE_ADDR + 0U);
    m1  = iap_read_byte(EEPROM_BASE_ADDR + 1U);
    hi  = iap_read_byte(EEPROM_BASE_ADDR + 2U);
    lo  = iap_read_byte(EEPROM_BASE_ADDR + 3U);
    chk = iap_read_byte(EEPROM_BASE_ADDR + 4U);

    if (m0 == EEPROM_MAGIC_0 && m1 == EEPROM_MAGIC_1 &&
        chk == (uint8_t)(m0 ^ m1 ^ hi ^ lo)) {
        val = ((uint16_t)hi << 8) | (uint16_t)lo;
        if (val >= LUX_MIN && val <= LUX_MAX) {
            return val;
        }
    }
    return DEFAULT_LUX_THRESHOLD;
}

/* 将报警阈值连同魔数与异或校验写入片内 EEPROM，实现掉电及复位记忆 */
void eeprom_save_threshold(uint16_t val)
{
    uint8_t hi = (uint8_t)(val >> 8);
    uint8_t lo = (uint8_t)(val & 0xFFU);
    uint8_t chk = (uint8_t)(EEPROM_MAGIC_0 ^ EEPROM_MAGIC_1 ^ hi ^ lo);

    iap_erase_sector(EEPROM_BASE_ADDR);
    iap_program_byte(EEPROM_BASE_ADDR + 0U, EEPROM_MAGIC_0);
    iap_program_byte(EEPROM_BASE_ADDR + 1U, EEPROM_MAGIC_1);
    iap_program_byte(EEPROM_BASE_ADDR + 2U, hi);
    iap_program_byte(EEPROM_BASE_ADDR + 3U, lo);
    iap_program_byte(EEPROM_BASE_ADDR + 4U, chk);
}

/* ==================== 硬件端口初始化 ==================== */
void gpio_init(void)
{
    /* 开启扩展 XSFR 访问权限 */
    P_SW2 |= 0x80;

    /* P0~P5 默认配置为准双向口 */
    P0M1 = 0x00; P0M0 = 0x00;
    P1M1 = 0x00; P1M0 = 0x00;
    P2M1 = 0x00; P2M0 = 0x00;
    P3M1 = 0x00; P3M0 = 0x00;
    P4M1 = 0x00; P4M0 = 0x00;
    P5M1 = 0x00; P5M0 = 0x00;

    /* 将报警输出脚 P3.5 (Pin26) 与 P3.6 (Pin27) 配置为强推挽输出，增强驱动能力 */
    P3M0 |= (1 << 5) | (1 << 6);

    /* 开启按键引脚 P3.2(S3)、P3.3(S1)、P3.4(S2) 及 I2C 引脚内部上拉电阻 */
    P3PU |= (1 << 2) | (1 << 3) | (1 << 4);
    P1PU |= (1 << 4) | (1 << 5);
    P4PU |= (1 << 4) | (1 << 7);

    /* 默认关闭报警 LED 和蜂鸣器 */
    P3_5 = 0;
    P3_6 = 0;

    /* 按键引脚置高准备读取 */
    P3_2 = 1;
    P3_3 = 1;
    P3_4 = 1;
}

/* ==================== 按键扫描与阈值调节子程序 ==================== */
void scan_keys(uint16_t *p_threshold, uint16_t cur_lux, uint8_t *p_dirty, uint8_t *p_save_cnt)
{
    static uint8_t s_hold_cnt = 0;
    uint16_t step;

    /* 1. 检测 S3 (ISP, P3.2) 按键：按下可免拔插一键软复位进入 USB 下载模式 */
    if (P3_2 == 0) {
        delay_ms(20);
        if (P3_2 == 0) {
            P3_5 = 0; P3_6 = 0;
            if (*p_dirty) {
                eeprom_save_threshold(*p_threshold);
                *p_dirty = 0;
            }
            IAP_CONTR = 0x60; /* 软复位至系统 ISP 监控区 (USB Writer HID) */
        }
    }

    /* 2. 检测 S1 (UP+) / S2 (DN-)：短按 +/-50 lx，长按约 1.2~1.4s 后加速至 +/-500 lx */
    if (P3_3 == 0 || P3_4 == 0) {
        delay_ms(20);
        if (P3_3 == 0 || P3_4 == 0) {
            uint16_t next_val = *p_threshold;
            if (s_hold_cnt < 255U) s_hold_cnt++;
            step = (s_hold_cnt >= 8U) ? LUX_STEP_FAST : LUX_STEP;

            if (P3_3 == 0) {
                next_val = (*p_threshold + step <= LUX_MAX)
                         ? (uint16_t)(*p_threshold + step)
                         : LUX_MAX;
            } else {
                next_val = (*p_threshold >= (LUX_MIN + step))
                         ? (uint16_t)(*p_threshold - step)
                         : LUX_MIN;
            }

            if (next_val != *p_threshold) {
                *p_threshold = next_val;
                *p_dirty = 1;
                *p_save_cnt = 25; /* 停止按键约 1.0s (25 拍 x ~41ms) 后写入 EEPROM，减少擦写损耗 */
                oled_show_uint5(56, 4, *p_threshold);
                oled_show_bar(cur_lux, *p_threshold);
            }
            delay_ms(120);
            return;
        }
    }
    s_hold_cnt = 0;
}

/* ==================== 主函数 ==================== */
void main(void)
{
    uint16_t raw_lux = 0;
    uint16_t current_lux = 0;
    uint16_t threshold_lux;
    uint16_t release_lux;
    uint8_t  tick = 0;
    uint8_t  uart_div = 0;
    uint8_t  beep_phase = 0;
    uint8_t  is_alarm = 0;
    uint8_t  eeprom_dirty = 0;
    uint8_t  eeprom_save_cnt = 0;

    gpio_init();
    uart2_init();

    /* 上电从片内 EEPROM 恢复历史设定报警阈值（首次烧录自动默认 800 lx） */
    threshold_lux = eeprom_load_threshold();

    /* 上电自检：报警红灯 D1 与蜂鸣器 BZ1 短促滴一声 (80ms)，证明电源与主控正常启动 */
    P3_5 = 1; P3_6 = 1;
    delay_ms(80);
    P3_5 = 0; P3_6 = 0;

    /* 自动探测 I2C 引脚与外设初始化 */
    i2c_auto_probe();
    oled_init();
    bh1750_init();

    /* 绘制 OLED 清爽界面：居中标题（无版本号）+ 右对齐去前导零 + 状态与实时进度条 */
    oled_show_str(0, 0, "  Light Meter   ");
    oled_show_str(0, 2, "Lux:       0 lx ");
    oled_show_str(0, 4, "Limit:       lx ");
    oled_show_uint5(56, 4, threshold_lux);
    oled_show_str(0, 6, "NORMAL ");
    oled_show_bar(0, threshold_lux);
    uart2_send_str("SYSTEM_READY\r\n");

    while (1) {
        /* 1. 按键扫描与阈值交互子程序 */
        scan_keys(&threshold_lux, current_lux, &eeprom_dirty, &eeprom_save_cnt);

        /* 2. 按键停止约 1.0s 后自动将新阈值写入片内 EEPROM 掉电保存 */
        if (eeprom_dirty) {
            if (eeprom_save_cnt > 0) {
                eeprom_save_cnt--;
            } else {
                eeprom_save_threshold(threshold_lux);
                eeprom_dirty = 0;
            }
        }

        /* 3. 每 ~205ms (5 拍 x ~41ms，实测 5 次串口间隔 1.02s) 读取 BH1750 并经 4 阶滑动平均滤波，执行回差判决、刷新 OLED 与 UART2 上报 */
        if (++tick >= 5) {
            tick = 0;
            raw_lux = bh1750_read_lux();
            current_lux = lux_moving_avg_filter(raw_lux);
            oled_show_uint5(56, 2, current_lux);
            oled_show_bar(current_lux, threshold_lux);

            /* 报警回差防抖 (Hysteresis)：>= threshold_lux 触发，< threshold_lux - 15 解除 */
            if (!is_alarm) {
                if (current_lux >= threshold_lux) {
                    is_alarm = 1;
                }
            } else {
                release_lux = (threshold_lux > LUX_HYSTERESIS)
                            ? (uint16_t)(threshold_lux - LUX_HYSTERESIS)
                            : 0U;
                if (current_lux < release_lux) {
                    is_alarm = 0;
                }
            }

            if (is_alarm) {
                /* 超出设定阈值：红灯 D1 常亮，蜂鸣器 BZ1 间歇鸣叫报警 */
                P3_5 = 1;
                beep_phase = !beep_phase;
                P3_6 = beep_phase;
                oled_show_str(0, 6, "ALARM!!");
            } else {
                /* 正常范围内：关闭声光报警 */
                P3_5 = 0;
                P3_6 = 0;
                beep_phase = 0;
                oled_show_str(0, 6, "NORMAL ");
            }

            /* 每 ~1.0s (实测 1.02s，5 次采样) 通过 J4 (UART2) 上报一次格式化测量报文 */
            if (++uart_div >= 5) {
                uart_div = 0;
                uart2_report_status(current_lux, threshold_lux, is_alarm);
            }
        }

        delay_ms(30);
    }
}
