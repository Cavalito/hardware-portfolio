#include "system.h"

#include "io.h"
#include "stm32g0xx.h"

#define HSE_WAIT_LOOPS 100000UL /* dezenas de ms; o cristal parte em poucos */
#define PLL_WAIT_LOOPS 100000UL

static volatile uint32_t tick_ms;

void SysTick_Handler(void);

void SysTick_Handler(void)
{
    tick_ms++;
}

static bool wait_bits(const volatile uint32_t *reg, uint32_t mask, uint32_t value, uint32_t loops)
{
    while ((*reg & mask) != value) {
        if (loops-- == 0U) {
            return false;
        }
    }
    return true;
}

bool system_clock_init(void)
{
    /* Dois estados de espera para 64 MHz; precisa valer antes da troca. */
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY) | FLASH_ACR_LATENCY_1 | FLASH_ACR_PRFTEN |
                 FLASH_ACR_ICEN;
    if (!wait_bits(&FLASH->ACR, FLASH_ACR_LATENCY, FLASH_ACR_LATENCY_1, PLL_WAIT_LOOPS)) {
        system_fatal();
    }

    RCC->CR |= RCC_CR_HSEON;
    const bool hse_ok = wait_bits(&RCC->CR, RCC_CR_HSERDY, RCC_CR_HSERDY, HSE_WAIT_LOOPS);
    if (!hse_ok) {
        RCC->CR &= ~RCC_CR_HSEON;
    }
    system_watchdog_feed();

    /* 16 MHz / 1 x 8 = 128 MHz no VCO; / 2 = 64 MHz. O HSI também é de 16 MHz. */
    RCC->PLLCFGR = (hse_ok ? RCC_PLLCFGR_PLLSRC_HSE : RCC_PLLCFGR_PLLSRC_HSI) |
                   (8UL << RCC_PLLCFGR_PLLN_Pos) | RCC_PLLCFGR_PLLR_0 | RCC_PLLCFGR_PLLREN;
    RCC->CR |= RCC_CR_PLLON;
    if (!wait_bits(&RCC->CR, RCC_CR_PLLRDY, RCC_CR_PLLRDY, PLL_WAIT_LOOPS)) {
        system_fatal();
    }
    RCC->CFGR = RCC_CFGR_SW_1;
    if (!wait_bits(&RCC->CFGR, RCC_CFGR_SWS, RCC_CFGR_SWS_1, PLL_WAIT_LOOPS)) {
        system_fatal();
    }

    if (hse_ok) {
        /* Cristal parado em operação gera NMI, que desliga tudo e reinicia. */
        RCC->CR |= RCC_CR_CSSON;
    }

    (void)SysTick_Config(SYSTEM_CLOCK_HZ / 1000U);
    NVIC_SetPriority(SysTick_IRQn, 2U);
    return hse_ok;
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

    /* LSI de 32 kHz / 16 = 2 kHz; 1000 contagens = 0,5 s. */
    IWDG->KR = 0xCCCCU;
    IWDG->KR = 0x5555U;
    IWDG->PR = 2U;
    IWDG->RLR = 999U;
    (void)wait_bits(&IWDG->SR, IWDG_SR_PVU | IWDG_SR_RVU, 0U, PLL_WAIT_LOOPS);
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
    io_outputs_kill();
    NVIC_SystemReset();
}
