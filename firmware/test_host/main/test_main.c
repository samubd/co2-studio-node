/* Esecuzione dei test Unity sul PC (target linux): app_main esegue tutti i test ed esce con 0 se passano. */
#include <stdio.h>
#include <stdlib.h>

#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

void run_cli_tests(void);
void run_board_tests(void);
void run_i2c_tests(void);
void run_scd41_tests(void);
void run_scd41_cli_tests(void);
void run_config_schema_tests(void);
void run_evlog_tests(void);
void run_measure_tests(void);
void run_netmgr_ui_tests(void);
void run_mqttnode_tests(void);

void app_main(void)
{
    UNITY_BEGIN();
    run_cli_tests();
    run_board_tests();
    run_i2c_tests();
    run_scd41_tests();
    run_scd41_cli_tests();
    run_config_schema_tests();
    run_evlog_tests();
    run_measure_tests();
    run_netmgr_ui_tests();
    run_mqttnode_tests();
    int failures = UNITY_END();
    fflush(stdout);
    exit(failures == 0 ? 0 : 1);
}
