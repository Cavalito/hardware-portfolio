#include "io.h"

#include "board.h"
#include "gpio.h"

#define BIT(n) (1UL << (n))
#define CLR(n) (1UL << ((n) + 16U))

/* Leituras do pino de falha na interrupção, contra ruído. */
#define FAULT_CONFIRM_READS 8U

static volatile uint32_t fault_trips;

void EXTI2_3_IRQHandler(void);

void io_outputs_kill(void)
{
    RCC->IOPENR |= RCC_IOPENR_GPIOBEN | RCC_IOPENR_GPIOCEN;
    (void)RCC->IOPENR;
    DO_EN_N_PORT->BSRR = BIT(DO_EN_N_PIN);
    DO3_PORT->BSRR = CLR(DO3_PIN) | CLR(DO4_PIN);
    DO1_PORT->BSRR = CLR(DO1_PIN) | CLR(DO2_PIN);
}

void io_init(void)
{
    RCC->IOPENR |= RCC_IOPENR_GPIOAEN | RCC_IOPENR_GPIOBEN | RCC_IOPENR_GPIOCEN |
                   RCC_IOPENR_GPIODEN;
    (void)RCC->IOPENR;

    /* Os níveis são gravados antes de os pinos virarem saída. */
    io_outputs_kill();
    gpio_mode(DO_EN_N_PORT, DO_EN_N_PIN, GPIO_OUTPUT);
    gpio_mode(DO1_PORT, DO1_PIN, GPIO_OUTPUT);
    gpio_mode(DO2_PORT, DO2_PIN, GPIO_OUTPUT);
    gpio_mode(DO3_PORT, DO3_PIN, GPIO_OUTPUT);
    gpio_mode(DO4_PORT, DO4_PIN, GPIO_OUTPUT);

    gpio_write(CAN_STB_PORT, CAN_STB_PIN, 1U);
    gpio_mode(CAN_STB_PORT, CAN_STB_PIN, GPIO_OUTPUT);

    io_leds(false, false, false);
    gpio_mode(LED_PORT, LED_RUN_PIN, GPIO_OUTPUT);
    gpio_mode(LED_PORT, LED_ERR_PIN, GPIO_OUTPUT);
    gpio_mode(LED_PORT, LED_COM_PIN, GPIO_OUTPUT);

    for (uint32_t i = 0U; i < 4U; i++) {
        gpio_mode(DI_PORT, DI_FIRST_PIN + i, GPIO_INPUT);
    }

    gpio_mode(DO_FAULT_N_PORT, DO_FAULT_N_PIN, GPIO_INPUT);
    EXTI->EXTICR[0] = (EXTI->EXTICR[0] & ~EXTI_EXTICR1_EXTI2) | EXTI_EXTICR1_EXTI2_0;
    EXTI->FTSR1 |= BIT(DO_FAULT_N_PIN);
    EXTI->FPR1 = BIT(DO_FAULT_N_PIN);
    EXTI->IMR1 |= BIT(DO_FAULT_N_PIN);
    NVIC_SetPriority(EXTI2_3_IRQn, 0U);
    NVIC_EnableIRQ(EXTI2_3_IRQn);
    /* Os pinos sem uso já saem do reset como analógicos. */
}

void EXTI2_3_IRQHandler(void)
{
    EXTI->FPR1 = BIT(DO_FAULT_N_PIN);
    for (uint32_t i = 0U; i < FAULT_CONFIRM_READS; i++) {
        if (!io_fault_active()) {
            return;
        }
    }
    io_outputs_kill();
    fault_trips++;
}

uint8_t io_read_dip(void)
{
    gpio_pull(DIP1_PORT, DIP1_PIN, GPIO_PULL_UP);
    gpio_mode(DIP1_PORT, DIP1_PIN, GPIO_INPUT);
    for (uint32_t i = 0U; i < 5U; i++) {
        gpio_pull(DIP2_6_PORT, DIP2_PIN + i, GPIO_PULL_UP);
        gpio_mode(DIP2_6_PORT, DIP2_PIN + i, GPIO_INPUT);
    }
    gpio_pull(DIP7_8_PORT, DIP7_PIN, GPIO_PULL_UP);
    gpio_mode(DIP7_8_PORT, DIP7_PIN, GPIO_INPUT);
    gpio_pull(DIP7_8_PORT, DIP8_PIN, GPIO_PULL_UP);
    gpio_mode(DIP7_8_PORT, DIP8_PIN, GPIO_INPUT);

    /* Cerca de 100 us ou mais para os pull-ups carregarem as trilhas. */
    for (volatile uint32_t i = 0U; i < 2000U; i++) {
    }

    uint32_t level = gpio_read(DIP1_PORT, DIP1_PIN);
    level |= ((DIP2_6_PORT->IDR >> DIP2_PIN) & 0x1FU) << 1;
    level |= gpio_read(DIP7_8_PORT, DIP7_PIN) << 6;
    level |= gpio_read(DIP7_8_PORT, DIP8_PIN) << 7;

    /* Em modo analógico, a chave fechada não consome pelo pull-up
       e a chave aberta não deixa a entrada flutuando. */
    gpio_mode(DIP1_PORT, DIP1_PIN, GPIO_ANALOG);
    gpio_pull(DIP1_PORT, DIP1_PIN, GPIO_NO_PULL);
    for (uint32_t i = 0U; i < 5U; i++) {
        gpio_mode(DIP2_6_PORT, DIP2_PIN + i, GPIO_ANALOG);
        gpio_pull(DIP2_6_PORT, DIP2_PIN + i, GPIO_NO_PULL);
    }
    gpio_mode(DIP7_8_PORT, DIP7_PIN, GPIO_ANALOG);
    gpio_pull(DIP7_8_PORT, DIP7_PIN, GPIO_NO_PULL);
    gpio_mode(DIP7_8_PORT, DIP8_PIN, GPIO_ANALOG);
    gpio_pull(DIP7_8_PORT, DIP8_PIN, GPIO_NO_PULL);

    return (uint8_t)(~level & 0xFFU);
}

uint8_t io_read_inputs(void)
{
    return (uint8_t)((~DI_PORT->IDR >> DI_FIRST_PIN) & 0x0FU);
}

void io_outputs_apply(bool enable, uint8_t mask, uint32_t seen_trips)
{
    const uint32_t primask = __get_PRIMASK();
    __disable_irq();
    if (!enable || (fault_trips != seen_trips)) {
        io_outputs_kill();
    } else {
        /* Habilita com os comandos atuais e só depois muda os canais. */
        gpio_write(DO_EN_N_PORT, DO_EN_N_PIN, 0U);
        gpio_write(DO1_PORT, DO1_PIN, mask & 1U);
        gpio_write(DO2_PORT, DO2_PIN, mask & 2U);
        gpio_write(DO3_PORT, DO3_PIN, mask & 4U);
        gpio_write(DO4_PORT, DO4_PIN, mask & 8U);
    }
    __set_PRIMASK(primask);
}

bool io_fault_active(void)
{
    return gpio_read(DO_FAULT_N_PORT, DO_FAULT_N_PIN) == 0U;
}

uint32_t io_fault_trips(void)
{
    return fault_trips;
}

void io_leds(bool run, bool err, bool com)
{
    gpio_write(LED_PORT, LED_RUN_PIN, run);
    gpio_write(LED_PORT, LED_ERR_PIN, err);
    gpio_write(LED_PORT, LED_COM_PIN, com);
}
