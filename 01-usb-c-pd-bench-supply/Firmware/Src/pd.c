#include "pd.h"
#include "board.h"

/* O datasheet não dá um tempo mínimo; 20 ms é folga de projeto. */
#define CFG_SETTLE_MS 20U

static bool pending;
static uint32_t requested_ms;

void pd_request(supply_level_t level, uint32_t now_ms)
{
    static const struct {
        bool cfg2, cfg3;
    } config[LEVEL_COUNT] = {
        [LEVEL_5V] = { false, false },
        [LEVEL_9V] = { false, false },
        [LEVEL_12V] = { false, true },
        [LEVEL_15V] = { true, true },
        [LEVEL_20V] = { true, false },
    };

    GPIOB->BSRR = PIN_HIGH(PIN_PD_CFG1);
    GPIOB->BSRR = (config[level].cfg2 ? PIN_HIGH(PIN_PD_CFG2) : PIN_LOW(PIN_PD_CFG2)) |
                  (config[level].cfg3 ? PIN_HIGH(PIN_PD_CFG3) : PIN_LOW(PIN_PD_CFG3));
    pending = (level != LEVEL_5V);
    requested_ms = now_ms;
}

void pd_task(uint32_t now_ms)
{
    if (pending && now_ms - requested_ms >= CFG_SETTLE_MS) {
        pending = false;
        GPIOB->BSRR = PIN_LOW(PIN_PD_CFG1);
    }
}

bool pd_power_good(void)
{
    return (GPIOA->IDR & (1UL << PIN_PD_PG_N)) == 0U;
}
