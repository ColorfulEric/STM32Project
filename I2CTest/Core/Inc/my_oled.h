/**
 * @file    my_oled.h
 * @brief   SSD1306 128x64 OLED 最小驱动（I2C，带显存缓冲）
 * @note    依赖：STM32 HAL 库 + 全局变量 hi2c1（CubeMX 生成的 I2C 句柄）
 */
#ifndef MY_OLED_H
#define MY_OLED_H

#include <stdint.h>

/* ===== 可按需修改的配置 ===== */
#define OLED_I2C_ADDR    0x78    /* I2C 地址：7 位地址 0x3C 左移 1 位 */

/* ===== 屏幕尺寸（128x64，不要改）===== */
#define OLED_WIDTH       128
#define OLED_HEIGHT      64

/* ===== 对外函数 ===== */

/* 初始化：配置寄存器、清空显存 */
void OLED_Init(void);

/* 清空显存缓冲（只是清缓冲，需要再调 OLED_Flush 才会刷到屏幕） */
void OLED_Clear(void);

/* 把显存缓冲整屏刷到 OLED（画完一定要调用它） */
void OLED_Flush(void);

/* 画一个点：x=0~127，y=0~63，color: 1=亮 0=灭 */
void OLED_SetPixel(uint8_t x, uint8_t y, uint8_t color);

/* 画线（Bresenham 算法） */
void OLED_DrawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color);

/* 画空心矩形 */
void OLED_DrawRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color);

/* 画实心矩形 */
void OLED_FillRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t color);

/* 显示 1 个字符（8x8 像素，x/y 是左上角坐标） */
void OLED_ShowChar(uint8_t x, uint8_t y, char ch);

/* 显示字符串（自动右移 8 像素/字符，小写自动转大写） */
void OLED_ShowString(uint8_t x, uint8_t y, const char *str);

/* 自检图案：边框 + 对角线 + 中心方块（用来确认屏幕方向和显存写入正常） */
void OLED_TestPattern(void);

#endif /* MY_OLED_H */
