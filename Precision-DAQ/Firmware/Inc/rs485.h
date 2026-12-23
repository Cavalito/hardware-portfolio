/* RS-485 na USART1, com DE por hardware e fim de quadro por silêncio. */
#ifndef RS485_H
#define RS485_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define RS485_BUFFER 256U

/* 8 bits de dados, paridade par, 1 bit de parada. */
void rs485_init(uint32_t baud);

/* Quadro completo e sem erro de recepção, ou NULL. Vale até a próxima
   chamada de rs485_send ou rs485_release. */
const uint8_t *rs485_frame(size_t *length);

/* Descarta o quadro e volta a receber. */
void rs485_release(void);

/* Envia e volta a receber no fim. */
void rs485_send(const uint8_t *data, size_t length, uint32_t now_ms);

bool rs485_sending(void);

/* Aborta um envio preso. */
void rs485_poll(uint32_t now_ms);

#endif
