/* Media del periodo di telemetria: accumulo delle letture valide e chiusura a tempo (il tempo e' un parametro).
 * Logica pura (nessuna dipendenza da IDF): compilata anche sul PC. Dettagli: kb/firmware/misura.md */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool valid;
    float co2_ppm, temperature_c, humidity_rh;
    uint16_t samples;
    int64_t t_ms;
} measure_avg_t;

typedef struct {
    double co2_sum, temp_sum, rh_sum;
    uint32_t n;
    int64_t start_ms;
    int64_t interval_ms;
} measure_acc_t;

/* Azzera il periodo: inizia ora (now_ms) e dura interval_s secondi. */
void measure_acc_reset(measure_acc_t *a, int64_t now_ms, uint32_t interval_s);

/* Accumula una lettura. Le letture scartate (discarded) non entrano. Restituisce true se e' stata accumulata. */
bool measure_acc_add(measure_acc_t *a, bool discarded, float co2_ppm, float temperature_c, float humidity_rh);

/* Letture accumulate nel periodo in corso. */
uint32_t measure_acc_samples(const measure_acc_t *a);

/* true se dall'inizio del periodo sono passati almeno interval_s. */
bool measure_acc_due(const measure_acc_t *a, int64_t now_ms);

/* Chiude il periodo: restituisce la media (valid=false se nessun campione, t_ms = now_ms) e apre il successivo.
 * Se il periodo era scaduto, il successivo inizia allineato (start += n * interval): un salto di tempo grande
 * produce una sola chiusura. Se non era scaduto (chiusura forzata) il successivo inizia a now_ms. */
measure_avg_t measure_acc_close(measure_acc_t *a, int64_t now_ms);

#ifdef __cplusplus
}
#endif
