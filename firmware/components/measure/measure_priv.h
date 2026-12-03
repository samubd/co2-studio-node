/* Interfaccia interna fra measure.c e measure_cli.c: snapshot dello stato e ganci di debug. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "sdkconfig.h"
#include "measure.h"
#include "scd41.h"

typedef struct {
    measure_sensor_state_t state;
    bool low_power;                 /* modalita' configurata */
    bool has_reading;
    uint16_t co2_ppm;
    float temperature_c, humidity_rh;
    int64_t reading_t_ms;
    int64_t run_start_ms;           /* inizio della misura corrente (ultimo start) */
    scd41_stats_t stats;            /* cumulative dal boot */
    uint32_t recoveries, consecutive_errors;
    uint32_t interval_s, period_samples;
} measure_snapshot_t;

void measure_get_snapshot(measure_snapshot_t *out);
int64_t measure_now_ms(void);

#ifdef CONFIG_NODE_DEBUG_CMDS
void measure_debug_sensor_fail(uint32_t n);
void measure_debug_wdt_stall(void);
#endif
