#include "store.h"

#include <stddef.h>
#include <string.h>

#include "modbus.h"
#include "stm32g0xx.h"
#include "system.h"

#define PAGE_SIZE    2048UL
#define FIRST_PAGE   30UL
#define PAGES        2UL
#define MAGIC        0x44415131UL
#define KEY1         0x45670123UL
#define KEY2         0xCDEF89ABUL
#define FLASH_ERRORS (FLASH_SR_PROGERR | FLASH_SR_WRPERR | FLASH_SR_PGAERR | FLASH_SR_SIZERR | \
                      FLASH_SR_PGSERR | FLASH_SR_MISERR | FLASH_SR_FASTERR)

/* As duas páginas se alternam: se a energia cair durante a gravação, a cópia
   anterior continua inteira. */
typedef struct {
    uint32_t magic;
    uint32_t sequence;
    config_t config;
    uint32_t crc;
} record_t;

#define WORDS (sizeof(record_t) / 4U)
_Static_assert((sizeof(record_t) % 8U) == 0U, "a flash grava de 8 em 8 bytes");

static const record_t *page_record(uint32_t index)
{
    return (const record_t *)(FLASH_BASE + (FIRST_PAGE + index) * PAGE_SIZE);
}

static uint32_t record_crc(const record_t *r)
{
    return modbus_crc((const uint8_t *)r, offsetof(record_t, crc));
}

static bool record_valid(const record_t *r)
{
    return (r->magic == MAGIC) && (r->crc == record_crc(r)) && config_valid(&r->config);
}

/* Índice da página mais nova, ou PAGES. */
static uint32_t newest(void)
{
    const bool a = record_valid(page_record(0U));
    const bool b = record_valid(page_record(1U));
    if (a && b) {
        /* A diferença com sinal resiste à volta do contador. */
        return ((int32_t)(page_record(1U)->sequence - page_record(0U)->sequence) > 0) ? 1U : 0U;
    }
    return a ? 0U : (b ? 1U : PAGES);
}

bool store_load(config_t *c)
{
    const uint32_t page = newest();
    *c = (page < PAGES) ? page_record(page)->config : config_default();
    return page < PAGES;
}

/* A página gravada pode ter cópia antiga no cache, que só se limpa desligado. */
static void cache_flush(void)
{
    FLASH->ACR &= ~FLASH_ACR_ICEN;
    FLASH->ACR |= FLASH_ACR_ICRST;
    FLASH->ACR &= ~FLASH_ACR_ICRST;
    FLASH->ACR |= FLASH_ACR_ICEN;
}

static bool flash_idle(void)
{
    return system_wait(&FLASH->SR, FLASH_SR_BSY1 | FLASH_SR_CFGBSY, 0U);
}

bool store_save(const config_t *c)
{
    if (!config_valid(c)) {
        return false;
    }
    const uint32_t current = newest();
    const uint32_t target = (current == 0U) ? 1U : 0U;
    record_t r;
    (void)memset(&r, 0, sizeof r);
    r.magic = MAGIC;
    r.sequence = (current < PAGES) ? page_record(current)->sequence + 1U : 1U;
    r.config = *c;
    r.crc = record_crc(&r);

    if (!flash_idle()) {
        return false;
    }
    FLASH->KEYR = KEY1;
    FLASH->KEYR = KEY2;
    FLASH->SR = FLASH_ERRORS;
    FLASH->CR = FLASH_CR_PER | ((FIRST_PAGE + target) << FLASH_CR_PNB_Pos);
    FLASH->CR |= FLASH_CR_STRT;
    bool ok = flash_idle();

    uint32_t word[WORDS];
    (void)memcpy(word, &r, sizeof r);
    volatile uint32_t *const cell = (volatile uint32_t *)page_record(target);
    FLASH->CR = FLASH_CR_PG;
    for (uint32_t i = 0U; ok && (i < WORDS); i += 2U) {
        cell[i] = word[i];
        __ISB();
        cell[i + 1U] = word[i + 1U];
        ok = flash_idle() && ((FLASH->SR & FLASH_ERRORS) == 0U);
    }
    FLASH->CR = FLASH_CR_LOCK;
    cache_flush();
    return ok && record_valid(page_record(target)) &&
           (memcmp(page_record(target), &r, sizeof r) == 0);
}
