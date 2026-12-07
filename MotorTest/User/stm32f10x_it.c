/**
 ******************************************************************************
 * @file    stm32f10x_it.c
 * @brief   中断服务函数（异常/中断）集中定义文件
 * @note    启动文件 startup_stm32f10x_md.s 里所有中断都是“弱定义”（WEAK），
 *          这里重新定义同名函数就会覆盖它。暂时用不到的可以先不写。
 ******************************************************************************
 */

#include "stm32f10x.h"

/* Cortex-M3 内核异常 -------------------------------------------------------*/

void NMI_Handler(void)
{
}

void HardFault_Handler(void)
{
    /* 程序跑飞、访问非法地址、栈溢出等会进这里，停在死循环方便调试器定位 */
    while (1)
    {
    }
}

void MemManage_Handler(void)
{
    while (1)
    {
    }
}

void BusFault_Handler(void)
{
    while (1)
    {
    }
}

void UsageFault_Handler(void)
{
    while (1)
    {
    }
}

void SVC_Handler(void)
{
}

void DebugMon_Handler(void)
{
}

void PendSV_Handler(void)
{
}

/* 系统滴答定时器中断（后面做精确延时/RTOS 时会用到） ----------------------*/
void SysTick_Handler(void)
{
}
