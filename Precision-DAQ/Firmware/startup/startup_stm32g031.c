/* Tabela de vetores e partida do STM32G031. */
#include <stdint.h>

#include "system.h"

extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;

int main(void);
void Reset_Handler(void);
void Default_Handler(void);

void SysTick_Handler(void);
void USART1_IRQHandler(void);

/* Exceção ou interrupção não prevista: reinicia. */
void Default_Handler(void)
{
    system_reset();
}

void Reset_Handler(void)
{
    const uint32_t *src = &_sidata;
    for (uint32_t *dst = &_sdata; dst < &_edata;) {
        *dst++ = *src++;
    }
    for (uint32_t *dst = &_sbss; dst < &_ebss;) {
        *dst++ = 0U;
    }
    (void)main();
    system_reset();
}

typedef void (*vector_t)(void);

#define IRQ(n) (16 + (n))

__attribute__((section(".isr_vector"), used))
static const union {
    const void *stack;
    vector_t handler;
} vectors[IRQ(30)] = {
    [0] = {.stack = &_estack},
    [1] = {.handler = Reset_Handler},
    [2] = {.handler = Default_Handler},   /* NMI */
    [3] = {.handler = Default_Handler},   /* HardFault */
    [11] = {.handler = Default_Handler},  /* SVC */
    [14] = {.handler = Default_Handler},  /* PendSV */
    [15] = {.handler = SysTick_Handler},
    [IRQ(0) ... IRQ(26)] = {.handler = Default_Handler},
    [IRQ(27)] = {.handler = USART1_IRQHandler},
    [IRQ(28) ... IRQ(29)] = {.handler = Default_Handler},
};
