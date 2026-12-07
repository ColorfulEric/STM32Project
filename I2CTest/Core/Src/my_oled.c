/**
 * @file    my_oled.c
 * @brief   SSD1306 128x64 OLED 最小驱动实现
 *
 * 工作原理（很重要）：
 *   1. 本驱动在 RAM 里维护一块 1024 字节的"显存缓冲" s_gram
 *   2. 画点/画线/画矩形都只是修改这块缓冲（不碰硬件）
 *   3. 调用 OLED_Flush() 时，才把缓冲整屏发到 OLED
 *   这样画复杂图形时不会闪烁，速度也快。
 */
#include "my_oled.h"
#include "main.h"
#include <string.h>

/* CubeMX 生成的 I2C 句柄（定义在 main.c 里） */
extern I2C_HandleTypeDef hi2c1;

/* 有些兼容屏（SH1106）列地址要偏移 2，显示正常就保持 0 */
#define OLED_COL_OFFSET   0

#define OLED_PAGES        (OLED_HEIGHT / 8)      /* 8 页 */
#define OLED_GRAM_SIZE    (OLED_WIDTH * OLED_PAGES)  /* 1024 字节 */

/* 显存缓冲：每个字节 = 一列 8 个竖排像素（bit0 在上） */
static uint8_t s_gram[OLED_GRAM_SIZE];

/* ---------------- 底层：发命令 / 发数据 ---------------- */

/* 发一条命令：控制字节 0x00 表示"后面是命令" */
static void OLED_WriteCmd(uint8_t cmd)
{
    uint8_t buf[2];
    buf[0] = 0x00;
    buf[1] = cmd;
    HAL_I2C_Master_Transmit(&hi2c1, OLED_I2C_ADDR, buf, 2, 100);
}

/* 发一页的 128 字节显存数据：控制字节 0x40 表示"后面是数据" */
static void OLED_WritePage(uint8_t page, const uint8_t *data)
{
    static uint8_t tx[1 + OLED_WIDTH];   /* 1 字节控制 + 128 字节数据 */
    tx[0] = 0x40;

    /* 设置页地址和列地址 */
    OLED_WriteCmd((uint8_t)(0xB0 | page));
    OLED_WriteCmd((uint8_t)(0x00 | (OLED_COL_OFFSET & 0x0F)));
    OLED_WriteCmd((uint8_t)(0x10 | ((OLED_COL_OFFSET >> 4) & 0x0F)));

    memcpy(&tx[1], data, OLED_WIDTH);
    HAL_I2C_Master_Transmit(&hi2c1, OLED_I2C_ADDR, tx, sizeof(tx), 100);
}

/* ---------------- 初始化 ---------------- */

void OLED_Init(void)
{
    HAL_Delay(100);           /* 等 OLED 上电稳定 */

    OLED_WriteCmd(0xAE);      /* 关显示 */
    OLED_WriteCmd(0x20);      /* 设置寻址模式 */
    OLED_WriteCmd(0x02);      /*   页寻址模式 */
    OLED_WriteCmd(0xB0);      /* 页地址 = 0 */
    OLED_WriteCmd(0xC8);      /* COM 扫描方向（上下翻转） */
    OLED_WriteCmd(0x00);      /* 列地址低 4 位 */
    OLED_WriteCmd(0x10);      /* 列地址高 4 位 */
    OLED_WriteCmd(0x40);      /* 显示起始行 = 0 */
    OLED_WriteCmd(0x81);      /* 对比度 */
    OLED_WriteCmd(0xCF);
    OLED_WriteCmd(0xA1);      /* 段重映射（左右翻转） */
    OLED_WriteCmd(0xA6);      /* 正常显示（0xA7 是反色） */
    OLED_WriteCmd(0xA8);      /* 复用率 */
    OLED_WriteCmd(0x3F);      /*   64 行 */
    OLED_WriteCmd(0xA4);      /* 显示跟随显存（0xA5 是全亮测试） */
    OLED_WriteCmd(0xD3);      /* 显示偏移 */
    OLED_WriteCmd(0x00);
    OLED_WriteCmd(0xD5);      /* 时钟分频 */
    OLED_WriteCmd(0x80);
    OLED_WriteCmd(0xD9);      /* 预充电周期 */
    OLED_WriteCmd(0xF1);
    OLED_WriteCmd(0xDA);      /* COM 引脚硬件配置 */
    OLED_WriteCmd(0x12);
    OLED_WriteCmd(0xDB);      /* VCOMH 电压 */
    OLED_WriteCmd(0x40);
    OLED_WriteCmd(0x8D);      /* 电荷泵设置 */
    OLED_WriteCmd(0x14);      /*   必须打开，否则屏幕不亮 */
    OLED_WriteCmd(0xAF);      /* 开显示 */

    OLED_Clear();
    OLED_Flush();
    HAL_Delay(50);
}

/* ---------------- 显存操作 ---------------- */

void OLED_Clear(void)
{
    memset(s_gram, 0x00, sizeof(s_gram));
}

void OLED_Flush(void)
{
    for (uint8_t page = 0; page < OLED_PAGES; page++)
    {
        OLED_WritePage(page, &s_gram[page * OLED_WIDTH]);
    }
}

void OLED_SetPixel(uint8_t x, uint8_t y, uint8_t color)
{
    if (x >= OLED_WIDTH || y >= OLED_HEIGHT)
    {
        return;
    }

    uint16_t index = (uint16_t)x + (uint16_t)(y / 8) * OLED_WIDTH;
    uint8_t  mask  = (uint8_t)(1U << (y % 8));

    if (color)
    {
        s_gram[index] |= mask;          /* 点亮 */
    }
    else
    {
        s_gram[index] &= (uint8_t)~mask; /* 熄灭 */
    }
}

void OLED_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color)
{
    int16_t dx = (x1 > x0) ? (x1 - x0) : (x0 - x1);
    int16_t dy = (y1 > y0) ? (y1 - y0) : (y0 - y1);
    int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t sy = (y0 < y1) ? 1 : -1;
    int16_t err = dx - dy;

    for (;;)
    {
        OLED_SetPixel((uint8_t)x0, (uint8_t)y0, color);
        if (x0 == x1 && y0 == y1)
        {
            break;
        }
        int16_t e2 = err * 2;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 <  dx) { err += dx; y0 += sy; }
    }
}

void OLED_DrawRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color)
{
    if (w == 0 || h == 0)
    {
        return;
    }
    OLED_DrawLine(x, y, (int16_t)(x + w - 1), y, color);                    /* 上 */
    OLED_DrawLine(x, (int16_t)(y + h - 1), (int16_t)(x + w - 1), (int16_t)(y + h - 1), color); /* 下 */
    OLED_DrawLine(x, y, x, (int16_t)(y + h - 1), color);                    /* 左 */
    OLED_DrawLine((int16_t)(x + w - 1), y, (int16_t)(x + w - 1), (int16_t)(y + h - 1), color); /* 右 */
}

void OLED_FillRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color)
{
    for (uint8_t i = 0; i < h; i++)
    {
        for (uint8_t j = 0; j < w; j++)
        {
            OLED_SetPixel((uint8_t)(x + j), (uint8_t)(y + i), color);
        }
    }
}

/* ===== 8x8 点阵字库（自动生成）：字符顺序 " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ:-.!" ===== */
static const char g_font_chars[] = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ:-.!";
static const uint8_t g_font8x8[][8] = {
  {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},  /* ' ' */
  {0x3E, 0x41, 0x41, 0x41, 0x3E, 0x00, 0x00, 0x00},  /* '0' */
  {0x00, 0x42, 0x7F, 0x40, 0x00, 0x00, 0x00, 0x00},  /* '1' */
  {0x42, 0x61, 0x51, 0x49, 0x46, 0x00, 0x00, 0x00},  /* '2' */
  {0x21, 0x41, 0x45, 0x4B, 0x31, 0x00, 0x00, 0x00},  /* '3' */
  {0x18, 0x14, 0x12, 0x7F, 0x10, 0x00, 0x00, 0x00},  /* '4' */
  {0x27, 0x45, 0x45, 0x45, 0x39, 0x00, 0x00, 0x00},  /* '5' */
  {0x3C, 0x4A, 0x49, 0x49, 0x30, 0x00, 0x00, 0x00},  /* '6' */
  {0x01, 0x71, 0x09, 0x05, 0x03, 0x00, 0x00, 0x00},  /* '7' */
  {0x36, 0x49, 0x49, 0x49, 0x36, 0x00, 0x00, 0x00},  /* '8' */
  {0x06, 0x49, 0x49, 0x29, 0x1E, 0x00, 0x00, 0x00},  /* '9' */
  {0x7E, 0x09, 0x09, 0x09, 0x7E, 0x00, 0x00, 0x00},  /* 'A' */
  {0x7F, 0x49, 0x49, 0x49, 0x36, 0x00, 0x00, 0x00},  /* 'B' */
  {0x3E, 0x41, 0x41, 0x41, 0x22, 0x00, 0x00, 0x00},  /* 'C' */
  {0x7F, 0x41, 0x41, 0x22, 0x1C, 0x00, 0x00, 0x00},  /* 'D' */
  {0x7F, 0x49, 0x49, 0x49, 0x41, 0x00, 0x00, 0x00},  /* 'E' */
  {0x7F, 0x09, 0x09, 0x09, 0x01, 0x00, 0x00, 0x00},  /* 'F' */
  {0x3E, 0x41, 0x49, 0x49, 0x3A, 0x00, 0x00, 0x00},  /* 'G' */
  {0x7F, 0x08, 0x08, 0x08, 0x7F, 0x00, 0x00, 0x00},  /* 'H' */
  {0x00, 0x41, 0x7F, 0x41, 0x00, 0x00, 0x00, 0x00},  /* 'I' */
  {0x20, 0x40, 0x41, 0x3F, 0x01, 0x00, 0x00, 0x00},  /* 'J' */
  {0x7F, 0x08, 0x14, 0x22, 0x41, 0x00, 0x00, 0x00},  /* 'K' */
  {0x7F, 0x40, 0x40, 0x40, 0x40, 0x00, 0x00, 0x00},  /* 'L' */
  {0x7F, 0x02, 0x0C, 0x02, 0x7F, 0x00, 0x00, 0x00},  /* 'M' */
  {0x7F, 0x02, 0x04, 0x08, 0x7F, 0x00, 0x00, 0x00},  /* 'N' */
  {0x3E, 0x41, 0x41, 0x41, 0x3E, 0x00, 0x00, 0x00},  /* 'O' */
  {0x7F, 0x09, 0x09, 0x09, 0x06, 0x00, 0x00, 0x00},  /* 'P' */
  {0x3E, 0x41, 0x51, 0x21, 0x5E, 0x00, 0x00, 0x00},  /* 'Q' */
  {0x7F, 0x09, 0x19, 0x29, 0x46, 0x00, 0x00, 0x00},  /* 'R' */
  {0x26, 0x49, 0x49, 0x49, 0x32, 0x00, 0x00, 0x00},  /* 'S' */
  {0x01, 0x01, 0x7F, 0x01, 0x01, 0x00, 0x00, 0x00},  /* 'T' */
  {0x3F, 0x40, 0x40, 0x40, 0x3F, 0x00, 0x00, 0x00},  /* 'U' */
  {0x1F, 0x20, 0x40, 0x20, 0x1F, 0x00, 0x00, 0x00},  /* 'V' */
  {0x7F, 0x20, 0x18, 0x20, 0x7F, 0x00, 0x00, 0x00},  /* 'W' */
  {0x63, 0x14, 0x08, 0x14, 0x63, 0x00, 0x00, 0x00},  /* 'X' */
  {0x03, 0x04, 0x78, 0x04, 0x03, 0x00, 0x00, 0x00},  /* 'Y' */
  {0x61, 0x51, 0x49, 0x45, 0x43, 0x00, 0x00, 0x00},  /* 'Z' */
  {0x00, 0x00, 0x12, 0x00, 0x00, 0x00, 0x00, 0x00},  /* ':' */
  {0x08, 0x08, 0x08, 0x08, 0x08, 0x00, 0x00, 0x00},  /* '-' */
  {0x00, 0x00, 0x60, 0x60, 0x00, 0x00, 0x00, 0x00},  /* '.' */
  {0x00, 0x00, 0x5F, 0x00, 0x00, 0x00, 0x00, 0x00},  /* '!' */
};


/* ---------------- 文字显示（8x8 字库） ---------------- */

void OLED_ShowChar(uint8_t x, uint8_t y, char ch)
{
    if (ch >= 'a' && ch <= 'z')
    {
        ch = (char)(ch - 'a' + 'A');      /* 小写先转大写（本字库只有大写） */
    }

    const char *p = strchr(g_font_chars, ch);
    if (p == NULL)
    {
        return;                            /* 字库里没有的字符就不显示 */
    }
    uint16_t idx = (uint16_t)(p - g_font_chars);

    for (uint8_t col = 0; col < 8; col++)
    {
        uint8_t bits = g_font8x8[idx][col];
        for (uint8_t row = 0; row < 8; row++)
        {
            OLED_SetPixel((uint8_t)(x + col), (uint8_t)(y + row),
                          (uint8_t)((bits >> row) & 0x01U));
        }
    }
}

void OLED_ShowString(uint8_t x, uint8_t y, const char *str)
{
    while (*str != '\0')
    {
        OLED_ShowChar(x, y, *str);
        x = (uint8_t)(x + 8);
        str++;
        if (x > (uint8_t)(OLED_WIDTH - 8))
        {
            break;                          /* 超出右边界就停 */
        }
    }
}

/* ---------------- 自检图案 ---------------- */

void OLED_TestPattern(void)
{
    OLED_Clear();

    OLED_DrawRect(0, 0, OLED_WIDTH, OLED_HEIGHT, 1);                 /* 外框 */
    OLED_DrawRect(4, 4, (uint8_t)(OLED_WIDTH - 8), (uint8_t)(OLED_HEIGHT - 8), 1); /* 内框 */
    OLED_DrawLine(0, 0, OLED_WIDTH - 1, OLED_HEIGHT - 1, 1);         /* 对角线 */
    OLED_DrawLine(0, OLED_HEIGHT - 1, OLED_WIDTH - 1, 0, 1);         /* 对角线 */
    OLED_FillRect(56, 28, 16, 8, 1);                                 /* 中心实心块 */

    OLED_Flush();
}
