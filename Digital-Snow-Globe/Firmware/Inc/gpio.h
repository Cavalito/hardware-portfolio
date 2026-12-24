/* Acesso curto aos registradores de GPIO. */
#ifndef GPIO_H
#define GPIO_H

#include "stm32g0xx.h"

enum { GPIO_INPUT = 0, GPIO_OUTPUT = 1, GPIO_ALTERNATE = 2, GPIO_ANALOG = 3 };
enum { GPIO_NO_PULL = 0, GPIO_PULL_UP = 1 };

static inline void gpio_mode(GPIO_TypeDef *port, uint32_t pin, uint32_t mode)
{
    port->MODER = (port->MODER & ~(3UL << (2U * pin))) | (mode << (2U * pin));
}

static inline void gpio_pull(GPIO_TypeDef *port, uint32_t pin, uint32_t pull)
{
    port->PUPDR = (port->PUPDR & ~(3UL << (2U * pin))) | (pull << (2U * pin));
}

static inline void gpio_alternate(GPIO_TypeDef *port, uint32_t pin, uint32_t af)
{
    const uint32_t shift = 4U * (pin & 7U);
    port->AFR[pin >> 3] = (port->AFR[pin >> 3] & ~(0xFUL << shift)) | (af << shift);
    gpio_mode(port, pin, GPIO_ALTERNATE);
}

static inline void gpio_write(GPIO_TypeDef *port, uint32_t pin, uint32_t on)
{
    port->BSRR = on ? (1UL << pin) : (1UL << (pin + 16U));
}

static inline uint32_t gpio_read(const GPIO_TypeDef *port, uint32_t pin)
{
    return (port->IDR >> pin) & 1U;
}

#endif
