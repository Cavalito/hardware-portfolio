/* Tabela de vetores e partida do STM32G031. */
#include <stdint.h>

#include "system.h"

extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;

int main(void);
void Reset_Handler(void);
void Default_Handler(void);

void SysTick_Handler(void);
void EXTI0_1_IRQHandler(void);
void EXTI2_3_IRQHandler(void);
void TIM1_BRK_UP_TRG_COM_IRQHandler(void);
void LPTIM1_IRQHandler(void);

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
    [IRQ(0) ... IRQ(4)] = {.handler = Default_Handler},
    [IRQ(5)] = {.handler = EXTI0_1_IRQHandler},
    [IRQ(6)] = {.handler = EXTI2_3_IRQHandler},
    [IRQ(7) ... IRQ(12)] = {.handler = Default_Handler},
    [IRQ(13)] = {.handler = TIM1_BRK_UP_TRG_COM_IRQHandler},
    [IRQ(14) ... IRQ(16)] = {.handler = Default_Handler},
    [IRQ(17)] = {.handler = LPTIM1_IRQHandler},
    [IRQ(18) ... IRQ(29)] = {.handler = Default_Handler},
};
