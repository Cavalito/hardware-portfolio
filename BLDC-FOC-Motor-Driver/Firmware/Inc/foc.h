/* Matemática do FOC: sem acesso a hardware. */
#ifndef FOC_H
#define FOC_H

#include <stdbool.h>
#include <stdint.h>

#define TWO_PI   6.28318531f
#define INV_SQRT3 0.57735027f

typedef struct { float sin, cos; } angle_t;
typedef struct { float d, q; } dq_t;
typedef struct { float alpha, beta; } ab_t;
typedef struct { float a, b, c; } abc_t;
typedef struct { float kp, ki, integral; } pi_ctrl_t;

float foc_wrap(float angle);                 /* para -pi a pi */
float foc_clamp(float x, float low, float high);
angle_t foc_sincos(float angle);
ab_t foc_clarke(abc_t i);
dq_t foc_park(ab_t v, angle_t t);
ab_t foc_unpark(dq_t v, angle_t t);
/* Razão cíclica das três fases. Devolve com a maior limitada a duty_max. */
abc_t foc_svpwm(ab_t v, float vbus, float duty_max);
/* PI com parada do integrador quando a saída satura. */
float foc_pi(pi_ctrl_t *pi, float error, float feedforward, float low, float high, float dt);

/* Estimador de ângulo e velocidade (PLL) sobre o ângulo mecânico. */
typedef struct {
    float angle;      /* -pi a pi */
    float speed;      /* rad/s */
    int32_t turns;
} tracker_t;
void tracker_reset(tracker_t *t, float angle);
void tracker_step(tracker_t *t, bool valid, float measured, float bandwidth, float dt);
/* 16384 por volta; dá a volta em 32 bits após 131072 voltas. Compare duas posições
   só com foc_count_diff(), que atravessa essa virada. */
int32_t tracker_counts(const tracker_t *t);
int32_t foc_count_diff(int32_t a, int32_t b);  /* a - b */

#endif
