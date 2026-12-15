/*
 * diag.h - runtime diagnostics and sleep guard for the SN50V3-NB firmware
 *
 * Tracks how long the node stays awake per uplink cycle, counts errors,
 * modem restarts and forced sleeps, remembers the MCU reset reason and
 * exposes everything via AT+DIAG and as extra fields in the MQTT JSON
 * payload. Also provides the two guards:
 *   - forced modem sleep when a cycle stays awake longer than
 *     DIAG_AWAKE_LIMIT_S (the modem otherwise keeps drawing 50-60 mA until
 *     the next TDC, see README "Diagnose & Schlaf-Absicherung")
 *   - the IWDG is only refreshed while the main loop is making progress
 *     (or the node is idle/sleeping); a main loop stuck for
 *     DIAG_STALL_LIMIT_S triggers a watchdog reset.
 */
#ifndef __DIAG_H__
#define __DIAG_H__

#include <stdint.h>

#ifndef DIAG_AWAKE_LIMIT_S
#define DIAG_AWAKE_LIMIT_S   900   /* seconds awake in one cycle before the modem is forced to sleep */
#endif
#ifndef DIAG_STALL_LIMIT_S
#define DIAG_STALL_LIMIT_S   180   /* seconds without main loop progress (while busy) before the IWDG is no longer fed */
#endif

typedef struct
{
	uint32_t awake_s;          /* seconds awake in the current (or just finished) cycle */
	uint32_t awake_prev_s;     /* seconds awake in the previous completed cycle */
	uint32_t awake_total_s;    /* seconds awake since boot */
	uint32_t uptime_s;         /* seconds since boot (10 s resolution) */
	uint16_t err_cnt;          /* NB task errors since boot */
	uint16_t modem_rst_cnt;    /* software modem restarts (AT+QRST) since boot */
	uint16_t forced_sleep_cnt; /* forced sleeps by the awake guard since boot */
	uint8_t  reset_reason;     /* 0 none, 1 LPWR, 2 WWDG, 3 IWDG, 4 SW, 5 POR, 6 NRST, 7 BOR */
} DIAG;

extern DIAG diag;
extern volatile uint8_t diag_loop_alive;       /* set by the main loop on every iteration */
extern volatile uint8_t diag_force_sleep_req;  /* set by diag_tick10s, served by the main loop */

void    diag_capture_reset_reason(void);
/* Call every 10 s (RTC alarm B). busy = NB task running or uplink pending.
 * Returns 1 if the IWDG may be refreshed, 0 if the main loop is stalled. */
uint8_t diag_tick10s(uint8_t busy);
void    diag_print(void);
void    diag_clear(void);
void    diag_json(char *buff);   /* appends "key":value pairs, each followed by ',' */

#endif
