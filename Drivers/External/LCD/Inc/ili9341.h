#ifndef ILI9341_H
#define ILI9341_H

#include <stdint.h>
#include <stddef.h>
#include "stm32f4xx_hal.h"

/* 控制信号映射（按你的板/Shield） */
#define LCD_RST_GPIO     GPIOC
#define LCD_RST_PIN      GPIO_PIN_1    // A4(PC1)
#define LCD_CS_GPIO      GPIOB
#define LCD_CS_PIN       GPIO_PIN_0    // A3(PB0)
#define LCD_RS_GPIO      GPIOA
#define LCD_RS_PIN       GPIO_PIN_4    // A2(PA4)
#define LCD_WR_GPIO      GPIOA
#define LCD_WR_PIN       GPIO_PIN_1    // A1(PA1)
#define LCD_RD_GPIO      GPIOA
#define LCD_RD_PIN       GPIO_PIN_0    // A0(PA0)

/* 数据总线 D0..D7（bit0=D0 ... bit7=D7） */
typedef struct { GPIO_TypeDef* port; uint16_t pin; } lcd_data_pin_t;
extern const lcd_data_pin_t LCD_DBUS[8];

/* 基本接口 */
void LCD_GPIO_Init(void);
void LCD_Reset(void);
void LCD_WriteBus(uint8_t data);
static inline void LCD_WR_Pulse(void);
void LCD_WriteCmd(uint8_t cmd);
void LCD_WriteData(uint8_t data);
void LCD_WriteCmdData(uint8_t cmd, const uint8_t *buf, size_t len);

/* ILI9341 专用 */
void ILI9341_Init_Minimal(void);                 // 最小可用初始化
void ILI9341_SetRotation(uint8_t r);             // 0..3
void ILI9341_SetAddrWindow(uint16_t x, uint16_t y, uint16_t w, uint16_t h);
static inline uint16_t ILI9341_Color565(uint8_t r, uint8_t g, uint8_t b);
void ILI9341_FillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t c);

/* ILI9341 resolution 240*320*/
#define ILI9341_TFTWIDTH 240
#define ILI9341_TFTHEIGHT 320

/* Draw function*/
void ILI9341_DrawPixel(uint16_t x, uint16_t y, uint16_t color);
void ILI9341_DrawChar(uint16_t x, uint16_t y, char c, uint16_t color, uint16_t bgcolor, uint8_t scale);
void ILI9341_DrawString(uint16_t x, uint16_t y, const char *s, uint16_t color, uint16_t bgcolor, uint8_t scale);

static inline void LCD_WR_Pulse(void)
{
    LCD_WR_GPIO->BSRR = (uint32_t)LCD_WR_PIN << 16; // WR=0 PA1 這個位置0 reset
    __NOP(); __NOP(); __NOP();                      // 微调脉宽（依据模组时序）
    LCD_WR_GPIO->BSRR = (uint32_t)LCD_WR_PIN;       // WR=1 PA1 這個位置1 set
    /* 8080 写时序：在 WR 低脉冲期间锁存数据线，详见 ILI9341 8080 写周期定义。 */  /* [1](https://www.codevision.be/download/datasheets/ILI9341.pdf) */
}

static inline uint16_t ILI9341_Color565(uint8_t r, uint8_t g, uint8_t b)
{
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);    // RGB565  [9](https://ece353.engr.wisc.edu/external-devices/ili9341/)
}

#endif
