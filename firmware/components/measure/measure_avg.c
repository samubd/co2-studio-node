/* Media del periodo: accumulo e chiusura a tempo. Logica pura, vedi measure_avg.h. */
#include "measure_avg.h"

void measure_acc_reset(measure_acc_t *a, int64_t now_ms, uint32_t interval_s)
{
    a->co2_sum = a->temp_sum = a->rh_sum = 0.0;
    a->n = 0;
    a->start_ms = now_ms;
    a->interval_ms = (int64_t)interval_s * 1000;
}

bool measure_acc_add(measure_acc_t *a, bool discarded, float co2_ppm, float temperature_c, float humidity_rh)
{
    if (discarded) {
        return false;
    }
    a->co2_sum += (double)co2_ppm;
    a->temp_sum += (double)temperature_c;
    a->rh_sum += (double)humidity_rh;
    a->n++;
    return true;
}

uint32_t measure_acc_samples(const measure_acc_t *a)
{
    return a->n;
}

bool measure_acc_due(const measure_acc_t *a, int64_t now_ms)
{
    return a->interval_ms > 0 && (now_ms - a->start_ms) >= a->interval_ms;
}

measure_avg_t measure_acc_close(measure_acc_t *a, int64_t now_ms)
{
    measure_avg_t r = { .t_ms = now_ms };
    if (a->n > 0) {
        r.valid = true;
        r.co2_ppm = (float)(a->co2_sum / a->n);
        r.temperature_c = (float)(a->temp_sum / a->n);
        r.humidity_rh = (float)(a->rh_sum / a->n);
        r.samples = (a->n > UINT16_MAX) ? UINT16_MAX : (uint16_t)a->n;
    }
    if (measure_acc_due(a, now_ms)) {
        a->start_ms += ((now_ms - a->start_ms) / a->interval_ms) * a->interval_ms;
    } else {
        a->start_ms = now_ms;
    }
    a->co2_sum = a->temp_sum = a->rh_sum = 0.0;
    a->n = 0;
    return r;
}
