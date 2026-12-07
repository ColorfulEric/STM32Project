/**
 ******************************************************************************
 * @file    main.c
 * @brief   STM32F103C8T6 寄存器版闪灯例程（Keil MDK + CMSIS，无标准库/HAL）
 * @note    目标芯片: STM32F103C8T6 (Cortex-M3, 64KB Flash, 20KB RAM)
 *          开发板: 蓝色最小系统板 / 大多数 F103C8T6 核心板
 *          LED: PC13（多数最小系统板 LED 接 PC13，低电平点亮）
 *
 *          本版本用 SysTick 做 500ms 的精确延时（亮 0.5s、灭 0.5s，周期 1s），
 *          节奏慢，肉眼一定看得清。
 *
 * 学习要点：
 *   1. GPIO 输出三步：开时钟 -> 配模式 -> 写输出
 *   2. RCC->APB2ENR 的 IOPCEN 位 = 打开 GPIOC 的时钟
 *   3. GPIOC->CRH 里 bit19~16 对应 PC13，配置成 0010 = 推挽输出 2MHz
 *   4. GPIOC->ODR 的 bit13 控制 PC13 输出高/低电平
 *   5. SysTick 是 Cortex-M3 内核自带的 24 位递减计数器，可做精确延时
 ******************************************************************************
 */

#include "stm32f10x.h"   /* 芯片寄存器定义 + CMSIS 内核接口 */

/**
 * @brief  用 SysTick 实现精确的毫秒级延时
 * @param  ms  延时毫秒数
 * @note   SystemCoreClock 由 system_stm32f10x.c 中的 SystemInit() 配置好
 *         （外部 8MHz 晶振正常时是 72000000；晶振不起振时会退回内部 8MHz，
 *           延时同样准确，因为 SystemCoreClock 会跟着变）
 */
static void Delay_ms(uint32_t ms)
{
    /* SysTick 是 24 位递减计数器：每数到 0 产生一次 COUNTFLAG */
    SysTick->LOAD = (SystemCoreClock / 1000U) - 1U;   /* 1ms 的计数值 */
    SysTick->VAL  = 0U;                               /* 清空当前计数 */
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk        /* 时钟源 = 内核时钟 */
                  | SysTick_CTRL_ENABLE_Msk;          /* 启动计数 */

    while (ms--)
    {
        /* 等这一毫秒数完（COUNTFLAG 置位，读 CTRL 会自动清零） */
        while ((SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) == 0U)
        {
        }
    }

    SysTick->CTRL = 0U;                               /* 延时结束，关闭 SysTick */
}

/**
 * @brief  主函数
 */
int main(void)
{
    /* ---------- 第 1 步：使能 GPIOC 的时钟 ---------- */
    /* STM32 外设默认没有时钟，用之前必须先打开 */
    RCC->APB2ENR |= RCC_APB2ENR_IOPCEN;

    /* ---------- 第 2 步：把 PC13 配置成推挽输出 ---------- */
    /* CRH 管理 Pin8~Pin15，每个引脚 4 位: [CNF1 CNF0 MODE1 MODE0] */
    /* 先清零 PC13 的 4 位，再写入 0010 (MODE=10 输出 2MHz, CNF=00 推挽) */
    GPIOC->CRH &= ~(GPIO_CRH_MODE13 | GPIO_CRH_CNF13);
    GPIOC->CRH |=  GPIO_CRH_MODE13_1;   /* MODE13[1:0] = 10 -> 输出模式, 2MHz */

    /* ---------- 第 3 步：主循环里翻转 PC13，亮 0.5s、灭 0.5s ---------- */
    while (1)
    {
        GPIOC->ODR ^= GPIO_ODR_ODR13;    /* 异或：电平翻转一次 */
        Delay_ms(500);                   /* 保持 500 毫秒 */
    }
}
