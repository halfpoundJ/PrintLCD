
#include "ili9341.h"

/* D0..D7：按你的 Arduino 头映射 */
const lcd_data_pin_t LCD_DBUS[8] = {
    {GPIOA, GPIO_PIN_9},  // D0  -> PA9  (D8)
    {GPIOC, GPIO_PIN_7},  // D1  -> PC7  (D9)
    {GPIOA, GPIO_PIN_10}, // D2  -> PA10 (D2)
    {GPIOB, GPIO_PIN_3},  // D3  -> PB3  (D3)
    {GPIOB, GPIO_PIN_5},  // D4  -> PB5  (D4)
    {GPIOB, GPIO_PIN_4},  // D5  -> PB4  (D5)
    {GPIOB, GPIO_PIN_10}, // D6  -> PB10 (D6)
    {GPIOA, GPIO_PIN_8},  // D7  -> PA8  (D7)
};

static void GPIO_OutInit(GPIO_TypeDef *port, uint16_t pin)
{
    GPIO_InitTypeDef gi = {0};
    gi.Pin   = pin;
    gi.Mode  = GPIO_MODE_OUTPUT_PP;
    gi.Pull  = GPIO_NOPULL;
    gi.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    HAL_GPIO_Init(port, &gi);
}

void LCD_GPIO_Init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    /* 控制引脚 */
    GPIO_OutInit(LCD_RS_GPIO,  LCD_RS_PIN);
    GPIO_OutInit(LCD_CS_GPIO,  LCD_CS_PIN);
    GPIO_OutInit(LCD_WR_GPIO,  LCD_WR_PIN);
    GPIO_OutInit(LCD_RD_GPIO,  LCD_RD_PIN);
    GPIO_OutInit(LCD_RST_GPIO, LCD_RST_PIN);

    /* 数据总线 */
    for (int i = 0; i < 8; ++i) GPIO_OutInit(LCD_DBUS[i].port, LCD_DBUS[i].pin);

    /* 缺省电平 */
    HAL_GPIO_WritePin(LCD_CS_GPIO, LCD_CS_PIN, GPIO_PIN_SET);   // CS 高
    HAL_GPIO_WritePin(LCD_WR_GPIO, LCD_WR_PIN, GPIO_PIN_SET);   // WR 高
    HAL_GPIO_WritePin(LCD_RD_GPIO, LCD_RD_PIN, GPIO_PIN_SET);   // RD 高
    HAL_GPIO_WritePin(LCD_RS_GPIO, LCD_RS_PIN, GPIO_PIN_RESET); // 默认命令
}

void LCD_Reset(void)
{
    HAL_GPIO_WritePin(LCD_RST_GPIO, LCD_RST_PIN, GPIO_PIN_RESET);
    HAL_Delay(20);
    HAL_GPIO_WritePin(LCD_RST_GPIO, LCD_RST_PIN, GPIO_PIN_SET);
    HAL_Delay(120); // 依据控制器要求可调整   [1](https://www.codevision.be/download/datasheets/ILI9341.pdf)
}

/* 将 8 位数据拆成各端口的 BSRR 写入（原子置位/复位） */
void LCD_WriteBus(uint8_t data)
{
    uint32_t setA=0, clrA=0, setB=0, clrB=0, setC=0, clrC=0;
    for (int i = 0; i < 8; ++i) {
        GPIO_TypeDef* p = LCD_DBUS[i].port;
        uint16_t      pin = LCD_DBUS[i].pin;
        uint8_t       bit = (data >> i) & 0x1;
        if (p == GPIOA) { if (bit) setA |= pin; else clrA |= pin; }
        else if (p == GPIOB){ if (bit) setB |= pin; else clrB |= pin; }
        else if (p == GPIOC){ if (bit) setC |= pin; else clrC |= pin; }
    }
    if (setA|clrA) GPIOA->BSRR = setA | (clrA << 16);
    if (setB|clrB) GPIOB->BSRR = setB | (clrB << 16);
    if (setC|clrC) GPIOC->BSRR = setC | (clrC << 16);
}

// static inline void LCD_WR_Pulse(void)
// {
//     LCD_WR_GPIO->BSRR = (uint32_t)LCD_WR_PIN << 16; // WR=0
//     __NOP(); __NOP(); __NOP();                      // 微调脉宽（依据模组时序）
//     LCD_WR_GPIO->BSRR = (uint32_t)LCD_WR_PIN;       // WR=1
//     /* 8080 写时序：在 WR 低脉冲期间锁存数据线，详见 ILI9341 8080 写周期定义。 */  /* [1](https://www.codevision.be/download/datasheets/ILI9341.pdf) */
// }

void LCD_WriteCmd(uint8_t cmd)
{
    HAL_GPIO_WritePin(LCD_CS_GPIO, LCD_CS_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LCD_RS_GPIO, LCD_RS_PIN, GPIO_PIN_RESET); // RS=0:命令
    LCD_WriteBus(cmd);
    LCD_WR_Pulse();
    HAL_GPIO_WritePin(LCD_CS_GPIO, LCD_CS_PIN, GPIO_PIN_SET);
}

void LCD_WriteData(uint8_t data)
{
    HAL_GPIO_WritePin(LCD_CS_GPIO, LCD_CS_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LCD_RS_GPIO, LCD_RS_PIN, GPIO_PIN_SET);   // RS=1:数据
    LCD_WriteBus(data);
    LCD_WR_Pulse();
    HAL_GPIO_WritePin(LCD_CS_GPIO, LCD_CS_PIN, GPIO_PIN_SET);
}

void LCD_WriteCmdData(uint8_t cmd, const uint8_t *buf, size_t len)
{
    HAL_GPIO_WritePin(LCD_CS_GPIO, LCD_CS_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LCD_RS_GPIO, LCD_RS_PIN, GPIO_PIN_RESET);
    LCD_WriteBus(cmd); LCD_WR_Pulse();

    HAL_GPIO_WritePin(LCD_RS_GPIO, LCD_RS_PIN, GPIO_PIN_SET);
    for (size_t i = 0; i < len; ++i) { LCD_WriteBus(buf[i]); LCD_WR_Pulse(); }

    HAL_GPIO_WritePin(LCD_CS_GPIO, LCD_CS_PIN, GPIO_PIN_SET);
}

/* ===== ILI9341 专用：最小可用初始化（16-bit RGB565 + 竖屏） ===== */
void ILI9341_Init_Minimal(void)
{
    LCD_Reset();

    /* 软件复位 + 退出休眠 */
    LCD_WriteCmd(0x01); HAL_Delay(5);              // SWRESET  [1](https://www.codevision.be/download/datasheets/ILI9341.pdf)
    LCD_WriteCmd(0x11); HAL_Delay(120);            // SLPOUT   [1](https://www.codevision.be/download/datasheets/ILI9341.pdf)

    /* 像素格式：16bpp RGB565 */
    uint8_t pixfmt = 0x55;                         // 16-bit/pixel
    LCD_WriteCmdData(0x3A, &pixfmt, 1);            // COLMOD   [1](https://www.codevision.be/download/datasheets/ILI9341.pdf)

    /* 内存访问方向：MADCTL（默认竖屏，BGR=1） */
    uint8_t madctl = 0x48;                         // MY=1, MX=0, MV=0, BGR=1
    LCD_WriteCmdData(0x36, &madctl, 1);            // MADCTL   [1](https://www.codevision.be/download/datasheets/ILI9341.pdf)

    /* 开显示 */
    LCD_WriteCmd(0x29);                            // DISPON   [1](https://www.codevision.be/download/datasheets/ILI9341.pdf)
}

/* 旋转：0=竖屏(默认)、1=横屏、2=竖屏反向、3=横屏反向 */
void ILI9341_SetRotation(uint8_t r)
{
    uint8_t madctl;
    switch (r & 3) {
        case 0: madctl = 0x48; break;  // 竖屏（BGR=1、MY=1）  [4](https://github.com/adafruit/Adafruit_ILI9341)
        case 1: madctl = 0x28; break;  // 横屏（MV=1, MX=1）
        case 2: madctl = 0x88; break;  // 竖屏反向（MY=0, MX=1）
        default:madctl = 0xE8; break;  // 横屏反向（MV=1, MY=1）
    }
    LCD_WriteCmdData(0x36, &madctl, 1);           // MADCTL   [1](https://www.codevision.be/download/datasheets/ILI9341.pdf)
}

/* 设置绘图窗口（CASET/PASET + RAMWR） */
void ILI9341_SetAddrWindow(uint16_t x, uint16_t y, uint16_t w, uint16_t h)
{
    uint8_t buf[4];
    buf[0] = x >> 8; buf[1] = x & 0xFF;
    buf[2] = (x+w-1) >> 8; buf[3] = (x+w-1) & 0xFF;
    LCD_WriteCmdData(0x2A, buf, 4);                // CASET  [1](https://www.codevision.be/download/datasheets/ILI9341.pdf)

    buf[0] = y >> 8; buf[1] = y & 0xFF;
    buf[2] = (y+h-1) >> 8; buf[3] = (y+h-1) & 0xFF;
    LCD_WriteCmdData(0x2B, buf, 4);                // PASET  [1](https://www.codevision.be/download/datasheets/ILI9341.pdf)

    LCD_WriteCmd(0x2C);                            // RAMWR  [1](https://www.codevision.be/download/datasheets/ILI9341.pdf)
}

// static inline uint16_t ILI9341_Color565(uint8_t r, uint8_t g, uint8_t b)
// {
//     return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);    // RGB565  [9](https://ece353.engr.wisc.edu/external-devices/ili9341/)
// }

/* 內部 helper：在 CS=0, RS=1 狀態下重複寫入 color (count 個像素) */
static void ILI9341_WriteColorRepeated(uint16_t color, uint32_t count)
{
    uint8_t hi = color >> 8, lo = color & 0xFF;
    for (uint32_t i = 0; i < count; ++i) {
        LCD_WriteBus(hi); LCD_WR_Pulse();
        LCD_WriteBus(lo); LCD_WR_Pulse();
    }
}

/* 快速填充矩形，RGB565 */
void ILI9341_FillRect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t c)
{
    ILI9341_SetAddrWindow(x, y, w, h);
    HAL_GPIO_WritePin(LCD_CS_GPIO, LCD_CS_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LCD_RS_GPIO, LCD_RS_PIN, GPIO_PIN_SET);   // 数据阶段

    ILI9341_WriteColorRepeated(c, (uint32_t)w * h);
    HAL_GPIO_WritePin(LCD_CS_GPIO, LCD_CS_PIN, GPIO_PIN_SET);
}

/* Draw a pixel*/
void ILI9341_DrawPixel(uint16_t x, uint16_t y, uint16_t color)
{
    if (x >= ILI9341_TFTWIDTH || y >= ILI9341_TFTHEIGHT) return;
    ILI9341_SetAddrWindow(x, y, 1, 1);
    HAL_GPIO_WritePin(LCD_CS_GPIO, LCD_CS_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LCD_RS_GPIO, LCD_RS_PIN, GPIO_PIN_SET);
    ILI9341_WriteColorRepeated(color, 1);
    HAL_GPIO_WritePin(LCD_CS_GPIO, LCD_CS_PIN, GPIO_PIN_SET);
}
/* ---------------- 5x7 ASCII 字型（從 32 到 126，共 95 個字） ----------------
   每個字使用 5 個 column（LSB 為頂端像素），行高 7。
   來源：常用的 5x7 字型表（可用於小型顯示） */
static const uint8_t font5x7[] = {
0x00,0x00,0x00,0x00,0x00, // 32  ' '
0x00,0x00,0x5F,0x00,0x00, // 33  '!'
0x00,0x07,0x00,0x07,0x00, // 34  '"'
0x14,0x7F,0x14,0x7F,0x14, // 35  '#'
0x24,0x2A,0x7F,0x2A,0x12, // 36  '$'
0x23,0x13,0x08,0x64,0x62, // 37  '%'
0x36,0x49,0x55,0x22,0x50, // 38  '&'
0x00,0x05,0x03,0x00,0x00, // 39  '''
0x00,0x1C,0x22,0x41,0x00, // 40  '('
0x00,0x41,0x22,0x1C,0x00, // 41  ')'
0x14,0x08,0x3E,0x08,0x14, // 42  '*'
0x08,0x08,0x3E,0x08,0x08, // 43  '+'
0x00,0x50,0x30,0x00,0x00, // 44  ','
0x08,0x08,0x08,0x08,0x08, // 45  '-'
0x00,0x60,0x60,0x00,0x00, // 46  '.'
0x20,0x10,0x08,0x04,0x02, // 47  '/'
0x3E,0x51,0x49,0x45,0x3E, // 48  '0'
0x00,0x42,0x7F,0x40,0x00, // 49  '1'
0x42,0x61,0x51,0x49,0x46, // 50  '2'
0x21,0x41,0x45,0x4B,0x31, // 51  '3'
0x18,0x14,0x12,0x7F,0x10, // 52  '4'
0x27,0x45,0x45,0x45,0x39, // 53  '5'
0x3C,0x4A,0x49,0x49,0x30, // 54  '6'
0x01,0x71,0x09,0x05,0x03, // 55  '7'
0x36,0x49,0x49,0x49,0x36, // 56  '8'
0x06,0x49,0x49,0x29,0x1E, // 57  '9'
0x00,0x36,0x36,0x00,0x00, // 58  ':'
0x00,0x56,0x36,0x00,0x00, // 59  ';'
0x08,0x14,0x22,0x41,0x00, // 60  '<'
0x14,0x14,0x14,0x14,0x14, // 61  '='
0x00,0x41,0x22,0x14,0x08, // 62  '>'
0x02,0x01,0x51,0x09,0x06, // 63  '?'
0x32,0x49,0x79,0x41,0x3E, // 64  '@'
0x7E,0x11,0x11,0x11,0x7E, // 65  'A'
0x7F,0x49,0x49,0x49,0x36, // 66  'B'
0x3E,0x41,0x41,0x41,0x22, // 67  'C'
0x7F,0x41,0x41,0x22,0x1C, // 68  'D'
0x7F,0x49,0x49,0x49,0x41, // 69  'E'
0x7F,0x09,0x09,0x09,0x01, // 70  'F'
0x3E,0x41,0x49,0x49,0x7A, // 71  'G'
0x7F,0x08,0x08,0x08,0x7F, // 72  'H'
0x00,0x41,0x7F,0x41,0x00, // 73  'I'
0x20,0x40,0x41,0x3F,0x01, // 74  'J'
0x7F,0x08,0x14,0x22,0x41, // 75  'K'
0x7F,0x40,0x40,0x40,0x40, // 76  'L'
0x7F,0x02,0x0C,0x02,0x7F, // 77  'M'
0x7F,0x04,0x08,0x10,0x7F, // 78  'N'
0x3E,0x41,0x41,0x41,0x3E, // 79  'O'
0x7F,0x09,0x09,0x09,0x06, // 80  'P'
0x3E,0x41,0x51,0x21,0x5E, // 81  'Q'
0x7F,0x09,0x19,0x29,0x46, // 82  'R'
0x46,0x49,0x49,0x49,0x31, // 83  'S'
0x01,0x01,0x7F,0x01,0x01, // 84  'T'
0x3F,0x40,0x40,0x40,0x3F, // 85  'U'
0x1F,0x20,0x40,0x20,0x1F, // 86  'V'
0x3F,0x40,0x38,0x40,0x3F, // 87  'W'
0x63,0x14,0x08,0x14,0x63, // 88  'X'
0x07,0x08,0x70,0x08,0x07, // 89  'Y'
0x61,0x51,0x49,0x45,0x43, // 90  'Z'
0x00,0x7F,0x41,0x41,0x00, // 91  '['
0x02,0x04,0x08,0x10,0x20, // 92  '\'
0x00,0x41,0x41,0x7F,0x00, // 93  ']'
0x04,0x02,0x01,0x02,0x04, // 94  '^'
0x40,0x40,0x40,0x40,0x40, // 95  '_'
0x00,0x01,0x02,0x04,0x00, // 96  '`'
0x20,0x54,0x54,0x54,0x78, // 97  'a'
0x7F,0x48,0x44,0x44,0x38, // 98  'b'
0x38,0x44,0x44,0x44,0x20, // 99  'c'
0x38,0x44,0x44,0x48,0x7F, //100  'd'
0x38,0x54,0x54,0x54,0x18, //101  'e'
0x08,0x7E,0x09,0x01,0x02, //102  'f'
0x0C,0x52,0x52,0x52,0x3E, //103  'g'
0x7F,0x08,0x04,0x04,0x78, //104  'h'
0x00,0x44,0x7D,0x40,0x00, //105  'i'
0x20,0x40,0x44,0x3D,0x00, //106  'j'
0x7F,0x10,0x28,0x44,0x00, //107  'k'
0x00,0x41,0x7F,0x40,0x00, //108  'l'
0x7C,0x04,0x18,0x04,0x78, //109  'm'
0x7C,0x08,0x04,0x04,0x78, //110  'n'
0x38,0x44,0x44,0x44,0x38, //111  'o'
0x7C,0x14,0x14,0x14,0x08, //112  'p'
0x08,0x14,0x14,0x18,0x7C, //113  'q'
0x7C,0x08,0x04,0x04,0x08, //114  'r'
0x48,0x54,0x54,0x54,0x20, //115  's'
0x04,0x3F,0x44,0x40,0x20, //116  't'
0x3C,0x40,0x40,0x20,0x7C, //117  'u'
0x1C,0x20,0x40,0x20,0x1C, //118  'v'
0x3C,0x40,0x30,0x40,0x3C, //119  'w'
0x44,0x28,0x10,0x28,0x44, //120  'x'
0x0C,0x50,0x50,0x50,0x3C, //121  'y'
0x44,0x64,0x54,0x4C,0x44, //122  'z'
0x00,0x08,0x36,0x41,0x00, //123  '{'
0x00,0x00,0x7F,0x00,0x00, //124  '|'
0x00,0x41,0x36,0x08,0x00, //125  '}'
0x10,0x08,0x08,0x10,0x08  //126  '~'
};

/* 繪字元：x,y 左上；scale = 1,2,3...；bgcolor 會填滿字元區域 */
void ILI9341_DrawChar(uint16_t x, uint16_t y, char c, uint16_t color, uint16_t bgcolor, uint8_t scale)
{
    if (c < 32 || c > 126) c = '?';
    const uint8_t *ch = &font5x7[(c - 32) * 5];

    /* 每字寬 5，留 1 像素間距 => 寬度 = 6*scale, 高度 = 7*scale */
    for (uint8_t col = 0; col < 5; ++col) {
        uint8_t column = ch[col];
        for (uint8_t row = 0; row < 7; ++row) {
            uint8_t pixelOn = (column >> row) & 0x1;
            uint16_t px = x + col * scale;
            uint16_t py = y + row * scale;
            uint16_t cdraw = pixelOn ? color : bgcolor;
            if (scale == 1) {
                ILI9341_DrawPixel(px, py, cdraw);
            } else {
                ILI9341_FillRect(px, py, scale, scale, cdraw);
            }
        }
    }
    /* 最右邊間距列 (1*scale) 填背景 */
    if (scale == 1) {
        for (uint8_t row = 0; row < 7; ++row) ILI9341_DrawPixel(x + 5, y + row, bgcolor);
    } else {
        ILI9341_FillRect(x + 5*scale, y, scale, 7*scale, bgcolor);
    }
}

/* 繪字串（以 '\0' 結尾） */
void ILI9341_DrawString(uint16_t x, uint16_t y, const char *s, uint16_t color, uint16_t bgcolor, uint8_t scale)
{
    uint16_t cursorX = x;
    while (*s) {
        ILI9341_DrawChar(cursorX, y, *s, color, bgcolor, scale);
        cursorX += (6 * scale); /* 5 pixels + 1 spacing */
        s++;
        /* 若字串超出右邊界則停止（可改為換行） */
        if (cursorX >= ILI9341_TFTWIDTH) break;
    }
}