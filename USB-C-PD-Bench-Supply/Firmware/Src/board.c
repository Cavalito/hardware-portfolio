#include "board.h"

static volatile uint32_t millis;
static volatile bool alert_latched;
static uint32_t reset_flags;

void gpio_mode(GPIO_TypeDef *port, uint32_t pin, gpio_mode_t mode)
{
    port->MODER = (port->MODER & ~(3UL << (pin * 2U))) | ((uint32_t)mode << (pin * 2U));
}

void gpio_af(GPIO_TypeDef *port, uint32_t pin, uint32_t af)
{
    uint32_t shift = (pin & 7U) * 4U;

    port->AFR[pin >> 3] = (port->AFR[pin >> 3] & ~(0xFUL << shift)) | (af << shift);
    gpio_mode(port, pin, GPIO_AF);
}

static void gpio_init(void)
{
    RCC->IOPENR |= RCC_IOPENR_GPIOAEN | RCC_IOPENR_GPIOBEN | RCC_IOPENR_GPIOCEN;
    (void)RCC->IOPENR;

    /* O nível é definido antes do modo, para o pino nunca passar por 1. */
    GPIOA->BSRR = PIN_LOW(PIN_OUT_EN) | PIN_LOW(PIN_LED_ST) | PIN_LOW(PIN_LED_OUT);
    gpio_mode(GPIOA, PIN_OUT_EN, GPIO_OUT);
    gpio_mode(GPIOA, PIN_LED_ST, GPIO_OUT);
    gpio_mode(GPIOA, PIN_LED_OUT, GPIO_OUT);
    gpio_mode(GPIOA, PIN_PD_PG_N, GPIO_IN);
    gpio_mode(GPIOB, PIN_ENC_SW, GPIO_IN);
    gpio_mode(GPIOC, PIN_INA_ALERT_N, GPIO_IN);

    /* CFG1 solto em dreno aberto: o CH224K pede 5 V. */
    GPIOB->OTYPER |= 1UL << PIN_PD_CFG1;
    GPIOB->BSRR = PIN_HIGH(PIN_PD_CFG1) | PIN_LOW(PIN_PD_CFG2) | PIN_LOW(PIN_PD_CFG3);
    gpio_mode(GPIOB, PIN_PD_CFG1, GPIO_OUT);
    gpio_mode(GPIOB, PIN_PD_CFG2, GPIO_OUT);
    gpio_mode(GPIOB, PIN_PD_CFG3, GPIO_OUT);
}

static void alert_init(void)
{
    EXTI->EXTICR[PIN_INA_ALERT_N / 4U] =
        (EXTI->EXTICR[PIN_INA_ALERT_N / 4U] & ~(0xFFUL << ((PIN_INA_ALERT_N % 4U) * 8U))) |
        (2UL << ((PIN_INA_ALERT_N % 4U) * 8U)); /* 2 = porta C */
    EXTI->FTSR1 |= 1UL << PIN_INA_ALERT_N;
    EXTI->FPR1 = 1UL << PIN_INA_ALERT_N;
    EXTI->IMR1 |= 1UL << PIN_INA_ALERT_N;
    NVIC_SetPriority(EXTI4_15_IRQn, 0);
    NVIC_EnableIRQ(EXTI4_15_IRQn);
}

void board_init(void)
{
    gpio_init();

    reset_flags = RCC->CSR;
    RCC->CSR |= RCC_CSR_RMVF;

    (void)SysTick_Config(BOARD_CLOCK_HZ / 1000U);
    NVIC_SetPriority(SysTick_IRQn, 3);
    alert_init();
}

void SysTick_Handler(void)
{
    millis++;
}

uint32_t board_millis(void)
{
    return millis;
}

void board_delay_us(uint32_t us)
{
    /* Cada volta gasta 4 ciclos no Cortex-M0+: a espera nunca é menor que a pedida. */
    for (uint32_t n = us * (BOARD_CLOCK_HZ / 4000000U) + 1U; n > 0U; n--) {
        __NOP();
        __NOP();
    }
}

void board_watchdog_start(void)
{
    /* 32 kHz / 16 = 2 kHz; 1000 contagens = 0,5 s. Parado só com depurador em pausa. */
    RCC->APBENR1 |= RCC_APBENR1_DBGEN;
    DBG->APBFZ1 |= DBG_APB_FZ1_DBG_IWDG_STOP;

    IWDG->KR = 0xCCCCU;
    IWDG->KR = 0x5555U;
    IWDG->PR = 2U;
    IWDG->RLR = 999U;
    uint32_t start = millis;
    while (IWDG->SR != 0U && millis - start < 50U) {
    }
    IWDG->KR = 0xAAAAU;
}

void board_watchdog_feed(void)
{
    IWDG->KR = 0xAAAAU;
}

const char *board_reset_cause(void)
{
    if (reset_flags & RCC_CSR_IWDGRSTF) {
        return "watchdog";
    }
    if (reset_flags & RCC_CSR_SFTRSTF) {
        return "software";
    }
    if (reset_flags & RCC_CSR_PWRRSTF) {
        return "energia";
    }
    return "pino";
}

void EXTI4_15_IRQHandler(void)
{
    /* Primeiro desliga, depois registra. A leitura do INA226 fica para o laço principal. */
    GPIOA->BSRR = PIN_LOW(PIN_OUT_EN) | PIN_LOW(PIN_LED_OUT);
    EXTI->FPR1 = 1UL << PIN_INA_ALERT_N;
    alert_latched = true;
}

static bool alert_pin_low(void)
{
    return (GPIOC->IDR & (1UL << PIN_INA_ALERT_N)) == 0U;
}

bool board_output_on(void)
{
    bool ok;

    /* Sem interrupção entre o teste e a escrita: um alerta nesse intervalo
     * seria desfeito pela própria ordem de ligar. */
    __disable_irq();
    ok = !alert_latched && !alert_pin_low();
    if (ok) {
        GPIOA->BSRR = PIN_HIGH(PIN_OUT_EN);
    } else {
        alert_latched = true;
    }
    __enable_irq();
    return ok;
}

void board_output_off(void)
{
    GPIOA->BSRR = PIN_LOW(PIN_OUT_EN);
}

bool board_output_is_on(void)
{
    return (GPIOA->ODR & (1UL << PIN_OUT_EN)) != 0U;
}

bool board_alert_latched(void)
{
    return alert_latched;
}

bool board_alert_clear(void)
{
    bool ok;

    __disable_irq();
    ok = !alert_pin_low();
    if (ok) {
        EXTI->FPR1 = 1UL << PIN_INA_ALERT_N;
        NVIC_ClearPendingIRQ(EXTI4_15_IRQn);
        alert_latched = false;
    }
    __enable_irq();
    return ok;
}

void board_led_status(bool on)
{
    GPIOA->BSRR = on ? PIN_HIGH(PIN_LED_ST) : PIN_LOW(PIN_LED_ST);
}

void board_led_output(bool on)
{
    GPIOA->BSRR = on ? PIN_HIGH(PIN_LED_OUT) : PIN_LOW(PIN_LED_OUT);
}

void board_panic(void)
{
    __disable_irq();
    RCC->IOPENR |= RCC_IOPENR_GPIOAEN | RCC_IOPENR_GPIOBEN;
    (void)RCC->IOPENR;
    GPIOA->BSRR = PIN_LOW(PIN_OUT_EN);
    GPIOB->BSRR = PIN_HIGH(PIN_PD_CFG1);
    NVIC_SystemReset();
}
