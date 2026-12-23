#include "plan.h"

/* Pares de entrada, positiva << 4 | negativa. AINCOM (12) está no AGND. */
#define MUX_RTD   0x01U
#define MUX_TC    0x45U
#define MUX_CJ    0x92U
#define MUX_LOOP1 0x6CU
#define MUX_LOOP2 0x7CU

/* O filtro de 3 kΩ com 10 nF pede 1,1 ms para assentar em 24 bits. */
#define DELAY_1MS  (3U << 5)
#define DELAY_4MS  (4U << 5)
#define DELAY_8MS  (5U << 5) /* diagnóstico: 10 uA precisam carregar os capacitores */
#define PGA_ON     (1U << 3)
#define GAIN_1     0U
#define GAIN_8     3U
#define GAIN_32    5U

/* Conversão única, filtro de baixa latência. */
#define RATE_PRECISE 0xB4U /* chop, 20 amostras/s: rejeita 50 e 60 Hz */
#define RATE_FAST    0x39U /* sem chop, 400 amostras/s */
#define TIME_PRECISE 113U
#define TIME_FAST    3U

/* REFP0 com buffer e vigia de 0,3 V. A referência interna fica ligada nos dois
   casos, porque as fontes de corrente dependem dela. */
#define REF_RATIOMETRIC 0x52U
#define REF_INTERNAL    0x3AU

#define IDAC_250UA    0x04U
#define RAIL_FLAGS    0x80U
#define IDAC_RTD      0xF3U
#define IDAC_CJ       0xF8U
#define IDAC_NONE     0xFFU
#define VBIAS_TC      0x20U

#define SYS_BASE      0x13U /* CRC e byte de estado em cada leitura */
#define SYS_TEMP      (2U << 5)
#define SYS_AVDD      (3U << 5)
#define SYS_DVDD      (4U << 5)
#define SYS_BURNOUT   (7U << 5) /* 10 uA */

uint32_t plan_rtd_gain(uint32_t type)
{
    return (type == RTD_PT100) ? 8U : 1U;
}

bool plan_step(step_t step, const config_t *c, plan_t *plan)
{
    const bool tc = c->tc != TC_OFF;
    const bool rtd = c->rtd != RTD_OFF;
    uint8_t mux = 0U;
    uint8_t pga = DELAY_1MS;
    uint8_t rate = RATE_FAST;
    uint8_t ref = REF_INTERNAL;
    uint8_t idac = 0U;
    uint8_t idac_mux = IDAC_NONE;
    uint8_t sys = SYS_BASE;
    bool needed = true;

    switch (step) {
    case STEP_CJ:
        needed = tc;
        mux = MUX_CJ;
        pga = DELAY_4MS | PGA_ON | GAIN_1;
        rate = RATE_PRECISE;
        ref = REF_RATIOMETRIC;
        idac = IDAC_250UA;
        idac_mux = IDAC_CJ;
        break;
    case STEP_TC:
        needed = tc;
        mux = MUX_TC;
        pga = DELAY_4MS | PGA_ON | GAIN_32;
        rate = RATE_PRECISE;
        break;
    case STEP_TC_DIAG:
        needed = tc;
        mux = MUX_TC;
        pga = DELAY_8MS | PGA_ON | GAIN_1;
        idac = RAIL_FLAGS;
        sys |= SYS_BURNOUT;
        break;
    case STEP_RTD:
        needed = rtd;
        mux = MUX_RTD;
        pga = (uint8_t)(DELAY_4MS | PGA_ON | ((c->rtd == RTD_PT100) ? GAIN_8 : GAIN_1));
        rate = RATE_PRECISE;
        ref = REF_RATIOMETRIC;
        idac = IDAC_250UA;
        idac_mux = IDAC_RTD;
        break;
    case STEP_RTD_DIAG:
        needed = rtd;
        mux = MUX_RTD;
        pga = DELAY_8MS | PGA_ON | GAIN_1;
        ref = REF_RATIOMETRIC;
        idac = RAIL_FLAGS | IDAC_250UA;
        idac_mux = IDAC_RTD;
        sys |= SYS_BURNOUT;
        break;
    case STEP_LOOP1:
    case STEP_LOOP2:
        needed = (c->loops & ((step == STEP_LOOP1) ? 1U : 2U)) != 0U;
        mux = (step == STEP_LOOP1) ? MUX_LOOP1 : MUX_LOOP2;
        pga = DELAY_4MS; /* PGA desligado: a entrada chega perto do AGND */
        rate = RATE_PRECISE;
        break;
    case STEP_AVDD:
        sys |= SYS_AVDD;
        break;
    case STEP_DVDD:
        sys |= SYS_DVDD;
        break;
    case STEP_TEMP:
        pga |= PGA_ON;
        sys |= SYS_TEMP;
        break;
    default:
        needed = false;
        break;
    }
    if (needed) {
        *plan = (plan_t){.reg = {mux, pga, rate, ref, idac, idac_mux, tc ? VBIAS_TC : 0U, sys},
                         .time_ms = (rate == RATE_PRECISE) ? TIME_PRECISE : TIME_FAST};
    }
    return needed;
}
