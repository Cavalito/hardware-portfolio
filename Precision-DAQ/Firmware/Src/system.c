#include "system.h"

#include "stm32g0xx.h"

#define WAIT_LOOPS 200000UL /* dezenas de ms; cobre o apagamento de uma página */

static volatile uint32_t tick_ms;

void SysTick_Handler(void);

void SysTick_Handler(void)
{
    tick_ms++;
}

bool system_wait(const volatile uint32_t *reg, uint32_t mask, uint32_t value)
{
    for (uint32_t i = 0U; i < WAIT_LOOPS; i++) {
        if ((*reg & mask) == value) {
            return true;
        }
    }
    return false;
}

void system_init(void)
{
    /* O HSI de 16 MHz com que o núcleo parte já basta: sem PLL e sem estado de espera. */
    FLASH->ACR |= FLASH_ACR_ICEN | FLASH_ACR_PRFTEN;
    RCC->IOPENR |= RCC_IOPENR_GPIOAEN | RCC_IOPENR_GPIOBEN;
    (void)RCC->IOPENR;
    (void)SysTick_Config(SYSTEM_CLOCK_HZ / 1000U);
    NVIC_SetPriority(SysTick_IRQn, 2U);
}

uint32_t system_ms(void)
{
    return tick_ms;
}

void system_delay_ms(uint32_t ms)
{
    /* Um ciclo a mais garante o tempo mínimo. */
    const uint32_t start = tick_ms;
    while ((tick_ms - start) <= ms) {
    }
}

void system_watchdog_start(void)
{
    RCC->APBENR1 |= RCC_APBENR1_DBGEN;
    DBG->APBFZ1 |= DBG_APB_FZ1_DBG_IWDG_STOP;

    /* LSI de 32 kHz / 32 = 1 kHz; 2000 contagens = 2 s. */
    IWDG->KR = 0xCCCCU;
    IWDG->KR = 0x5555U;
    IWDG->PR = 3U;
    IWDG->RLR = 1999U;
    (void)system_wait(&IWDG->SR, IWDG_SR_PVU | IWDG_SR_RVU, 0U);
    IWDG->KR = 0xAAAAU;
}

void system_watchdog_feed(void)
{
    IWDG->KR = 0xAAAAU;
}

bool system_reset_by_watchdog(void)
{
    const bool watchdog = (RCC->CSR & RCC_CSR_IWDGRSTF) != 0U;
    RCC->CSR |= RCC_CSR_RMVF;
    return watchdog;
}

_Noreturn void system_reset(void)
{
    __disable_irq();
    NVIC_SystemReset();
}
