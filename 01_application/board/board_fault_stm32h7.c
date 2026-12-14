/**
 * @file board_fault_stm32h7.c
 * @author Gao Xing
 * @date 2026/11/20
 * @version 1.0
 */

#include "board_fault.h"
#include "stm32h7xx.h"

void Board_FaultStop(void)
{
    /* Hold local peripherals in reset. External drives need their own timeout or interlock. */
    RCC->AHB1RSTR |= RCC_AHB1RSTR_DMA1RST | RCC_AHB1RSTR_DMA2RST;
    RCC->APB1LRSTR |= RCC_APB1LRSTR_TIM3RST | RCC_APB1LRSTR_TIM12RST;
    RCC->APB1HRSTR |= RCC_APB1HRSTR_FDCANRST;

    /* GPIOB may still be clock-gated if startup failed. */
    RCC->AHB4ENR |= RCC_AHB4ENR_GPIOBEN;
    (void) RCC->AHB4ENR;

    /* Preload PB1 (heater) and PB15 (buzzer) low before selecting push-pull output. */
    GPIOB->BSRR = GPIO_BSRR_BR1 | GPIO_BSRR_BR15;
    GPIOB->OTYPER &= ~(GPIO_OTYPER_OT1 | GPIO_OTYPER_OT15);
    GPIOB->MODER = (GPIOB->MODER & ~(GPIO_MODER_MODE1 | GPIO_MODER_MODE15)) | GPIO_MODER_MODE1_0 |
                   GPIO_MODER_MODE15_0;
    __DSB();
}
