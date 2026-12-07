/**
 * my_oled.h —— 自己写的 SSD1306 128×64 I2C OLED 驱动
 *
 * 由 oled_lab 阶段 1~5 的代码合并而成：
 *   阶段 1 底层通信 → 阶段 2 初始化 → 阶段 3 显存/画点/刷屏
 *   阶段 4 画线/矩形 → 阶段 5 文字
 *
 * 依赖：CubeMX 生成的 I2C 句柄 hi2c1（PB6=SCL, PB7=SDA）
 * 用法：OLED_Init() 一次 → 画东西 → OLED_Flush() 刷屏
 */
#ifndef MY_OLED_H
#define MY_OLED_H

#include <stdint.h>

/* ===== 屏幕参数 ===== */
#define OLED_WIDTH      128                     /* 像素宽 */
#define OLED_HEIGHT     64                      /* 像素高 */
#define OLED_PAGES      (OLED_HEIGHT / 8)       /* 8 页 */

/* ===== I2C 地址：7 位 0x3C 左移 1 位 = 0x78（若模块是 0x3D 改成 0x7A） ===== */
#define OLED_I2C_ADDR   0x78

/* ===== 对外接口 ===== */

/* 初始化：上电延时、发初始化命令、清屏 */
void OLED_Init(void);

/* 显存操作：Clear 只清缓冲；Flush 把缓冲刷到屏幕（画完必须调） */
void OLED_Clear(void);
void OLED_Flush(void);

/* 画点：x 0~127，y 0~63，color 1=亮 / 0=灭 */
void OLED_SetPixel(uint8_t x, uint8_t y, uint8_t color);

/* 画线 / 空心矩形 / 实心矩形 */
void OLED_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color);
void OLED_DrawRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color);
void OLED_FillRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color);

/* 文字：8×8 字库，只含空格、0-9、A-Z、: - . !；小写自动转大写 */
void OLED_ShowChar(uint8_t x, uint8_t y, char ch);
void OLED_ShowString(uint8_t x, uint8_t y, const char *str);

#endif /* MY_OLED_H */
