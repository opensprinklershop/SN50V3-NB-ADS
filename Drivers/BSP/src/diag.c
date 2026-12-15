#include "diag.h"
#include "main.h"
#include "usart.h"
#include <stdio.h>
#include <string.h>

DIAG diag = {0};
volatile uint8_t diag_loop_alive = 0;
volatile uint8_t diag_force_sleep_req = 0;

static uint8_t stall_ticks = 0;
static uint8_t was_busy = 0;

static const char *const reset_names[8] =
{ "none", "LPWR", "WWDG", "IWDG", "SW", "POR", "NRST", "BOR" };

void diag_capture_reset_reason(void)
{
	uint32_t csr = RCC->CSR;
	uint8_t r = 0;
	if(csr & (1UL << 31))      r = 1;   /* low-power management reset */
	else if(csr & (1UL << 30)) r = 2;   /* window watchdog */
	else if(csr & (1UL << 29)) r = 3;   /* independent watchdog */
	else if(csr & (1UL << 28)) r = 4;   /* software reset (NVIC_SystemReset) */
	else if(csr & (1UL << 27)) r = 5;   /* POR/PDR */
	else if(csr & (1UL << 26)) r = 6;   /* NRST pin */
	else if(csr & (1UL << 25)) r = 7;   /* brown-out */
	diag.reset_reason = r;
}

uint8_t diag_tick10s(uint8_t busy)
{
	diag.uptime_s += 10;
	if(busy)
	{
		diag.awake_s += 10;
		diag.awake_total_s += 10;
		/* request a forced sleep at the limit and again every further limit period */
		if(diag.awake_s >= DIAG_AWAKE_LIMIT_S && ((diag.awake_s - DIAG_AWAKE_LIMIT_S) % DIAG_AWAKE_LIMIT_S) == 0)
			diag_force_sleep_req = 1;
		if(diag_loop_alive)
			stall_ticks = 0;
		else if(stall_ticks < 255)
			stall_ticks++;
	}
	else
	{
		if(was_busy)
		{
			diag.awake_prev_s = diag.awake_s;
			diag.awake_s = 0;
		}
		stall_ticks = 0;
	}
	was_busy = busy;
	diag_loop_alive = 0;
	return ((uint32_t)stall_ticks * 10 < DIAG_STALL_LIMIT_S);
}

void diag_print(void)
{
	user_main_printf("Awake now/prev/total: %lu/%lu/%lu s", diag.awake_s, diag.awake_prev_s, diag.awake_total_s);
	user_main_printf("Uptime: %lu s, last reset: %s", diag.uptime_s, reset_names[diag.reset_reason & 7]);
	user_main_printf("Errors: %u, modem restarts: %u, forced sleeps: %u", diag.err_cnt, diag.modem_rst_cnt, diag.forced_sleep_cnt);
	user_main_printf("Limits: awake %u s, loop stall %u s", DIAG_AWAKE_LIMIT_S, DIAG_STALL_LIMIT_S);
}

void diag_clear(void)
{
	diag.awake_prev_s = 0;
	diag.awake_total_s = 0;
	diag.err_cnt = 0;
	diag.modem_rst_cnt = 0;
	diag.forced_sleep_cnt = 0;
}

void diag_json(char *buff)
{
	sprintf(buff + strlen(buff),
		"\"awake_s\":%lu,\"awake_prev_s\":%lu,\"awake_total_s\":%lu,\"uptime_s\":%lu,"
		"\"err_cnt\":%u,\"modem_rst_cnt\":%u,\"forced_sleep_cnt\":%u,\"reset_reason\":%u,",
		diag.awake_s, diag.awake_prev_s, diag.awake_total_s, diag.uptime_s,
		diag.err_cnt, diag.modem_rst_cnt, diag.forced_sleep_cnt, diag.reset_reason);
}
