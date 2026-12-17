#ifndef __STC8H_COMPAT_H__
#define __STC8H_COMPAT_H__

/*
 * ============================================================================
 * 编译器兼容头文件：同时支持 VS Code (SDCC 开源编译器) 与 Keil C51
 * 适用芯片：STC8H8K64U-45I-LQFP48
 * ============================================================================
 */

#include <stdint.h>

#if defined(__SDCC) || defined(SDCC)
    /* ---------------- VS Code + SDCC 语法定义 ---------------- */
    #define SFR(name, addr)   __sfr __at(addr) name
    #define SBIT(name, addr, bit) __sbit __at((addr) + (bit)) name
    #define XREG(addr)        (*(volatile uint8_t __xdata *)(addr))
    #define CODE_MEM          __code
    #define NOP()             __asm nop __endasm
#elif defined(__C51__) || defined(__CX51__)
    /* ---------------- Keil C51 语法定义 ---------------- */
    #define SFR(name, addr)   sfr name = addr
    #define SBIT(name, addr, bit) sbit name = (addr) ^ (bit)
    #define XREG(addr)        (*(volatile uint8_t xdata *)(addr))
    #define CODE_MEM          code
    extern void _nop_(void);
    #define NOP()             _nop_()
#else
    /* ---------------- VS Code 语法高亮回退 (IntelliSense) ---------------- */
    #define SFR(name, addr)   extern volatile uint8_t name
    #define SBIT(name, addr, bit) extern volatile uint8_t name
    #define XREG(addr)        (*(volatile uint8_t *)(addr))
    #define CODE_MEM          const
    #define NOP()             do {} while(0)
#endif

/* ==================== 8051 & STC8H 核心特殊功能寄存器 (SFR) ==================== */
SFR(P0,   0x80);
SFR(SP,   0x81);
SFR(DPL,  0x82);
SFR(DPH,  0x83);
SFR(PCON, 0x87);
SFR(TCON, 0x88);
SFR(TMOD, 0x89);
SFR(TL0,  0x8A);
SFR(TL1,  0x8B);
SFR(TH0,  0x8C);
SFR(TH1,  0x8D);
SFR(AUXR, 0x8E);

SFR(P1,   0x90);
SFR(P1M1, 0x91);
SFR(P1M0, 0x92);
SFR(P0M1, 0x93);
SFR(P0M0, 0x94);
SFR(P2M1, 0x95);
SFR(P2M0, 0x96);
SFR(SCON, 0x98);
SFR(SBUF, 0x99);

SFR(P2,   0xA0);
SFR(P_SW1, 0xA2);
SFR(IE,   0xA8);
SFR(IE2,  0xAF);

SFR(S2CON, 0x9A);
SFR(S2BUF, 0x9B);
SFR(T2H,   0xD6);
SFR(T2L,   0xD7);

SFR(P3,   0xB0);
SFR(P3M1, 0xB1);
SFR(P3M0, 0xB2);
SFR(P4M1, 0xB3);
SFR(P4M0, 0xB4);
SFR(P_SW2, 0xBA);

SFR(P4,        0xC0);
SFR(IAP_DATA,  0xC2); /* IAP/EEPROM 数据寄存器 */
SFR(IAP_ADDRH, 0xC3); /* IAP/EEPROM 地址高字节 */
SFR(IAP_ADDRL, 0xC4); /* IAP/EEPROM 地址低字节 */
SFR(IAP_CMD,   0xC5); /* IAP/EEPROM 命令寄存器 (1:读, 2:写, 3:擦除) */
SFR(IAP_TRIG,  0xC6); /* IAP/EEPROM 触发寄存器 (依次写 0x5A, 0xA5) */
SFR(IAP_CONTR, 0xC7); /* IAP/EEPROM 控制寄存器 (0x80使能IAP, 0x60软复位进ISP) */
SFR(P5,        0xC8);
SFR(P5M1,      0xC9);
SFR(P5M0,      0xCA);
SFR(PSW,       0xD0);
SFR(ACC,       0xE0);
SFR(B,         0xF0);
SFR(IAP_TPS,   0xF5); /* STC8H IAP 等待时间控制寄存器 (24MHz 下写 24) */

/* ==================== 扩展 RAM 特殊功能寄存器 (XSFR, 需置位 P_SW2 |= 0x80) ==================== */
#define P0PU  XREG(0xFE10)
#define P1PU  XREG(0xFE11)
#define P2PU  XREG(0xFE12)
#define P3PU  XREG(0xFE13)
#define P4PU  XREG(0xFE14)
#define P5PU  XREG(0xFE15)

/* ==================== 位定义 (SBIT) ==================== */
/* P1 端口位 */
SBIT(P1_0, 0x90, 0); /* Pin 5:  UART_RX (RxD2, 接 J4.4) */
SBIT(P1_1, 0x90, 1); /* Pin 6:  UART_TX (TxD2, 接 J4.3) */
SBIT(P1_2, 0x90, 2);
SBIT(P1_3, 0x90, 3);
SBIT(P1_4, 0x90, 4); /* Pin 8:  I2C_SDA (接 J2.4 BH1750 / J3.4 OLED) */
SBIT(P1_5, 0x90, 5); /* Pin 9:  I2C_SCL (接 J2.3 BH1750 / J3.3 OLED) */
SBIT(P1_6, 0x90, 6);
SBIT(P1_7, 0x90, 7);

/* P3 端口位 */
SBIT(P3_0, 0xB0, 0); /* Pin 19: USB D- / RxD */
SBIT(P3_1, 0xB0, 1); /* Pin 20: USB D+ / TxD */
SBIT(P3_2, 0xB0, 2); /* Pin 21: S3 (ISP 下载按键) */
SBIT(P3_3, 0xB0, 3); /* Pin 22: S1 (KEY_UP 阈值+) */
SBIT(P3_4, 0xB0, 4); /* Pin 23: S2 (KEY_DN 阈值-) */
SBIT(P3_5, 0xB0, 5); /* Pin 26: LED_ALM (超限报警红灯 D1 1206) */
SBIT(P3_6, 0xB0, 6); /* Pin 27: BUZZ (有源蜂鸣器驱动 Q1 SS8050 + D3 1N4148W) */
SBIT(P3_7, 0xB0, 7);

/* P4 端口位 */
SBIT(P4_4, 0xC0, 4);
SBIT(P4_7, 0xC0, 7); /* 兼容旧版探测保留位 */

/* P5 端口位 */
SBIT(P5_1, 0xC8, 1); /* 预留未连接引脚 */
SBIT(P5_4, 0xC8, 4); /* Pin 14: NRST 硬件复位脚 (S4) */

#endif /* __STC8H_COMPAT_H__ */
