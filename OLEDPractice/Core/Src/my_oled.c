/**
 * my_oled.c —— SSD1306 128×64 I2C OLED 驱动（完善版 v2.1，支持中文/小写）
 *
 * 内部结构：
 *   字库 → 显存缓冲 → 底层通信 → 初始化 → 显示控制 → 刷屏
 *   → 画点/线/矩形/圆/位图 → 文字 → 进度条/自检
 *
 * 约定：所有绘图函数只改 s_gram（RAM），调用 OLED_Flush() 后才真正发到屏幕。
 */
#include "main.h"
#include "my_oled.h"
#include <string.h>

/* CubeMX 生成的 I2C 句柄（定义在 main.c） */
extern I2C_HandleTypeDef hi2c1;

/* ==================== 字库 ==================== */

/* 字库由 tools/gen_font.py 自动生成：
 *   - ASCII 8×8：0x20~0x7E（含小写字母、全部标点）
 *   - 中文 16×16：UTF-8 索引，默认收录常用工程汉字
 * 点阵格式说明见 my_oled_font.h 文件头。 */
#include "my_oled_font.h"

/* ==================== 显存缓冲 ==================== */

/* 1024 字节 = 8 页 × 128 列 */
static uint8_t s_gram[OLED_GRAM_SIZE];

/* ==================== 底层通信 ==================== */

/* 发一条命令：控制字节 0x00 + 命令 */
static void OLED_WriteCmd(uint8_t cmd)
{
    uint8_t buf[2];

    buf[0] = 0x00;
    buf[1] = cmd;
    (void)HAL_I2C_Master_Transmit(&hi2c1, OLED_I2C_ADDR, buf, sizeof(buf), OLED_TIMEOUT);
}

/* 发"命令 + 参数"：一帧 3 字节，比连发两条命令省一次 I2C 事务 */
static void OLED_WriteCmd2(uint8_t cmd, uint8_t arg)
{
    uint8_t buf[3];

    buf[0] = 0x00;
    buf[1] = cmd;
    buf[2] = arg;
    (void)HAL_I2C_Master_Transmit(&hi2c1, OLED_I2C_ADDR, buf, sizeof(buf), OLED_TIMEOUT);
}

/* 发一段显存数据：控制字节 0x40 + 数据（一页最多 128 字节） */
static void OLED_WriteData(const uint8_t *data, uint16_t len)
{
    uint8_t buf[1 + 128];

    if (data == NULL || len == 0 || len > 128)
    {
        return;
    }

    buf[0] = 0x40;
    memcpy(&buf[1], data, len);
    (void)HAL_I2C_Master_Transmit(&hi2c1, OLED_I2C_ADDR, buf, (uint16_t)(len + 1), OLED_TIMEOUT);
}

/* ==================== 初始化 ==================== */

void OLED_Init(void)
{
    HAL_Delay(100);                             /* 等屏上电稳定 */

    OLED_WriteCmd(0xAE);                        /* 关显示（改配置前先关） */
    OLED_WriteCmd2(0xD5, 0x80);                 /* 时钟分频/振荡频率（默认值） */
    OLED_WriteCmd2(0xA8, OLED_MUX);             /* 复用率 = 行数 - 1 */
    OLED_WriteCmd2(0xD3, 0x00);                 /* 显示垂直偏移 = 0 */
    OLED_WriteCmd(0x40);                        /* 显示起始行 = 0 */
    OLED_WriteCmd2(0x8D, 0x14);                 /* ★ 电荷泵开（不开屏永远黑） */
    OLED_WriteCmd2(0x20, 0x02);                 /* 寻址模式 = 页寻址 */
    OLED_WriteCmd(0xA1);                        /* 段重映射（左右方向） */
    OLED_WriteCmd(0xC8);                        /* COM 扫描方向（上下方向） */
    OLED_WriteCmd2(0xDA, OLED_COM_PINS);        /* COM 引脚接法（128×64 用 0x12） */
    OLED_WriteCmd2(0x81, 0xCF);                 /* 对比度（亮度） */
    OLED_WriteCmd2(0xD9, 0xF1);                 /* 预充电周期 */
    OLED_WriteCmd2(0xDB, 0x40);                 /* VCOMH 电压 */
    OLED_WriteCmd(0xA4);                        /* 显示跟随显存 */
    OLED_WriteCmd(0xA6);                        /* 正常显示 */
    OLED_WriteCmd(0xAF);                        /* ★ 开显示 */

    OLED_Clear();                               /* 上电显存内容是随机的，先清掉 */
    OLED_Flush();
}

/* ==================== 显示控制（运行中可调用） ==================== */

void OLED_DisplayOn(void)
{
    OLED_WriteCmd(0xAF);
}

void OLED_DisplayOff(void)
{
    OLED_WriteCmd(0xAE);
}

void OLED_SetContrast(uint8_t level)
{
    OLED_WriteCmd2(0x81, level);
}

void OLED_SetInverse(uint8_t on)
{
    OLED_WriteCmd(on ? 0xA7 : 0xA6);
}

/* ==================== 刷屏 ==================== */

void OLED_FlushPage(uint8_t page)
{
    if (page >= OLED_PAGES)
    {
        return;
    }

    /* 页模式：每页都要重设页地址和列地址 */
    OLED_WriteCmd((uint8_t)(0xB0 | page));
    OLED_WriteCmd((uint8_t)(0x00 | (OLED_COL_OFFSET & 0x0F)));
    OLED_WriteCmd((uint8_t)(0x10 | ((OLED_COL_OFFSET >> 4) & 0x0F)));
    OLED_WriteData(&s_gram[(uint16_t)page * OLED_WIDTH], OLED_WIDTH);
}

void OLED_FlushPages(uint8_t first, uint8_t last)
{
    uint8_t page;

    if (first > last || first >= OLED_PAGES)
    {
        return;
    }
    if (last >= OLED_PAGES)
    {
        last = (uint8_t)(OLED_PAGES - 1);
    }

    for (page = first; page <= last; page++)
    {
        OLED_FlushPage(page);
    }
}

void OLED_Flush(void)
{
    OLED_FlushPages(0, (uint8_t)(OLED_PAGES - 1));
}

void OLED_SaveBuffer(uint8_t *buf)
{
    if (buf == NULL)
    {
        return;
    }
    memcpy(buf, s_gram, sizeof(s_gram));
}

void OLED_LoadBuffer(const uint8_t *buf)
{
    if (buf == NULL)
    {
        return;
    }
    memcpy(s_gram, buf, sizeof(s_gram));
}

void OLED_ShiftUp(uint8_t rows)
{
    uint8_t byte_shift;
    uint8_t bit_shift;
    int col;
    int page;

    if (rows == 0)
    {
        return;
    }
    if (rows >= OLED_HEIGHT)
    {
        OLED_Clear();
        return;
    }

    /* 把"上移 rows 行"拆成：整字节移动 byte_shift 页 + 位移 bit_shift 位 */
    byte_shift = (uint8_t)(rows / 8);
    bit_shift  = (uint8_t)(rows % 8);

    for (col = 0; col < OLED_WIDTH; col++)
    {
        uint8_t old_col[OLED_PAGES];
        for (page = 0; page < OLED_PAGES; page++)
        {
            old_col[page] = s_gram[page * OLED_WIDTH + col];
        }

        for (page = 0; page < OLED_PAGES; page++)
        {
            int src = page + byte_shift;
            uint8_t v = 0;

            if (src < OLED_PAGES)
            {
                v = (uint8_t)(old_col[src] >> bit_shift);
                if (bit_shift != 0 && (src + 1) < OLED_PAGES)
                {
                    v |= (uint8_t)(old_col[src + 1] << (8 - bit_shift));
                }
            }
            s_gram[page * OLED_WIDTH + col] = v;
        }
    }
}

void OLED_ShiftDown(uint8_t rows)
{
    uint8_t byte_shift;
    uint8_t bit_shift;
    int col;
    int page;

    if (rows == 0)
    {
        return;
    }
    if (rows >= OLED_HEIGHT)
    {
        OLED_Clear();
        return;
    }

    byte_shift = (uint8_t)(rows / 8);
    bit_shift  = (uint8_t)(rows % 8);

    for (col = 0; col < OLED_WIDTH; col++)
    {
        uint8_t old_col[OLED_PAGES];
        for (page = 0; page < OLED_PAGES; page++)
        {
            old_col[page] = s_gram[page * OLED_WIDTH + col];
        }

        for (page = 0; page < OLED_PAGES; page++)
        {
            int src = page - byte_shift;
            uint8_t v = 0;

            if (src >= 0)
            {
                v = (uint8_t)(old_col[src] << bit_shift);
                if (bit_shift != 0 && (src - 1) >= 0)
                {
                    v |= (uint8_t)(old_col[src - 1] >> (8 - bit_shift));
                }
            }
            s_gram[page * OLED_WIDTH + col] = v;
        }
    }
}

void OLED_ScrollUp(uint8_t pages)
{
    if (pages == 0)
    {
        return;
    }
    if (pages >= OLED_PAGES)
    {
        OLED_Clear();
        return;
    }

    /* 整页上移：把第 pages 页之后的内容搬到前面 */
    memmove(s_gram,
            s_gram + (uint16_t)pages * OLED_WIDTH,
            (size_t)(OLED_PAGES - pages) * OLED_WIDTH);
    memset(s_gram + (uint16_t)(OLED_PAGES - pages) * OLED_WIDTH, 0x00,
           (size_t)pages * OLED_WIDTH);
}

/* ==================== 显存操作 ==================== */

void OLED_Clear(void)
{
    memset(s_gram, 0x00, sizeof(s_gram));
}

void OLED_SetPixel(uint8_t x, uint8_t y, uint8_t color)
{
    uint16_t index;
    uint8_t  mask;

    if (x >= OLED_WIDTH || y >= OLED_HEIGHT)
    {
        return;
    }

    index = (uint16_t)x + (uint16_t)(y / 8) * OLED_WIDTH;
    mask  = (uint8_t)(1u << (y % 8));

    if (color)
    {
        s_gram[index] |= mask;
    }
    else
    {
        s_gram[index] &= (uint8_t)~mask;
    }
}

/* ==================== 内部绘图辅助（带裁剪） ==================== */

static void OLED_Plot(int16_t x, int16_t y, uint8_t color)
{
    if (x < 0 || x >= OLED_WIDTH || y < 0 || y >= OLED_HEIGHT)
    {
        return;
    }
    OLED_SetPixel((uint8_t)x, (uint8_t)y, color);
}

/* 水平线：两端自动排序并裁剪（x0/x1 可越界） */
static void OLED_HLine(int16_t x0, int16_t x1, int16_t y, uint8_t color)
{
    int16_t x;

    if (y < 0 || y >= OLED_HEIGHT)
    {
        return;
    }
    if (x0 > x1)
    {
        int16_t t = x0;
        x0 = x1;
        x1 = t;
    }
    if (x0 < 0)
    {
        x0 = 0;
    }
    if (x1 >= OLED_WIDTH)
    {
        x1 = (int16_t)(OLED_WIDTH - 1);
    }

    for (x = x0; x <= x1; x++)
    {
        OLED_SetPixel((uint8_t)x, (uint8_t)y, color);
    }
}

/* 垂直线：两端自动排序并裁剪 */
static void OLED_VLine(int16_t y0, int16_t y1, int16_t x, uint8_t color)
{
    int16_t y;

    if (x < 0 || x >= OLED_WIDTH)
    {
        return;
    }
    if (y0 > y1)
    {
        int16_t t = y0;
        y0 = y1;
        y1 = t;
    }
    if (y0 < 0)
    {
        y0 = 0;
    }
    if (y1 >= OLED_HEIGHT)
    {
        y1 = (int16_t)(OLED_HEIGHT - 1);
    }

    for (y = y0; y <= y1; y++)
    {
        OLED_SetPixel((uint8_t)x, (uint8_t)y, color);
    }
}

/* ==================== 线 / 矩形 ==================== */

void OLED_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color)
{
    int16_t dx = (x0 > x1) ? (x0 - x1) : (x1 - x0);
    int16_t dy = (y0 > y1) ? (y0 - y1) : (y1 - y0);
    int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t sy = (y0 < y1) ? 1 : -1;
    int16_t err = dx - dy;
    int16_t e2;

    for (;;)
    {
        OLED_Plot(x0, y0, color);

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

    OLED_HLine(x, (int16_t)(x + w - 1), y, color);                       /* 上 */
    OLED_HLine(x, (int16_t)(x + w - 1), (int16_t)(y + h - 1), color);    /* 下 */
    OLED_VLine(y, (int16_t)(y + h - 1), x, color);                       /* 左 */
    OLED_VLine(y, (int16_t)(y + h - 1), (int16_t)(x + w - 1), color);    /* 右 */
}

void OLED_FillRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color)
{
    int16_t row;
    int16_t x1;

    if (w == 0 || h == 0)
    {
        return;
    }

    x1 = (int16_t)((int16_t)x + (int16_t)w - 1);
    for (row = y; row < (int16_t)y + (int16_t)h; row++)
    {
        OLED_HLine(x, x1, row, color);
    }
}

/* ==================== 圆 ==================== */

void OLED_DrawCircle(int16_t x0, int16_t y0, int16_t r, uint8_t color)
{
    int16_t f;
    int16_t ddF_x;
    int16_t ddF_y;
    int16_t x;
    int16_t y;

    if (r < 0)
    {
        return;
    }
    if (r == 0)
    {
        OLED_Plot(x0, y0, color);
        return;
    }

    f = (int16_t)(1 - r);
    ddF_x = 1;
    ddF_y = (int16_t)(-2 * r);
    x = 0;
    y = r;

    OLED_Plot(x0, (int16_t)(y0 + r), color);
    OLED_Plot(x0, (int16_t)(y0 - r), color);
    OLED_Plot((int16_t)(x0 + r), y0, color);
    OLED_Plot((int16_t)(x0 - r), y0, color);

    while (x < y)
    {
        if (f >= 0)
        {
            y--;
            ddF_y += 2;
            f += ddF_y;
        }
        x++;
        ddF_x += 2;
        f += ddF_x;

        OLED_Plot((int16_t)(x0 + x), (int16_t)(y0 + y), color);
        OLED_Plot((int16_t)(x0 - x), (int16_t)(y0 + y), color);
        OLED_Plot((int16_t)(x0 + x), (int16_t)(y0 - y), color);
        OLED_Plot((int16_t)(x0 - x), (int16_t)(y0 - y), color);
        OLED_Plot((int16_t)(x0 + y), (int16_t)(y0 + x), color);
        OLED_Plot((int16_t)(x0 - y), (int16_t)(y0 + x), color);
        OLED_Plot((int16_t)(x0 + y), (int16_t)(y0 - x), color);
        OLED_Plot((int16_t)(x0 - y), (int16_t)(y0 - x), color);
    }
}

void OLED_FillCircle(int16_t x0, int16_t y0, int16_t r, uint8_t color)
{
    int16_t f;
    int16_t ddF_x;
    int16_t ddF_y;
    int16_t x;
    int16_t y;

    if (r < 0)
    {
        return;
    }
    if (r == 0)
    {
        OLED_Plot(x0, y0, color);
        return;
    }

    f = (int16_t)(1 - r);
    ddF_x = 1;
    ddF_y = (int16_t)(-2 * r);
    x = 0;
    y = r;

    /* 每条扫描线用一条水平线填，比逐点快 */
    OLED_VLine((int16_t)(y0 - r), (int16_t)(y0 + r), x0, color);

    while (x < y)
    {
        if (f >= 0)
        {
            y--;
            ddF_y += 2;
            f += ddF_y;
        }
        x++;
        ddF_x += 2;
        f += ddF_x;

        OLED_VLine((int16_t)(y0 - y), (int16_t)(y0 + y), (int16_t)(x0 + x), color);
        OLED_VLine((int16_t)(y0 - y), (int16_t)(y0 + y), (int16_t)(x0 - x), color);
        OLED_VLine((int16_t)(y0 - x), (int16_t)(y0 + x), (int16_t)(x0 + y), color);
        OLED_VLine((int16_t)(y0 - x), (int16_t)(y0 + x), (int16_t)(x0 - y), color);
    }
}

/* ==================== 位图 ==================== */

void OLED_DrawBitmap(uint8_t x, uint8_t y, uint8_t w, uint8_t h, const uint8_t *bmp)
{
    uint8_t row;
    uint8_t col;
    uint8_t bytes_per_row;

    if (bmp == NULL || w == 0 || h == 0 || (w % 8) != 0)
    {
        return;
    }

    bytes_per_row = (uint8_t)(w / 8);

    for (row = 0; row < h; row++)
    {
        for (col = 0; col < w; col++)
        {
            uint8_t byte = bmp[(uint16_t)row * bytes_per_row + (col / 8)];

            if ((byte & (uint8_t)(0x80u >> (col % 8))) != 0)
            {
                OLED_Plot((int16_t)(x + col), (int16_t)(y + row), 1);
            }
        }
    }
}

/* ==================== 文字 ==================== */

/* UTF-8 首字节对应的字节数；非法字节返回 0 */
static int OLED_Utf8Len(uint8_t b)
{
    if ((b & 0x80u) == 0x00u) return 1;
    if ((b & 0xE0u) == 0xC0u) return 2;
    if ((b & 0xF0u) == 0xE0u) return 3;
    if ((b & 0xF8u) == 0xF0u) return 4;
    return 0;
}

/* 按 UTF-8 查中文点阵；找不到返回 NULL */
static const OledCnGlyph *OLED_FindCn(const char *utf8)
{
    int i;

    for (i = 0; i < FONT16X16_CN_COUNT; i++)
    {
        if (strncmp(utf8, font16x16_cn[i].utf8, 3) == 0)
        {
            return &font16x16_cn[i];
        }
    }
    return NULL;
}

/* 画一个 ASCII 8×8 字符；draw_bg=1 时同时画背景色 */
static void OLED_DrawAscii(uint8_t x, uint8_t y, char ch, uint8_t color,
                           uint8_t bg, uint8_t draw_bg)
{
    const uint8_t *glyph;
    int col;
    int row;

    if ((uint8_t)ch < FONT8X8_FIRST || (uint8_t)ch > FONT8X8_LAST)
    {
        return;                                 /* 不可见字符 / 非 ASCII：当空白 */
    }

    glyph = font8x8_ascii[(uint8_t)ch - FONT8X8_FIRST];

    for (col = 0; col < 8; col++)
    {
        uint8_t column = glyph[col];

        for (row = 0; row < 8; row++)
        {
            if ((column >> row) & 1u)
            {
                OLED_SetPixel((uint8_t)(x + col), (uint8_t)(y + row), color);
            }
            else if (draw_bg)
            {
                OLED_SetPixel((uint8_t)(x + col), (uint8_t)(y + row), bg);
            }
        }
    }
}

/* 画一个 16×16 汉字（只画亮点） */
static void OLED_DrawCn(uint8_t x, uint8_t y, const OledCnGlyph *g)
{
    int col;
    int row;

    for (col = 0; col < 16; col++)
    {
        uint8_t upper = g->data[col];           /* 上半 8 行 */
        uint8_t lower = g->data[16 + col];      /* 下半 8 行 */

        for (row = 0; row < 8; row++)
        {
            if ((upper >> row) & 1u)
            {
                OLED_SetPixel((uint8_t)(x + col), (uint8_t)(y + row), 1);
            }
            if ((lower >> row) & 1u)
            {
                OLED_SetPixel((uint8_t)(x + col), (uint8_t)(y + 8 + row), 1);
            }
        }
    }
}

void OLED_ShowChar(uint8_t x, uint8_t y, char ch)
{
    OLED_DrawAscii(x, y, ch, 1, 0, 0);
}

void OLED_ShowCharEx(uint8_t x, uint8_t y, char ch, uint8_t color, uint8_t bg)
{
    OLED_DrawAscii(x, y, ch, color, bg, 1);
}

void OLED_ShowChinese(uint8_t x, uint8_t y, const char *cn)
{
    const OledCnGlyph *g;

    if (cn == NULL)
    {
        return;
    }
    g = OLED_FindCn(cn);
    if (g != NULL)
    {
        OLED_DrawCn(x, y, g);
    }
}

void OLED_ShowString(uint8_t x, uint8_t y, const char *str)
{
    if (str == NULL)
    {
        return;
    }

    while (*str != 0)
    {
        uint8_t b = (uint8_t)*str;

        if (b < 0x80u)                          /* ASCII：8 像素宽 */
        {
            OLED_ShowChar(x, y, *str);
            str++;
            x = (uint8_t)(x + 8);
        }
        else                                    /* 多字节字符（中文 3 字节）：16 像素宽 */
        {
            int len = OLED_Utf8Len(b);
            const OledCnGlyph *g = (len == 3) ? OLED_FindCn(str) : NULL;

            if (g != NULL)
            {
                OLED_DrawCn(x, y, g);
            }
            str += (len == 0) ? 1 : len;        /* 找不到的字符也照样前进，保证后面不串位 */
            x = (uint8_t)(x + 16);
        }

        if (x > (OLED_WIDTH - 8))               /* 一行放不下就停 */
        {
            break;
        }
    }
}

void OLED_ShowNum(uint8_t x, uint8_t y, uint32_t num, uint8_t digits)
{
    uint8_t i;

    if (digits == 0)
    {
        return;
    }

    /* 从最低位往左排；高位补空格（同时擦掉旧内容） */
    for (i = digits; i > 0; i--)
    {
        char c = (char)('0' + (num % 10u));

        OLED_ShowCharEx((uint8_t)(x + 8 * (i - 1)), y, c, 1, 0);
        num /= 10u;
    }
}

void OLED_ShowInt(uint8_t x, uint8_t y, int32_t num)
{
    uint32_t value;
    char buf[11];
    uint8_t n = 0;

    if (num < 0)
    {
        OLED_ShowCharEx(x, y, '-', 1, 0);
        x = (uint8_t)(x + 8);
        value = (uint32_t)(-(int64_t)num);      /* 兼容 INT32_MIN */
    }
    else
    {
        value = (uint32_t)num;
    }

    do
    {
        buf[n++] = (char)('0' + (value % 10u));
        value /= 10u;
    } while (value != 0u && n < sizeof(buf));

    while (n > 0)
    {
        OLED_ShowCharEx(x, y, buf[--n], 1, 0);
        x = (uint8_t)(x + 8);
    }
}

/* ==================== 控件 ==================== */

void OLED_DrawProgressBar(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t percent)
{
    uint16_t inner_w;
    uint16_t filled;

    if (w < 4 || h < 3)
    {
        return;
    }
    if (percent > 100)
    {
        percent = 100;
    }

    OLED_DrawRect(x, y, w, h, 1);

    inner_w = (uint16_t)(w - 4);
    filled  = (uint16_t)((inner_w * percent) / 100u);

    if (filled > 0)
    {
        OLED_FillRect((uint8_t)(x + 2), (uint8_t)(y + 2), (uint8_t)filled,
                      (uint8_t)(h - 4), 1);
    }
    if (filled < inner_w)
    {
        OLED_FillRect((uint8_t)(x + 2 + filled), (uint8_t)(y + 2),
                      (uint8_t)(inner_w - filled), (uint8_t)(h - 4), 0);
    }
}

void OLED_TestPattern(void)
{
    OLED_Clear();
    OLED_DrawRect(0, 0, OLED_WIDTH, OLED_HEIGHT, 1);
    OLED_DrawLine(0, 0, OLED_WIDTH - 1, OLED_HEIGHT - 1, 1);
    OLED_DrawLine(0, OLED_HEIGHT - 1, OLED_WIDTH - 1, 0, 1);
    OLED_DrawCircle(OLED_WIDTH / 2, OLED_HEIGHT / 2, 12, 1);
    OLED_FillRect((uint8_t)(OLED_WIDTH / 2 - 8), (uint8_t)(OLED_HEIGHT / 2 - 4), 16, 8, 1);
    OLED_Flush();
}
