/* OLED 128x64. O desenho fica na RAM e vai ao display uma página por vez. */
#ifndef SSD1306_H
#define SSD1306_H

#include <stdbool.h>
#include <stdint.h>

#define SSD1306_WIDTH 128U
#define SSD1306_PAGES 8U

bool ssd1306_init(void);
void ssd1306_clear(void);
/* scale 1: 6x8 pontos por letra; scale 2: 12x16. */
void ssd1306_text(uint32_t x, uint32_t page, uint32_t scale, const char *s);
bool ssd1306_send_page(uint32_t page);

#endif
