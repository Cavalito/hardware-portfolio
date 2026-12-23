#include "settings.h"

#include <string.h>

#include "registers.h"
#include "system.h"

#define PAGE          63UL
#define PAGE_ADDRESS  (0x08000000UL + PAGE * 2048UL)
#define MAGIC         0x464F4331UL
#define KEY1          0x45670123UL
#define KEY2          0xCDEF89ABUL
#define WORDS         4U

/* magic, nó | direção << 8 | validade << 16, ângulo zero, soma */
static uint32_t checksum(const uint32_t *w)
{
    return ~(w[0] + (w[1] ^ 0x5A5A5A5AUL) + w[2]);
}

settings_t settings_load(void)
{
    uint32_t w[WORDS];
    settings_t s = {.node = 1U, .calibration = {.direction = 1}};

    memcpy(w, (const void *)PAGE_ADDRESS, sizeof w);
    if ((w[0] != MAGIC) || (w[3] != checksum(w))) {
        return s;
    }
    const uint8_t node = (uint8_t)w[1];
    if ((node >= 1U) && (node <= 63U)) {
        s.node = node;
    }
    s.calibration.direction = ((w[1] >> 8) & 1U) ? -1 : 1;
    s.calibration.valid = ((w[1] >> 16) & 1U) != 0U;
    memcpy(&s.calibration.offset, &w[2], sizeof(float));
    return s;
}

/* Apagar não atualiza o cache, e ele só pode ser limpo desligado. */
static void data_cache_flush(void)
{
    FLASH->ACR &= ~FLASH_ACR_DCEN;
    FLASH->ACR |= FLASH_ACR_DCRST;
    FLASH->ACR &= ~FLASH_ACR_DCRST;
    FLASH->ACR |= FLASH_ACR_DCEN;
}

bool settings_save(const settings_t *s)
{
    uint32_t w[WORDS];
    w[0] = MAGIC;
    w[1] = (uint32_t)s->node | ((s->calibration.direction < 0) ? (1UL << 8) : 0UL) |
           (s->calibration.valid ? (1UL << 16) : 0UL);
    memcpy(&w[2], &s->calibration.offset, sizeof(float));
    w[3] = checksum(w);

    if (!system_wait_bits(&FLASH->SR, FLASH_SR_BSY, 0U)) {
        return false;
    }
    FLASH->KEYR = KEY1;
    FLASH->KEYR = KEY2;
    FLASH->SR = FLASH_SR_ERRORS;
    FLASH->CR = FLASH_CR_PER | (PAGE << FLASH_CR_PNB_Pos);
    FLASH->CR |= FLASH_CR_STRT;
    bool ok = system_wait_bits(&FLASH->SR, FLASH_SR_BSY, 0U);
    data_cache_flush();
    FLASH->CR = FLASH_CR_PG;
    for (uint32_t i = 0U; ok && (i < WORDS); i += 2U) {
        volatile uint32_t *cell = (volatile uint32_t *)(PAGE_ADDRESS + 4UL * i);
        cell[0] = w[i];
        cell[1] = w[i + 1U];
        ok = system_wait_bits(&FLASH->SR, FLASH_SR_BSY, 0U);
    }
    FLASH->CR = FLASH_CR_LOCK;
    return ok && (memcmp((const void *)PAGE_ADDRESS, w, sizeof w) == 0);
}
