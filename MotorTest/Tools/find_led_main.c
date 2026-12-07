/**
 ******************************************************************************
 * @file    find_led_main.c
 * @brief   【诊断用】自动扫描 GPIO 引脚，找出板载 LED 到底接在哪个脚
 * @note    使用方法：
 *          把本文件的内容完整复制、覆盖到 User/main.c（或用 Keil 打开 main.c 后
 *          全选替换），然后 F7 编译、F8 下载。
 *
 *          现象：程序会依次把 PA0~PA15、PB0~PB15、PC13~PC15 拉低 300ms 再拉高
 *                300ms，循环往复。哪一秒 LED 亮了，就说明 LED 接在那个引脚。
 *                （假设 LED 低电平点亮，绝大多数最小系统板都是这样）
 *
 *          注意：PA13/PA14 是 SWD 下载调试线，扫描时会跳过，否则会掉线。
 ******************************************************************************
 */

#include "stm32f10x.h"

#define STEP_MS   300U   /* 每个引脚保持的时间，单位毫秒 */

static void Delay_ms(uint32_t ms)
{
    SysTick->LOAD = (SystemCoreClock / 1000U) - 1U;
    SysTick->VAL  = 0U;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;
    while (ms--)
    {
        while ((SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) == 0U)
        {
        }
    }
    SysTick->CTRL = 0U;
}

/* 把 GPIOA/GPIOB/GPIOC 的所有引脚都配成推挽输出（跳过 SWD 用的 PA13/PA14） */
static void GPIO_AllOutputInit(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_IOPBEN | RCC_APB2ENR_IOPCEN;

    /* CRL 管 Pin0~Pin7，CRH 管 Pin8~Pin15，每脚 4 位；0x22222222 = 全部推挽输出 2MHz */
    GPIOA->CRL = 0x22222222U;
    GPIOA->CRH = 0x22222222U;
    GPIOB->CRL = 0x22222222U;
    GPIOB->CRH = 0x22222222U;
    GPIOC->CRL = 0x22222222U;
    GPIOC->CRH = 0x22222222U;

    /* 把 PA13(SWDIO) / PA14(SWCLK) 恢复成复位默认的浮空输入，
       否则扫描到它们时会把 SWD 调试线当普通 IO 驱动，调试器会掉线 */
    GPIOA->CRH = (GPIOA->CRH & ~((0xFU << 20) | (0xFU << 24)))   /* 清 PA13/PA14 配置 */
               | (0x4U << 20) | (0x4U << 24);                    /* 0x4 = 浮空输入 */
}

int main(void)
{
    GPIO_TypeDef *ports[3] = { GPIOA, GPIOB, GPIOC };
    uint32_t      odrMask;
    uint32_t      p, pin;

    GPIO_AllOutputInit();

    while (1)
    {
        for (p = 0U; p < 3U; p++)
        {
            for (pin = 0U; pin < 16U; pin++)
            {
                /* 跳过不存在的 PC0~PC12（F103C8T6 只有 PC13/14/15）和 SWD 引脚 */
                if ((ports[p] == GPIOC) && (pin < 13U)) { continue; }
                if ((ports[p] == GPIOA) && ((pin == 13U) || (pin == 14U))) { continue; }

                odrMask = (1UL << pin);

                ports[p]->ODR &= ~odrMask;   /* 拉低：低电平点亮的 LED 会亮 */
                Delay_ms(STEP_MS);

                ports[p]->ODR |=  odrMask;   /* 拉高：熄灭 */
                Delay_ms(STEP_MS);
            }
        }
    }
}
