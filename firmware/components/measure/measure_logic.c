/* Logica decisionale pura del task di misura, vedi measure_logic.h. */
#include "measure_logic.h"

bool measure_errs_note(uint32_t *consecutive, bool ok)
{
    if (ok) {
        *consecutive = 0;
        return false;
    }
    (*consecutive)++;
    return *consecutive >= MEASURE_ERRS_FOR_RECOVERY;
}

void measure_errs_reset(uint32_t *consecutive)
{
    *consecutive = 0;
}

uint32_t measure_frc_wait_ms(uint32_t running_ms)
{
    return running_ms >= MEASURE_FRC_MIN_RUN_MS ? 0 : MEASURE_FRC_MIN_RUN_MS - running_ms;
}

bool measure_retry_due(int64_t now_ms, int64_t last_attempt_ms)
{
    return (now_ms - last_attempt_ms) >= (int64_t)MEASURE_FAULT_RETRY_MS;
}

uint32_t measure_poll_wait_ms(int64_t now_ms, int64_t last_poll_ms)
{
    int64_t el = now_ms - last_poll_ms;
    if (el < 0) {
        return MEASURE_POLL_MS;
    }
    return el >= (int64_t)MEASURE_POLL_MS ? 0 : (uint32_t)(MEASURE_POLL_MS - el);
}

bool measure_sim_consume(uint32_t *left)
{
    if (*left == 0) {
        return false;
    }
    (*left)--;
    return true;
}
