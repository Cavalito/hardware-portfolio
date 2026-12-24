#include "system.h"

#include "board.h"

#define WAIT_LOOPS 20000UL /* alguns milissegundos */

static volatile uint32_t tick_ms;

void SysTick_Handler(void);
void EXTI0_1_IRQHandler(void);
void EXTI2_3_IRQHandler(void);
void LPTIM1_IRQHandler(void);

void SysTick_Handler(void)
{
    tick_ms++;
}

/* As interrupções dos pinos só acordam o processador; o programa lê os pinos depois. */
void EXTI0_1_IRQHandler(void)
{
    EXTI->RPR1 = 3U;
    EXTI->FPR1 = 3U;
}

void EXTI2_3_IRQHandler(void)
{
    EXTI->RPR1 = 0xCU;
    EXTI->FPR1 = 0xCU;
}

void LPTIM1_IRQHandler(void)
{
    LPTIM1->ICR = LPTIM_ICR_ARRMCF;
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
    /* HSI de 16 MHz: sem PLL, e é com ele que o processador volta do Stop. */
    FLASH->ACR |= FLASH_ACR_ICEN | FLASH_ACR_PRFTEN;
    RCC->IOPENR |= RCC_IOPENR_GPIOAEN | RCC_IOPENR_GPIOBEN;
    RCC->APBENR1 |= RCC_APBENR1_PWREN;
    RCC->APBENR2 |= RCC_APBENR2_SYSCFGEN;
    (void)RCC->APBENR2;
    (void)SysTick_Config(SYSTEM_CLOCK_HZ / 1000U);
    NVIC_SetPriority(SysTick_IRQn, 1U);

    /* LPTIM1 no LSI: 32 kHz / 128 = 250 Hz */
    RCC->CSR |= RCC_CSR_LSION;
    (void)system_wait(&RCC->CSR, RCC_CSR_LSIRDY, RCC_CSR_LSIRDY);
    RCC->CCIPR = (RCC->CCIPR & ~RCC_CCIPR_LPTIM1SEL) | RCC_CCIPR_LPTIM1SEL_0;
    RCC->APBENR1 |= RCC_APBENR1_LPTIM1EN;
    (void)RCC->APBENR1;
    LPTIM1->CFGR = 7UL << LPTIM_CFGR_PRESC_Pos;
    LPTIM1->IER = LPTIM_IER_ARRMIE;

    /* Linhas 0 a 2 na porta A (padrão do EXTICR): sensor sobe, botão desce, USB nos dois sentidos */
    EXTI->RTSR1 |= (1UL << ACC_INT_PIN) | (1UL << PGOOD_PIN);
    EXTI->FTSR1 |= (1UL << BUTTON_PIN) | (1UL << PGOOD_PIN);
    EXTI->IMR1 |= EXTI_IMR1_IM29; /* LPTIM1 */
    NVIC_SetPriority(EXTI0_1_IRQn, 3U);
    NVIC_SetPriority(EXTI2_3_IRQn, 3U);
    NVIC_SetPriority(LPTIM1_IRQn, 3U);
    NVIC_EnableIRQ(EXTI0_1_IRQn);
    NVIC_EnableIRQ(EXTI2_3_IRQn);
    NVIC_EnableIRQ(LPTIM1_IRQn);
}

uint32_t system_ms(void)
{
    return tick_ms;
}

void system_delay_ms(uint32_t ms)
{
    const uint32_t start = tick_ms;
    while ((tick_ms - start) <= ms) {
        system_idle();
    }
}

void system_idle(void)
{
    __DSB();
    __WFI();
}

/* LSI de 32 kHz dividido por 4 << prescaler */
static void watchdog_period(uint32_t prescaler, uint32_t reload)
{
    IWDG->KR = 0x5555U;
    (void)system_wait(&IWDG->SR, IWDG_SR_PVU | IWDG_SR_RVU, 0U);
    IWDG->PR = prescaler;
    IWDG->RLR = reload;
    (void)system_wait(&IWDG->SR, IWDG_SR_PVU | IWDG_SR_RVU, 0U);
    IWDG->KR = 0xAAAAU;
}

void system_watchdog_start(void)
{
    RCC->APBENR1 |= RCC_APBENR1_DBGEN;
    DBG->APBFZ1 |= DBG_APB_FZ1_DBG_IWDG_STOP;
    IWDG->KR = 0xCCCCU;
    watchdog_period(3U, 1999U); /* 2 s */
}

void system_watchdog_feed(void)
{
    IWDG->KR = 0xAAAAU;
}

uint32_t system_stop(bool button_held)
{
    /* O watchdog continua contando no Stop: 32 s de prazo, e o LPTIM1 acorda em 16 s para alimentá-lo. */
    watchdog_period(6U, 4095U);
    SysTick->CTRL &= ~SysTick_CTRL_TICKINT_Msk;

    LPTIM1->CR = LPTIM_CR_ENABLE;
    LPTIM1->ICR = LPTIM_ICR_ARROKCF | LPTIM_ICR_ARRMCF;
    LPTIM1->ARR = 3999U;
    (void)system_wait(&LPTIM1->ISR, LPTIM_ISR_ARROK, LPTIM_ISR_ARROK);
    LPTIM1->CR = LPTIM_CR_ENABLE | LPTIM_CR_SNGSTRT;

    PWR->CR1 = (PWR->CR1 & ~PWR_CR1_LPMS) | PWR_CR1_LPMS_0;
    const uint32_t lines = (1UL << ACC_INT_PIN) | (1UL << BUTTON_PIN) | (1UL << PGOOD_PIN);
    EXTI->RPR1 = lines;
    EXTI->FPR1 = lines;
    __disable_irq(); /* pedido que chegue agora ainda acorda o WFI */
    EXTI->IMR1 |= lines;
    /* nível já ativo antes de dormir: não haveria borda para acordar */
    uint32_t cause = GPIOA->IDR & (1UL << ACC_INT_PIN);
    cause |= ~GPIOA->IDR & (1UL << PGOOD_PIN); /* com USB, nunca entra em Stop */
    if (!button_held) {
        cause |= ~GPIOA->IDR & (1UL << BUTTON_PIN);
    }
    if (cause == 0U) {
        SCB->SCR |= SCB_SCR_SLEEPDEEP_Msk;
        __DSB();
        __WFI();
        SCB->SCR &= ~SCB_SCR_SLEEPDEEP_Msk;
        cause = (EXTI->RPR1 | EXTI->FPR1) & lines;
    }
    __enable_irq();
    EXTI->IMR1 &= ~lines;

    LPTIM1->CR = 0U;
    SysTick->CTRL |= SysTick_CTRL_TICKINT_Msk;
    watchdog_period(3U, 1999U);
    return cause;
}

_Noreturn void system_reset(void)
{
    __disable_irq();
    NVIC_SystemReset();
}
