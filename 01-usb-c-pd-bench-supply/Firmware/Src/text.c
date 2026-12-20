#include "text.h"

void text_init(text_t *t, char *buffer, size_t size)
{
    t->buffer = buffer;
    t->size = size;
    t->length = 0;
    buffer[0] = '\0';
}

void text_char(text_t *t, char c)
{
    if (t->length + 1U < t->size) {
        t->buffer[t->length++] = c;
        t->buffer[t->length] = '\0';
    }
}

void text_str(text_t *t, const char *s)
{
    while (*s != '\0') {
        text_char(t, *s++);
    }
}

void text_uint(text_t *t, uint32_t value)
{
    char digits[10];
    uint32_t count = 0;

    do {
        digits[count++] = (char)('0' + value % 10U);
        value /= 10U;
    } while (value != 0U);
    while (count > 0U) {
        text_char(t, digits[--count]);
    }
}

void text_milli(text_t *t, int32_t value, uint32_t decimals)
{
    uint32_t magnitude = value < 0 ? 0U - (uint32_t)value : (uint32_t)value;
    uint32_t unit = 1000U;
    uint32_t step = 1U;
    uint32_t fraction;

    if (decimals > 3U) {
        decimals = 3U;
    }
    for (uint32_t i = decimals; i < 3U; i++) {
        step *= 10U;
    }
    magnitude = ((magnitude + step / 2U) / step) * step;
    if (value < 0 && magnitude != 0U) {
        text_char(t, '-');
    }
    text_uint(t, magnitude / 1000U);
    if (decimals == 0U) {
        return;
    }
    text_char(t, '.');
    fraction = magnitude % 1000U;
    for (uint32_t i = 0; i < decimals; i++) {
        unit /= 10U;
        text_char(t, (char)('0' + (fraction / unit) % 10U));
    }
}
