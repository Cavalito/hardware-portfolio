#include "system.h"

#include "board.h"
#include "bridge.h"
#include "registers.h"

#define WAIT_LOOPS 200000UL

static volatile uint32_t tick_ms;

void SysTick_Handler(void);

void SysTick_Handler(void)
{
    tick_ms++;
}

bool system_wait_bits(const volatile uint32_t *reg, uint32_t mask, uint32_t value)
{
    for (uint32_t i = 0U; i < WAIT_LOOPS; i++) {
        if ((*reg & mask) == value) {
            return true;
        }
    }
    return false;
}

bool system_clock_init(void)
{
    /* Acima de 150 MHz o regulador precisa do modo reforçado. */
    RCC->APB1ENR1 |= RCC_APB1ENR1_PWREN;
    (void)RCC->APB1ENR1;
    PWR->CR5 &= ~PWR_CR5_R1MODE;
    PWR->CR3 |= PWR_CR3_UCPD_DBDIS; /* solta o pull-down do USB-C em PB4 */

    /* O registro traz DBG_SWEN em 1: zerado, ele desliga o depurador. */
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY) | FLASH_ACR_LATENCY_4WS | FLASH_ACR_PRFTEN |
                 FLASH_ACR_ICEN | FLASH_ACR_DCEN;
    if (!system_wait_bits(&FLASH->ACR, FLASH_ACR_LATENCY, FLASH_ACR_LATENCY_4WS)) {
        system_fatal();
    }

    RCC->CR |= RCC_CR_HSEON;
    const bool hse_ok = system_wait_bits(&RCC->CR, RCC_CR_HSERDY, RCC_CR_HSERDY);
    if (!hse_ok) {
        RCC->CR &= ~RCC_CR_HSEON;
    }
    system_watchdog_feed();

    /* 16 MHz / 4 x 85 = 340 MHz no VCO; / 2 = 170 MHz. O HSI também é de 16 MHz. */
    RCC->PLLCFGR = (hse_ok ? RCC_PLLCFGR_PLLSRC_HSE : RCC_PLLCFGR_PLLSRC_HSI) |
                   (3UL << RCC_PLLCFGR_PLLM_Pos) | (85UL << RCC_PLLCFGR_PLLN_Pos) | RCC_PLLCFGR_PLLREN;
    RCC->CR |= RCC_CR_PLLON;
    if (!system_wait_bits(&RCC->CR, RCC_CR_PLLRDY, RCC_CR_PLLRDY)) {
        system_fatal();
    }
    /* Passa por 85 MHz antes de chegar a 170, como pede o manual. */
    RCC->CFGR = RCC_CFGR_HPRE_DIV2 | RCC_CFGR_SW_PLL;
    if (!system_wait_bits(&RCC->CFGR, RCC_CFGR_SWS, RCC_CFGR_SWS_PLL)) {
        system_fatal();
    }

    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
    system_wait_cycles(system_cycles(), 200U); /* mais de 1 us */
    RCC->CFGR = RCC_CFGR_SW_PLL;

    if (hse_ok) {
        /* Cristal parado gera NMI e aciona o break do TIM1. */
        RCC->CR |= RCC_CR_CSSON;
    }
    SysTick_Config(SYSTEM_CLOCK_HZ / 1000U);
    NVIC_SetPriority(SysTick_IRQn, 3U);
    return hse_ok;
}

uint32_t system_ms(void)
{
    return tick_ms;
}

uint32_t system_cycles(void)
{
    return DWT->CYCCNT;
}

void system_wait_cycles(uint32_t from, uint32_t cycles)
{
    while ((DWT->CYCCNT - from) < cycles) {
    }
}

void system_delay_ms(uint32_t ms)
{
    const uint32_t start = tick_ms;
    while ((tick_ms - start) <= ms) {
        system_watchdog_feed();
        __WFI();
    }
}

void system_watchdog_start(void)
{
    DBGMCU->APB1FZR1 |= DBGMCU_APB1FZR1_DBG_IWDG_STOP;
    /* LSI de 32 kHz / 16 = 2 kHz; 200 contagens = 0,1 s. */
    IWDG->KR = 0xCCCCU;
    IWDG->KR = 0x5555U;
    IWDG->PR = 2U;
    IWDG->RLR = 199U;
    (void)system_wait_bits(&IWDG->SR, IWDG_SR_PVU | IWDG_SR_RVU, 0U);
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

_Noreturn void system_fatal(void)
{
    __disable_irq();
    bridge_kill();
    NVIC_SystemReset();
}
