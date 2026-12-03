#include "backoff.h"

uint32_t backoff_delay_s(uint32_t failures)
{
    static const uint32_t steps[] = { 5, 10, 30 };
    if (failures == 0) {
        return 0;
    }
    if (failures <= sizeof(steps) / sizeof(steps[0])) {
        return steps[failures - 1];
    }
    return BACKOFF_MAX_S;
}
