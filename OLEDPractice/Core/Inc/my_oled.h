/**
 * my_oled.h —— SSD1306 128×64 I2C OLED 驱动（完善版 v2.1，支持中文/小写）
 *
 * 设计目标：
 *   - 只依赖 CubeMX 生成的 I2C 句柄 hi2c1，不需要改任何外设配置
 *   - 所有绘图先写 RAM 缓冲（1024 字节），OLED_Flush() 一次性刷屏，不闪
 *   - API 名字统一、参数范围明确，超界自动裁掉，不会写坏内存
 *   - 文字支持 ASCII 大小写 + 中文 16×16（UTF-8 混排）
 *
 * 快速上手：
 *   OLED_Init();                              // 上电后一次
 *   OLED_Clear();
 *   OLED_ShowString(0, 0, "HELLO");
 *   OLED_DrawCircle(96, 20, 10, 1);
 *   OLED_Flush();                             // 画完必须刷屏
 */
#ifndef MY_OLED_H
#define MY_OLED_H

#include <stdint.h>

/* ==================== 可配置项（换屏只改这里） ==================== */

#define OLED_WIDTH        128       /* 像素宽（常见 128） */
#define OLED_HEIGHT       64        /* 像素高（128×64 用 64；0.91 寸 128×32 改 32） */
#define OLED_I2C_ADDR     0x78      /* 7 位地址 0x3C 左移 1 位；少数模块是 0x7A */
#define OLED_TIMEOUT      100       /* I2C 单帧超时（毫秒） */
#define OLED_COL_OFFSET   0         /* SH1106 屏填 2；SSD1306 保持 0 */

/* 由屏幕尺寸推导，不用改 */
#define OLED_PAGES        (OLED_HEIGHT / 8)
#define OLED_GRAM_SIZE    (OLED_WIDTH * OLED_PAGES)
#define OLED_MUX          (OLED_HEIGHT - 1)
#define OLED_COM_PINS     ((OLED_HEIGHT == 64) ? 0x12 : 0x02)

/* ==================== 初始化 ==================== */

/* 上电后调用一次：延时、发初始化命令、清屏。不要在 while(1) 里调用。 */
void OLED_Init(void);

/* 显示开关 / 亮度 / 反色（运行中可随时调用，不需要重新初始化） */
void OLED_DisplayOn(void);              /* 开显示（0xAF） */
void OLED_DisplayOff(void);             /* 关显示（0xAE，显存保留，可省电） */
void OLED_SetContrast(uint8_t level);   /* 对比度 0~255，默认 0xCF；0x00 最暗 */
void OLED_SetInverse(uint8_t on);       /* 1 = 黑白反色，0 = 正常 */

/* ==================== 显存与刷屏 ==================== */

void OLED_Clear(void);                  /* 清空显存（只清缓冲，不刷屏） */
void OLED_Flush(void);                  /* 把整块显存刷到屏幕 */
void OLED_FlushPage(uint8_t page);      /* 只刷 1 页（0~7），做动画时省时间 */
void OLED_FlushPages(uint8_t first, uint8_t last);  /* 刷 [first, last] 页 */

/* 软件上滚 pages 页（整页为单位，屏内无闪烁）。之后记得 Flush。 */
void OLED_ScrollUp(uint8_t pages);

/* 整屏上移 rows 像素（0~63）：上方内容移出屏幕，下方补黑。
 * 只改显存，需自己 OLED_Flush() / OLED_FlushPages()。
 * 用途：滚动日志、跑马灯、滑动动画的每一帧。 */
void OLED_ShiftUp(uint8_t rows);

/* 整屏下移 rows 像素：下方内容移出，上方补黑。 */
void OLED_ShiftDown(uint8_t rows);

/* 备份 / 恢复整块显存（1024 字节）。
 * 用途：多页面切换时把每一页"已经画好的画面"存起来，切回去时直接恢复。
 * 注意：每个缓冲区 = 1KB RAM（F103C8 有 20KB，缓存 3~5 页没问题）。 */
void OLED_SaveBuffer(uint8_t *buf);
void OLED_LoadBuffer(const uint8_t *buf);

/* ==================== 画点 / 线 / 矩形 ==================== */

/* 画点：x 0~127，y 0~63，color 1=亮 0=灭；越界自动忽略 */
void OLED_SetPixel(uint8_t x, uint8_t y, uint8_t color);

/* 画线：任意方向、任意斜率（Bresenham），坐标允许负数（自动裁剪） */
void OLED_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color);

/* 空心矩形 / 实心矩形：(x,y) 左上角，w 宽、h 高，单位像素 */
void OLED_DrawRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color);
void OLED_FillRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color);

/* 空心圆 / 实心圆：圆心 (x0,y0)，半径 r（中点画圆法） */
void OLED_DrawCircle(int16_t x0, int16_t y0, int16_t r, uint8_t color);
void OLED_FillCircle(int16_t x0, int16_t y0, int16_t r, uint8_t color);

/* ==================== 位图 ==================== */
/*
 * 显示 1 位位图（图标、Logo）：
 *   - 横向取模：每字节 8 个水平像素，bit7 = 最左边
 *   - 数据大小 = h × (w / 8)，w 必须是 8 的倍数
 *   - 数据里 1 画亮（背景不动），0 跳过；要清背景先 OLED_FillRect(...,0)
 *
 * 取模软件（PCtoLCD2002）选：阴码、逐行式、顺向、C51 格式。
 */
void OLED_DrawBitmap(uint8_t x, uint8_t y, uint8_t w, uint8_t h, const uint8_t *bmp);

/* ==================== 文字 ==================== */
/*
 * 字库（由 tools/gen_font.py 生成，见 my_oled_font.h）：
 *   - ASCII 8×8：0x20~0x7E，大小写字母、数字、全部标点
 *   - 中文 16×16：默认收录常用工程汉字，可自行扩充
 *
 * 混排规则：
 *   - 英文/数字/标点占 8 像素宽、8 像素高
 *   - 汉字占 16 像素宽、16 像素高（从 y 开始，占 y~y+15）
 *   - 想让 8×8 的英文和 16×16 的汉字垂直居中，英文传 y+4 即可
 */

/* 显示一个 ASCII 字符：只画亮点，不擦背景（适合在图形上叠字） */
void OLED_ShowChar(uint8_t x, uint8_t y, char ch);

/* 显示一个 ASCII 字符：亮点用 color、背景用 bg（适合需要"擦干净"的刷新） */
void OLED_ShowCharEx(uint8_t x, uint8_t y, char ch, uint8_t color, uint8_t bg);

/* 显示一个汉字（UTF-8 字符串，如 "温"）；字库里没有则不画 */
void OLED_ShowChinese(uint8_t x, uint8_t y, const char *cn);

/* 显示字符串：自动识别 UTF-8，中英文混排（超过一行自动截断） */
void OLED_ShowString(uint8_t x, uint8_t y, const char *str);

/* 显示固定宽度无符号数：digits = 占几个字符宽度，左边补空格 */
void OLED_ShowNum(uint8_t x, uint8_t y, uint32_t num, uint8_t digits);

/* 显示有符号数（自动带 '-'，宽度按数值） */
void OLED_ShowInt(uint8_t x, uint8_t y, int32_t num);

/* ==================== 常用控件 ==================== */

/* 进度条：外框 + 内部填充，percent 0~100（>100 按 100 处理） */
void OLED_DrawProgressBar(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t percent);

/* 自检图案：边框 + 对角线 + 圆 + 方块，用来确认屏和驱动都正常（内部会 Flush） */
void OLED_TestPattern(void);

#endif /* MY_OLED_H */
