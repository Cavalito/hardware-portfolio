#include "cc_filter.h"

#include "convert.h"

void cc_filter_init(cc_filter_t *f, uint32_t now_ms)
{
    f->limit_ma = convert_cc_limit_ma(0U);
    f->candidate_ma = f->limit_ma;
    f->since_ms = now_ms;
}

uint32_t cc_filter_update(cc_filter_t *f, uint32_t cc_mv, uint32_t now_ms)
{
    uint32_t limit = convert_cc_limit_ma(cc_mv);

    if (limit != f->candidate_ma) {
        f->candidate_ma = limit;
        f->since_ms = now_ms;
    } else if (now_ms - f->since_ms >= CC_STABLE_MS) {
        f->limit_ma = limit;
    }
    return f->limit_ma;
}
