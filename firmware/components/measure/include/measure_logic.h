/* Logica decisionale pura del task di misura: errori consecutivi -> recupero, attesa della FRC, cadenze, errori
 * simulati. Nessuna dipendenza da IDF: compilata anche sul PC. Dettagli: kb/firmware/misura.md */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MEASURE_ERRS_FOR_RECOVERY 3u        /* errori consecutivi che avviano il recupero (REQ-002-10) */
#define MEASURE_FRC_MIN_RUN_MS    180000u   /* misura attiva da almeno 3 min prima della FRC (D5) */
#define MEASURE_FAULT_RETRY_MS    60000u    /* nuovo tentativo in stato fault */
#define MEASURE_POLL_MS           1000u     /* controllo di data_ready */

/* Registra l'esito di un'operazione di lettura: ok azzera il contatore, un errore lo incrementa.
 * Restituisce true quando il contatore raggiunge MEASURE_ERRS_FOR_RECOVERY (il chiamante avvia il recupero e
 * azzera il contatore con measure_errs_reset). */
bool measure_errs_note(uint32_t *consecutive, bool ok);
void measure_errs_reset(uint32_t *consecutive);

/* Millisecondi che mancano ai 3 min di misura attiva (0 se gia' raggiunti). */
uint32_t measure_frc_wait_ms(uint32_t running_ms);

/* true se in stato fault e' ora di un nuovo tentativo (last_attempt_ms = ultimo tentativo). */
bool measure_retry_due(int64_t now_ms, int64_t last_attempt_ms);

/* Millisecondi da attendere prima del prossimo controllo (0..MEASURE_POLL_MS). */
uint32_t measure_poll_wait_ms(int64_t now_ms, int64_t last_poll_ms);

/* Errori simulati (`debug sensor_fail <n>`): consuma uno slot di lettura. Restituisce true se lo slot deve
 * fallire. *left e' il numero di slot ancora da far fallire. */
bool measure_sim_consume(uint32_t *left);

#ifdef __cplusplus
}
#endif
