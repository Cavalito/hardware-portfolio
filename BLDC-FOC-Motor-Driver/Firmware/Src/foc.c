#include "foc.h"

#define PI_F 3.14159265f

float foc_clamp(float x, float low, float high)
{
    return (x < low) ? low : ((x > high) ? high : x);
}

float foc_wrap(float angle)
{
    if (angle > PI_F) {
        angle -= TWO_PI;
    } else if (angle < -PI_F) {
        angle += TWO_PI;
    }
    return angle;
}

/* Seno por polinômio em -pi/2 a pi/2; erro menor que 1e-5. */
static float sine(float x)
{
    if (x > 0.5f * PI_F) {
        x = PI_F - x;
    } else if (x < -0.5f * PI_F) {
        x = -PI_F - x;
    }
    const float x2 = x * x;
    return x * (0.99999661f + x2 * (-0.16664824f + x2 * (0.00830629f + x2 * -0.00018363f)));
}

angle_t foc_sincos(float angle)
{
    /* O ângulo elétrico pode ter várias voltas. */
    const float turns = angle * (1.0f / TWO_PI);
    const int32_t whole = (int32_t)(turns + ((turns >= 0.0f) ? 0.5f : -0.5f));
    angle -= (float)whole * TWO_PI;
    return (angle_t){.sin = sine(foc_wrap(angle)), .cos = sine(foc_wrap(angle + 0.5f * PI_F))};
}

ab_t foc_clarke(abc_t i)
{
    return (ab_t){.alpha = (2.0f * i.a - i.b - i.c) * (1.0f / 3.0f),
                  .beta = (i.b - i.c) * INV_SQRT3};
}

dq_t foc_park(ab_t v, angle_t t)
{
    return (dq_t){.d = v.alpha * t.cos + v.beta * t.sin, .q = v.beta * t.cos - v.alpha * t.sin};
}

ab_t foc_unpark(dq_t v, angle_t t)
{
    return (ab_t){.alpha = v.d * t.cos - v.q * t.sin, .beta = v.d * t.sin + v.q * t.cos};
}

abc_t foc_svpwm(ab_t v, float vbus, float duty_max)
{
    const float scale = 1.0f / vbus;
    const float half = -0.5f * v.alpha;
    const float side = 0.8660254f * v.beta;
    abc_t d = {.a = v.alpha * scale, .b = (half + side) * scale, .c = (half - side) * scale};
    const float high = (d.a > d.b) ? ((d.a > d.c) ? d.a : d.c) : ((d.b > d.c) ? d.b : d.c);
    const float low = (d.a < d.b) ? ((d.a < d.c) ? d.a : d.c) : ((d.b < d.c) ? d.b : d.c);

    /* Centraliza as três ondas; perto do limite desloca tudo para baixo e
       preserva o tempo do MOSFET inferior, usado para medir a corrente. */
    float shift = 0.5f - 0.5f * (high + low);
    if ((high + shift) > duty_max) {
        shift = duty_max - high;
    }
    d.a = foc_clamp(d.a + shift, 0.0f, duty_max);
    d.b = foc_clamp(d.b + shift, 0.0f, duty_max);
    d.c = foc_clamp(d.c + shift, 0.0f, duty_max);
    return d;
}

float foc_pi(pi_ctrl_t *pi, float error, float feedforward, float low, float high, float dt)
{
    const float raw = pi->kp * error + pi->integral + feedforward;
    const float out = foc_clamp(raw, low, high);
    if ((raw == out) || ((error > 0.0f) != (raw > 0.0f))) {
        pi->integral = foc_clamp(pi->integral + pi->ki * error * dt, low, high);
    }
    return out;
}

void tracker_reset(tracker_t *t, float angle)
{
    t->angle = angle;
    t->speed = 0.0f;
    t->turns = 0;
}

void tracker_step(tracker_t *t, bool valid, float measured, float bandwidth, float dt)
{
    /* Sem leitura válida, segue na última velocidade. */
    const float error = valid ? foc_wrap(measured - t->angle) : 0.0f;
    t->speed += bandwidth * bandwidth * error * dt;
    t->angle += (t->speed + 2.0f * bandwidth * error) * dt;
    if (t->angle > PI_F) {
        t->angle -= TWO_PI;
        t->turns++;
    } else if (t->angle < -PI_F) {
        t->angle += TWO_PI;
        t->turns--;
    }
}

int32_t tracker_counts(const tracker_t *t)
{
    const int32_t part = (int32_t)(t->angle * (16384.0f / TWO_PI));
    return (int32_t)((uint32_t)t->turns * 16384U + (uint32_t)part);
}

int32_t foc_count_diff(int32_t a, int32_t b)
{
    return (int32_t)((uint32_t)a - (uint32_t)b);
}
