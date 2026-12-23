/* Tabela de vetores e partida do STM32G431. */
#include <stdint.h>

#include "stm32g4xx.h"
#include "system.h"

extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;

int main(void);
void Reset_Handler(void);
void Default_Handler(void);

void SysTick_Handler(void);
void ADC1_2_IRQHandler(void);
void TIM1_BRK_TIM15_IRQHandler(void);
void USART3_IRQHandler(void);

/* Exceção ou interrupção não prevista: desliga a ponte e reinicia. */
void Default_Handler(void)
{
    system_fatal();
}

void Reset_Handler(void)
{
    /* Unidade de ponto flutuante, antes de qualquer conta. */
    SCB->CPACR |= 0xFUL << 20;
    __DSB();
    __ISB();

    const uint32_t *src = &_sidata;
    for (uint32_t *dst = &_sdata; dst < &_edata;) {
        *dst++ = *src++;
    }
    for (uint32_t *dst = &_sbss; dst < &_ebss;) {
        *dst++ = 0U;
    }
    (void)main();
    system_fatal();
}

typedef void (*vector_t)(void);

#define IRQ(n) (16 + (n))

__attribute__((section(".isr_vector"), used))
static const union {
    const void *stack;
    vector_t handler;
} vectors[IRQ(102)] = {
    [0] = {.stack = &_estack},
    [1] = {.handler = Reset_Handler},
    [2 ... 6] = {.handler = Default_Handler}, /* inclui a falha do cristal (NMI) */
    [11 ... 12] = {.handler = Default_Handler},
    [14] = {.handler = Default_Handler},
    [15] = {.handler = SysTick_Handler},
    [IRQ(0) ... IRQ(17)] = {.handler = Default_Handler},
    [IRQ(18)] = {.handler = ADC1_2_IRQHandler},
    [IRQ(19) ... IRQ(23)] = {.handler = Default_Handler},
    [IRQ(24)] = {.handler = TIM1_BRK_TIM15_IRQHandler},
    [IRQ(25) ... IRQ(38)] = {.handler = Default_Handler},
    [IRQ(39)] = {.handler = USART3_IRQHandler},
    [IRQ(40) ... IRQ(101)] = {.handler = Default_Handler},
};
