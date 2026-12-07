/**
 * my_oled.c —— 自己写的 SSD1306 128×64 I2C OLED 驱动（阶段 1~5 合并版）
 *
 * 结构：
 *   1. 字库（8×8，阴码/逐列式/顺向）
 *   2. 显存缓冲 1024 字节
 *   3. 底层通信（控制字节 0x00 命令 / 0x40 数据）
 *   4. 初始化序列
 *   5. 显存操作（清屏 / 画点 / 刷屏）
 *   6. 图形（Bresenham 画线 / 矩形）
 *   7. 文字（8×8 字模）
 */
#include "main.h"
#include "my_oled.h"
#include <string.h>

/* CubeMX 生成的 I2C 句柄（定义在 main.c） */
extern I2C_HandleTypeDef hi2c1;

/* ==================== 1. 字库 ==================== */

/* 字符顺序：空格、0~9、A~Z、: - . !  */
static const char font8x8_chars[] = " 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ:-.!";

/* 每个字符 8 字节，每字节是一列，bit0 = 该列最上面一行 */
static const uint8_t font8x8_glyphs[][8] = {
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, /* ' ' */
    {0x3E, 0x41, 0x41, 0x41, 0x3E, 0x00, 0x00, 0x00}, /* '0' */
    {0x00, 0x42, 0x7F, 0x40, 0x00, 0x00, 0x00, 0x00}, /* '1' */
    {0x42, 0x61, 0x51, 0x49, 0x46, 0x00, 0x00, 0x00}, /* '2' */
    {0x21, 0x41, 0x45, 0x4B, 0x31, 0x00, 0x00, 0x00}, /* '3' */
    {0x18, 0x14, 0x12, 0x7F, 0x10, 0x00, 0x00, 0x00}, /* '4' */
    {0x27, 0x45, 0x45, 0x45, 0x39, 0x00, 0x00, 0x00}, /* '5' */
    {0x3C, 0x4A, 0x49, 0x49, 0x30, 0x00, 0x00, 0x00}, /* '6' */
    {0x01, 0x71, 0x09, 0x05, 0x03, 0x00, 0x00, 0x00}, /* '7' */
    {0x36, 0x49, 0x49, 0x49, 0x36, 0x00, 0x00, 0x00}, /* '8' */
    {0x06, 0x49, 0x49, 0x29, 0x1E, 0x00, 0x00, 0x00}, /* '9' */
    {0x7E, 0x09, 0x09, 0x09, 0x7E, 0x00, 0x00, 0x00}, /* 'A' */
    {0x7F, 0x49, 0x49, 0x49, 0x36, 0x00, 0x00, 0x00}, /* 'B' */
    {0x3E, 0x41, 0x41, 0x41, 0x22, 0x00, 0x00, 0x00}, /* 'C' */
    {0x7F, 0x41, 0x41, 0x22, 0x1C, 0x00, 0x00, 0x00}, /* 'D' */
    {0x7F, 0x49, 0x49, 0x49, 0x41, 0x00, 0x00, 0x00}, /* 'E' */
    {0x7F, 0x09, 0x09, 0x09, 0x01, 0x00, 0x00, 0x00}, /* 'F' */
    {0x3E, 0x41, 0x49, 0x49, 0x3A, 0x00, 0x00, 0x00}, /* 'G' */
    {0x7F, 0x08, 0x08, 0x08, 0x7F, 0x00, 0x00, 0x00}, /* 'H' */
    {0x00, 0x41, 0x7F, 0x41, 0x00, 0x00, 0x00, 0x00}, /* 'I' */
    {0x20, 0x40, 0x41, 0x3F, 0x01, 0x00, 0x00, 0x00}, /* 'J' */
    {0x7F, 0x08, 0x14, 0x22, 0x41, 0x00, 0x00, 0x00}, /* 'K' */
    {0x7F, 0x40, 0x40, 0x40, 0x40, 0x00, 0x00, 0x00}, /* 'L' */
    {0x7F, 0x02, 0x0C, 0x02, 0x7F, 0x00, 0x00, 0x00}, /* 'M' */
    {0x7F, 0x02, 0x04, 0x08, 0x7F, 0x00, 0x00, 0x00}, /* 'N' */
    {0x3E, 0x41, 0x41, 0x41, 0x3E, 0x00, 0x00, 0x00}, /* 'O' */
    {0x7F, 0x09, 0x09, 0x09, 0x06, 0x00, 0x00, 0x00}, /* 'P' */
    {0x3E, 0x41, 0x51, 0x21, 0x5E, 0x00, 0x00, 0x00}, /* 'Q' */
    {0x7F, 0x09, 0x19, 0x29, 0x46, 0x00, 0x00, 0x00}, /* 'R' */
    {0x26, 0x49, 0x49, 0x49, 0x32, 0x00, 0x00, 0x00}, /* 'S' */
    {0x01, 0x01, 0x7F, 0x01, 0x01, 0x00, 0x00, 0x00}, /* 'T' */
    {0x3F, 0x40, 0x40, 0x40, 0x3F, 0x00, 0x00, 0x00}, /* 'U' */
    {0x1F, 0x20, 0x40, 0x20, 0x1F, 0x00, 0x00, 0x00}, /* 'V' */
    {0x7F, 0x20, 0x18, 0x20, 0x7F, 0x00, 0x00, 0x00}, /* 'W' */
    {0x63, 0x14, 0x08, 0x14, 0x63, 0x00, 0x00, 0x00}, /* 'X' */
    {0x03, 0x04, 0x78, 0x04, 0x03, 0x00, 0x00, 0x00}, /* 'Y' */
    {0x61, 0x51, 0x49, 0x45, 0x43, 0x00, 0x00, 0x00}, /* 'Z' */
    {0x00, 0x00, 0x12, 0x00, 0x00, 0x00, 0x00, 0x00}, /* ':' */
    {0x08, 0x08, 0x08, 0x08, 0x08, 0x00, 0x00, 0x00}, /* '-' */
    {0x00, 0x00, 0x60, 0x60, 0x00, 0x00, 0x00, 0x00}, /* '.' */
    {0x00, 0x00, 0x5F, 0x00, 0x00, 0x00, 0x00, 0x00}, /* '!' */
};

/* ==================== 2. 显存缓冲 ==================== */

/* 1024 字节 = 8 页 × 128 列；画图只改这里，Flush 才发给屏幕 */
static uint8_t s_gram[OLED_WIDTH * OLED_PAGES];

/* ==================== 3. 底层通信 ==================== */

/* 发一条命令：地址 + 控制字节 0x00 + 命令 */
static void OLED_WriteCmd(uint8_t cmd)
{
    uint8_t buf[2];

    buf[0] = 0x00;
    buf[1] = cmd;
    HAL_I2C_Master_Transmit(&hi2c1, OLED_I2C_ADDR, buf, 2, 100);
}

/* 发 len 字节显存数据：地址 + 控制字节 0x40 + 数据 */
static void OLED_WriteData(const uint8_t *data, uint16_t len)
{
    uint8_t buf[1 + 128];

    if (len == 0 || len > 128)
    {
        return;
    }

    buf[0] = 0x40;
    memcpy(&buf[1], data, len);
    HAL_I2C_Master_Transmit(&hi2c1, OLED_I2C_ADDR, buf, (uint16_t)(len + 1), 100);
}

/* ==================== 4. 初始化 ==================== */

void OLED_Init(void)
{
    HAL_Delay(100);                     /* 上电稳定 */

    OLED_WriteCmd(0xAE);                /* 关显示 */
    OLED_WriteCmd(0x81); OLED_WriteCmd(0xCF);   /* 对比度 */
    OLED_WriteCmd(0x8D); OLED_WriteCmd(0x14);   /* 电荷泵开（必须） */
    OLED_WriteCmd(0x20); OLED_WriteCmd(0x02);   /* 页寻址模式 */
    OLED_WriteCmd(0xA8); OLED_WriteCmd(0x3F);   /* 复用率 = 64 行 */
    OLED_WriteCmd(0xDA); OLED_WriteCmd(0x12);   /* COM 接法（128×64） */
    OLED_WriteCmd(0xA1);                /* 段重映射（左右） */
    OLED_WriteCmd(0xC8);                /* COM 扫描方向（上下） */
    OLED_WriteCmd(0xA6);                /* 正常显示 */
    OLED_WriteCmd(0xA4);                /* 显示跟随显存 */
    OLED_WriteCmd(0xD5); OLED_WriteCmd(0x80);   /* 时钟 */
    OLED_WriteCmd(0xD9); OLED_WriteCmd(0xF1);   /* 预充电 */
    OLED_WriteCmd(0xDB); OLED_WriteCmd(0x40);   /* VCOMH */
    OLED_WriteCmd(0xAF);                /* 开显示 */

    OLED_Clear();                       /* 清显存（上电内容是随机的） */
    OLED_Flush();
}

/* ==================== 5. 显存操作 ==================== */

void OLED_Clear(void)
{
    memset(s_gram, 0, sizeof(s_gram));
}

void OLED_SetPixel(uint8_t x, uint8_t y, uint8_t color)
{
    uint16_t index;
    uint8_t  bit;

    if (x >= OLED_WIDTH || y >= OLED_HEIGHT)
    {
        return;
    }

    index = (uint16_t)x + (uint16_t)(y / 8) * OLED_WIDTH;
    bit   = (uint8_t)(y % 8);

    if (color)
    {
        s_gram[index] |= (uint8_t)(1 << bit);
    }
    else
    {
        s_gram[index] &= (uint8_t)~(1 << bit);
    }
}

void OLED_Flush(void)
{
    int page;

    for (page = 0; page < OLED_PAGES; page++)
    {
        OLED_WriteCmd((uint8_t)(0xB0 | page));   /* 选页 */
        OLED_WriteCmd(0x00);                     /* 列地址低 4 位 = 0 */
        OLED_WriteCmd(0x10);                     /* 列地址高 4 位 = 0 */
        OLED_WriteData(&s_gram[page * OLED_WIDTH], OLED_WIDTH);
    }
}

/* ==================== 6. 图形 ==================== */

void OLED_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color)
{
    int16_t dx = (x0 > x1) ? (x0 - x1) : (x1 - x0);
    int16_t dy = (y0 > y1) ? (y0 - y1) : (y1 - y0);
    int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t sy = (y0 < y1) ? 1 : -1;
    int16_t err = dx - dy;
    int16_t e2;

    while (1)
    {
        if (x0 >= 0 && x0 < OLED_WIDTH && y0 >= 0 && y0 < OLED_HEIGHT)
        {
            OLED_SetPixel((uint8_t)x0, (uint8_t)y0, color);
        }

        if (x0 == x1 && y0 == y1)
        {
            break;
        }

        e2 = (int16_t)(2 * err);

        if (e2 > -dy)
        {
            err -= dy;
            x0 += sx;
        }
        if (e2 < dx)
        {
            err += dx;
            y0 += sy;
        }
    }
}

void OLED_DrawRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color)
{
    if (w == 0 || h == 0)
    {
        return;
    }

    OLED_DrawLine(x, y, (int16_t)(x + w - 1), y, color);
    OLED_DrawLine((int16_t)(x + w - 1), y, (int16_t)(x + w - 1), (int16_t)(y + h - 1), color);
    OLED_DrawLine((int16_t)(x + w - 1), (int16_t)(y + h - 1), x, (int16_t)(y + h - 1), color);
    OLED_DrawLine(x, (int16_t)(y + h - 1), x, y, color);
}

void OLED_FillRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color)
{
    int i;
    int j;

    if (w == 0 || h == 0)
    {
        return;
    }

    for (j = 0; j < (int)h; j++)
    {
        for (i = 0; i < (int)w; i++)
        {
            if ((x + i) < OLED_WIDTH && (y + j) < OLED_HEIGHT)
            {
                OLED_SetPixel((uint8_t)(x + i), (uint8_t)(y + j), color);
            }
        }
    }
}

/* ==================== 7. 文字 ==================== */

void OLED_ShowChar(uint8_t x, uint8_t y, char ch)
{
    const char *p;
    int idx;
    int col;
    int row;

    if (ch >= 'a' && ch <= 'z')
    {
        ch = (char)(ch - 'a' + 'A');
    }

    p = strchr(font8x8_chars, ch);
    if (p == NULL)
    {
        return;
    }

    idx = (int)(p - font8x8_chars);

    for (col = 0; col < 8; col++)
    {
        uint8_t column = font8x8_glyphs[idx][col];

        for (row = 0; row < 8; row++)
        {
            if ((column >> row) & 1)
            {
                OLED_SetPixel((uint8_t)(x + col), (uint8_t)(y + row), 1);
            }
        }
    }
}

void OLED_ShowString(uint8_t x, uint8_t y, const char *str)
{
    while (*str != '\0')
    {
        OLED_ShowChar(x, y, *str);
        str++;
        x = (uint8_t)(x + 8);
        if (x > (OLED_WIDTH - 8))
        {
            break;
        }
    }
}
