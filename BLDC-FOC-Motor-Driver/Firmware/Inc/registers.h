/* Combinações de bits que o cabeçalho da ST não traz com nome próprio. */
#ifndef REGISTERS_H
#define REGISTERS_H

#include "stm32g4xx.h"

#define FLASH_SR_ERRORS        (FLASH_SR_OPERR | FLASH_SR_PROGERR | FLASH_SR_WRPERR | FLASH_SR_PGAERR | \
                                FLASH_SR_SIZERR | FLASH_SR_PGSERR | FLASH_SR_MISERR | FLASH_SR_FASTERR | \
                                FLASH_SR_RDERR | FLASH_SR_OPTVERR)
#define ADC_CCR_CKMODE_DIV4    ADC_CCR_CKMODE       /* os dois bits em 1 */
#define ADC_JSQR_JEXTEN_RISING ADC_JSQR_JEXTEN_0
#define DAC_MCR_MODE1_INTERNAL (3UL << DAC_MCR_MODE1_Pos) /* sem buffer, só para dentro do chip */
#define DAC_MCR_MODE2_INTERNAL (3UL << DAC_MCR_MODE2_Pos)
#define DAC_MCR_HFSEL_160      DAC_MCR_HFSEL_1      /* barramento acima de 160 MHz */
#define SPI_CR2_DS_16BIT       SPI_CR2_DS
#define FDCAN_CCCR_MODES       (FDCAN_CCCR_ASM | FDCAN_CCCR_MON | FDCAN_CCCR_DAR | FDCAN_CCCR_TEST | \
                                FDCAN_CCCR_FDOE | FDCAN_CCCR_BRSE)

/* Mesma posição em todos os canais do CCMR e nas duas filas do FDCAN */
#define TIM_CCMR_OCPE          TIM_CCMR1_OC1PE
#define TIM_CCMR_OCM_Pos       TIM_CCMR1_OC1M_Pos
#define FDCAN_RXFS_FILL        FDCAN_RXF0S_F0FL
#define FDCAN_RXFS_GET_Pos     FDCAN_RXF0S_F0GI_Pos

#endif
