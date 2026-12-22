#include "board.h"

extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;

int main(void);
void Reset_Handler(void);

/* Qualquer exceção não prevista cai aqui: saída desligada e reset. */
void Default_Handler(void)
{
    board_panic();
}

#define WEAK_HANDLER(name) void name(void) __attribute__((weak, alias("Default_Handler")))

WEAK_HANDLER(NMI_Handler);
WEAK_HANDLER(HardFault_Handler);
WEAK_HANDLER(SVC_Handler);
WEAK_HANDLER(PendSV_Handler);
WEAK_HANDLER(SysTick_Handler);
WEAK_HANDLER(EXTI4_15_IRQHandler);
WEAK_HANDLER(USART2_IRQHandler);

typedef void (*vector_t)(void);

#define IRQ(n) [16 + (n)]

__attribute__((section(".isr_vector"), used))
static const vector_t vectors[16 + 30] = {
    [0] = (vector_t)(uintptr_t)&_estack,
    [1] = Reset_Handler,
    [2] = NMI_Handler,
    [3] = HardFault_Handler,
    [11] = SVC_Handler,
    [14] = PendSV_Handler,
    [15] = SysTick_Handler,
    IRQ(WWDG_IRQn) = Default_Handler,
    IRQ(PVD_IRQn) = Default_Handler,
    IRQ(RTC_TAMP_IRQn) = Default_Handler,
    IRQ(FLASH_IRQn) = Default_Handler,
    IRQ(RCC_IRQn) = Default_Handler,
    IRQ(EXTI0_1_IRQn) = Default_Handler,
    IRQ(EXTI2_3_IRQn) = Default_Handler,
    IRQ(EXTI4_15_IRQn) = EXTI4_15_IRQHandler,
    IRQ(DMA1_Channel1_IRQn) = Default_Handler,
    IRQ(DMA1_Channel2_3_IRQn) = Default_Handler,
    IRQ(DMA1_Ch4_5_DMAMUX1_OVR_IRQn) = Default_Handler,
    IRQ(ADC1_IRQn) = Default_Handler,
    IRQ(TIM1_BRK_UP_TRG_COM_IRQn) = Default_Handler,
    IRQ(TIM1_CC_IRQn) = Default_Handler,
    IRQ(TIM2_IRQn) = Default_Handler,
    IRQ(TIM3_IRQn) = Default_Handler,
    IRQ(LPTIM1_IRQn) = Default_Handler,
    IRQ(LPTIM2_IRQn) = Default_Handler,
    IRQ(TIM14_IRQn) = Default_Handler,
    IRQ(TIM16_IRQn) = Default_Handler,
    IRQ(TIM17_IRQn) = Default_Handler,
    IRQ(I2C1_IRQn) = Default_Handler,
    IRQ(I2C2_IRQn) = Default_Handler,
    IRQ(SPI1_IRQn) = Default_Handler,
    IRQ(SPI2_IRQn) = Default_Handler,
    IRQ(USART1_IRQn) = Default_Handler,
    IRQ(USART2_IRQn) = USART2_IRQHandler,
    IRQ(LPUART1_IRQn) = Default_Handler,
};

void Reset_Handler(void)
{
    uint32_t *src = &_sidata;

    for (uint32_t *dst = &_sdata; dst < &_edata;) {
        *dst++ = *src++;
    }
    for (uint32_t *dst = &_sbss; dst < &_ebss;) {
        *dst++ = 0;
    }
    SCB->VTOR = FLASH_BASE;
    (void)main();
    board_panic();
}
