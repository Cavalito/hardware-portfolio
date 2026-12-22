/* Montagem de texto sem printf. Nunca escreve além do tamanho do buffer. */
#ifndef TEXT_H
#define TEXT_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    char *buffer;
    size_t size;
    size_t length;
} text_t;

void text_init(text_t *t, char *buffer, size_t size);
void text_char(text_t *t, char c);
void text_str(text_t *t, const char *s);
void text_uint(text_t *t, uint32_t value);
/* value em milésimos, com 0 a 3 casas decimais, arredondado. */
void text_milli(text_t *t, int32_t value, uint32_t decimals);

#endif
