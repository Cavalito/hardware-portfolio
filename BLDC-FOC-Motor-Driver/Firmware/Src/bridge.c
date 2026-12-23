#include "bridge.h"

#include "board.h"
#include "gpio.h"
#include "params.h"
#include "system.h"

#define PWM_PERIOD   ((uint32_t)((float)SYSTEM_CLOCK_HZ / (2.0f * PWM_HZ)))
#define DEAD_TIME    34U            /* 200 ns, além dos 100 ns do DRV8323 */
#define BREAK_FILTER 4UL            /* 6 amostras a 85 MHz */
#define SAMPLE_LEAD  14U            /* a conversão começa 82 ns antes do centro */
#define TRIGGER_TIM1_TRGO2 8UL
#define TRGO2_OC4REF 7UL
#define PWM1         6UL
#define PWM2         7UL
#define VREFINT_CHANNEL 18UL
#define SUPPLY_SAMPLES 32U
#define CCER_BRIDGE  0x0555UL       /* CH1..CH3 e CH1N..CH3N */
/* Proporcional a VDDA: 26 A em 3,3 V, 24,9 A em 3,16 V e 26,9 A em 3,41 V. */
#define COMP_LEVEL   ((uint32_t)((1.65f + 0.05f * CURRENT_COMP_A) * (4096.0f / 3.3f)))

void bridge_pins_init(void)
{
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN | RCC_AHB2ENR_GPIOBEN | RCC_AHB2ENR_GPIOCEN;
    (void)RCC->AHB2ENR;

    gpio_write(DRV_EN_PORT, DRV_EN_PIN, 0U);
    gpio_mode(DRV_EN_PORT, DRV_EN_PIN, GPIO_OUTPUT);
    gpio_write(BRAKE_PORT, BRAKE_PIN, 0U);
    gpio_mode(BRAKE_PORT, BRAKE_PIN, GPIO_OUTPUT);
    gpio_write(DRV_CAL_PORT, DRV_CAL_PIN, 0U);
    gpio_mode(DRV_CAL_PORT, DRV_CAL_PIN, GPIO_OUTPUT);
    gpio_write(CAN_STB_PORT, CAN_STB_PIN, 1U);
    gpio_mode(CAN_STB_PORT, CAN_STB_PIN, GPIO_OUTPUT);
    gpio_write(ENC_CS_PORT, ENC_CS_PIN, 1U);
    gpio_mode(ENC_CS_PORT, ENC_CS_PIN, GPIO_OUTPUT);
    gpio_write(EXT_CS_PORT, EXT_CS_PIN, 1U);
    gpio_mode(EXT_CS_PORT, EXT_CS_PIN, GPIO_OUTPUT);
    gpio_write(DRV_CS_PORT, DRV_CS_PIN, 1U);
    gpio_mode(DRV_CS_PORT, DRV_CS_PIN, GPIO_OUTPUT);
    bridge_leds(false, true);
    gpio_mode(LED_PORT, LED_RUN_PIN, GPIO_OUTPUT);
    gpio_mode(LED_PORT, LED_FLT_PIN, GPIO_OUTPUT);
}

static void comparators_init(void)
{
    /* Uma referência interna para as três fases: corrente saindo da placa. */
    DAC3->MCR = DAC_MCR_HFSEL_160 | DAC_MCR_MODE1_INTERNAL | DAC_MCR_MODE2_INTERNAL;
    DAC3->DHR12R1 = COMP_LEVEL;
    DAC3->DHR12R2 = COMP_LEVEL;
    DAC3->CR = DAC_CR_EN1 | DAC_CR_EN2;

    const uint32_t common = (4UL << COMP_CSR_INMSEL_Pos) | (2UL << COMP_CSR_HYST_Pos) | COMP_CSR_EN;
    COMP1->CSR = common;                    /* PA1, fase B */
    COMP2->CSR = common | COMP_CSR_INPSEL;  /* PA3, fase C */
    COMP3->CSR = common;                    /* PA0, fase A */
}

void bridge_init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_TIM1EN | RCC_APB2ENR_SYSCFGEN;
    RCC->AHB2ENR |= RCC_AHB2ENR_DAC3EN | RCC_AHB2ENR_ADC12EN;
    (void)RCC->AHB2ENR;
    SYSCFG->CFGR2 = SYSCFG_CFGR2_CLL;       /* núcleo travado também aciona o break */
    comparators_init();
    /* Núcleo parado no depurador: o contador para e, com OSSI, as saídas vão a zero. */
    DBGMCU->APB2FZ |= DBGMCU_APB2FZ_DBG_TIM1_STOP;

    /* Centrado: o canal superior conduz em torno de CNT = 0 e o inferior, em
       torno de CNT = ARR, onde a corrente dos shunts é medida. */
    TIM1->CR1 = TIM_CR1_CMS_0 | TIM_CR1_ARPE;
    TIM1->CR2 = TRGO2_OC4REF << TIM_CR2_MMS2_Pos;
    TIM1->ARR = PWM_PERIOD;
    TIM1->RCR = 1U;                         /* uma atualização por período, em CNT = 0 */
    TIM1->CCMR1 = (PWM1 << TIM_CCMR_OCM_Pos) | TIM_CCMR_OCPE |
                  (((PWM1 << TIM_CCMR_OCM_Pos) | TIM_CCMR_OCPE) << 8);
    TIM1->CCMR2 = (PWM1 << TIM_CCMR_OCM_Pos) | TIM_CCMR_OCPE | ((PWM2 << TIM_CCMR_OCM_Pos) << 8);
    TIM1->CCR1 = 0U;
    TIM1->CCR2 = 0U;
    TIM1->CCR3 = 0U;
    TIM1->CCR4 = PWM_PERIOD - SAMPLE_LEAD;
    TIM1->AF1 = TIM1_AF1_BKINE | TIM1_AF1_BKINP | TIM1_AF1_BKCMP1E | TIM1_AF1_BKCMP2E | TIM1_AF1_BKCMP3E;
    /* Com MOE = 0 as seis saídas ficam em zero, e não soltas. */
    TIM1->BDTR = DEAD_TIME | TIM_BDTR_OSSI | TIM_BDTR_OSSR | TIM_BDTR_BKE | TIM_BDTR_BKP |
                 (BREAK_FILTER << TIM_BDTR_BKF_Pos);
    TIM1->CCER = CCER_BRIDGE;
    TIM1->EGR = TIM_EGR_UG;
    TIM1->SR = 0U;

    gpio_pull(DRV_FAULT_PORT, DRV_FAULT_PIN, GPIO_PULL_UP);
    gpio_alternate(DRV_FAULT_PORT, DRV_FAULT_PIN, DRV_FAULT_AF);
    for (uint32_t pin = 8U; pin <= 10U; pin++) {
        gpio_alternate(GPIOA, pin, PWM_AF);
    }
    gpio_alternate(GPIOB, 13U, PWM_AF);
    gpio_alternate(GPIOB, 14U, PWM_AF);
    gpio_alternate(GPIOB, 15U, PWM_CH3N_AF);
}

static bool adc_start(ADC_TypeDef *adc)
{
    adc->CR = 0U;                           /* sai do modo de baixo consumo */
    adc->CR = ADC_CR_ADVREGEN;
    system_wait_cycles(system_cycles(), 20U * (SYSTEM_CLOCK_HZ / 1000000UL));
    adc->CR = ADC_CR_ADVREGEN | ADC_CR_ADCAL;
    if (!system_wait_bits(&adc->CR, ADC_CR_ADCAL, 0U)) {
        return false;
    }
    system_wait_cycles(system_cycles(), 100U); /* quatro ciclos do ADC após calibrar */
    adc->ISR = ADC_ISR_ADRDY;
    adc->CR = ADC_CR_ADVREGEN | ADC_CR_ADEN;
    return system_wait_bits(&adc->ISR, ADC_ISR_ADRDY, ADC_ISR_ADRDY);
}

/* A referência interna divide o ADC1 com as correntes: conversão regular, curta
   o bastante para caber entre dois disparos. */
static bool supply_init(uint16_t *supply)
{
    uint32_t sum = 0U;
    ADC1->SQR1 = VREFINT_CHANNEL << ADC_SQR1_SQ1_Pos;
    for (uint32_t i = 0U; i < SUPPLY_SAMPLES; i++) {
        ADC1->CR |= ADC_CR_ADSTART;
        if (!system_wait_bits(&ADC1->ISR, ADC_ISR_EOC, ADC_ISR_EOC)) {
            return false;
        }
        sum += ADC1->DR;
    }
    *supply = (uint16_t)(sum / SUPPLY_SAMPLES);
    return true;
}

uint16_t bridge_supply_next(void)
{
    const uint16_t last = (uint16_t)ADC1->DR;
    ADC1->CR |= ADC_CR_ADSTART;
    return last;
}

bool bridge_adc_init(uint16_t *supply)
{
    /* Os pinos analógicos já estão no modo certo após o reset. */
    ADC12_COMMON->CCR = ADC_CCR_CKMODE_DIV4 | ADC_CCR_VREFEN;   /* 42,5 MHz */
    if (!adc_start(ADC1) || !adc_start(ADC2)) {
        return false;
    }
    const uint32_t trigger = (TRIGGER_TIM1_TRGO2 << ADC_JSQR_JEXTSEL_Pos) | ADC_JSQR_JEXTEN_RISING;
    /* 6,5 ciclos nas correntes; 24,5 na tensão e na temperatura; 247,5 (5,8 us)
       na referência interna, que pede 4 us. */
    ADC1->SMPR1 = (1UL << 3) | (3UL << 9) | (1UL << 12);
    ADC1->SMPR2 = (3UL << ADC_SMPR2_SMP15_Pos) | (6UL << ADC_SMPR2_SMP18_Pos);
    ADC2->SMPR1 = 1UL << 6;
    ADC1->CFGR = ADC_CFGR_JQDIS | ADC_CFGR_OVRMOD;
    ADC2->CFGR = ADC_CFGR_JQDIS;
    if (!supply_init(supply)) {
        return false;
    }
    ADC1->JSQR = 3U | trigger | (1UL << ADC_JSQR_JSQ1_Pos) | (4UL << ADC_JSQR_JSQ2_Pos) |
                 (3UL << ADC_JSQR_JSQ3_Pos) | (15UL << ADC_JSQR_JSQ4_Pos);
    ADC2->JSQR = trigger | (2UL << ADC_JSQR_JSQ1_Pos);
    ADC2->CR = ADC_CR_ADVREGEN | ADC_CR_ADEN | ADC_CR_JADSTART;
    ADC1->IER = ADC_IER_JEOSIE;
    ADC1->CR = ADC_CR_ADVREGEN | ADC_CR_ADEN | ADC_CR_JADSTART;
    TIM1->CR1 |= TIM_CR1_CEN;
    return true;
}

bridge_raw_t bridge_read(void)
{
    return (bridge_raw_t){
        .ia = (uint16_t)ADC1->JDR1,
        .ib = (uint16_t)ADC2->JDR1,
        .ic = (uint16_t)ADC1->JDR2,
        .vbus = (uint16_t)ADC1->JDR3,
        .temp = (uint16_t)ADC1->JDR4,
    };
}

void bridge_adc_acknowledge(void)
{
    ADC1->ISR = ADC_ISR_JEOS;
}

bool bridge_enable(bool on)
{
    if (!on) {
        TIM1->BDTR &= ~TIM_BDTR_MOE;
        return true;
    }
    if (bridge_break_pending()) {
        return false;
    }
    TIM1->BDTR |= TIM_BDTR_MOE;
    return true;
}

void bridge_set_duty(abc_t duty)
{
    const float period = (float)PWM_PERIOD;
    TIM1->CCR1 = (uint32_t)(duty.a * period);
    TIM1->CCR2 = (uint32_t)(duty.b * period);
    TIM1->CCR3 = (uint32_t)(duty.c * period);
}

bool bridge_break_pending(void)
{
    return (TIM1->SR & (TIM_SR_BIF | TIM_SR_SBIF)) != 0U;
}

bool bridge_break_clear(void)
{
    TIM1->SR = ~(TIM_SR_BIF | TIM_SR_SBIF);
    system_wait_cycles(system_cycles(), 200U);
    if (bridge_break_pending()) {
        return false;
    }
    TIM1->DIER = TIM_DIER_BIE;
    return true;
}

void bridge_break_irq_ack(void)
{
    /* A marca fica acesa para impedir religar; só a interrupção é calada. */
    TIM1->DIER = 0U;
}

bool bridge_driver_fault(void)
{
    return gpio_read(DRV_FAULT_PORT, DRV_FAULT_PIN) == 0U;
}

void bridge_brake(bool on)
{
    gpio_write(BRAKE_PORT, BRAKE_PIN, on ? 1U : 0U);
}

void bridge_leds(bool run, bool fault)
{
    gpio_write(LED_PORT, LED_RUN_PIN, run ? 0U : 1U);
    gpio_write(LED_PORT, LED_FLT_PIN, fault ? 0U : 1U);
}

void bridge_kill(void)
{
    if ((RCC->APB2ENR & RCC_APB2ENR_TIM1EN) != 0U) {
        TIM1->BDTR &= ~TIM_BDTR_MOE;
    }
    if ((RCC->AHB2ENR & RCC_AHB2ENR_GPIOBEN) != 0U) {
        gpio_write(BRAKE_PORT, BRAKE_PIN, 0U);
        gpio_write(DRV_EN_PORT, DRV_EN_PIN, 0U);
    }
}
