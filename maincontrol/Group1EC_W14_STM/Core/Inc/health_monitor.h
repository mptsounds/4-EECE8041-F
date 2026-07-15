/*
 * health_monitor.h
 *
 *  Created on: Apr 19, 2026
 *      Author: Capstone Group 1
 */

#ifndef INC_HEALTH_MONITOR_H_
#define INC_HEALTH_MONITOR_H_


#include "main.h"			// for core HAL functions


/* Defines that dictate global system behavior: */
// Init warm up (assuming the devices weren't plugged in before):
#define MOTION_WARMUP_MS 5000	// 12V power supply boot time (low-cost, generic -> long boot time). Use something else in the future.
#define ESP_WARMUP_MS 5000 		// Time allowed to: mount the LittleFS file system, configure radio antenna, start the DHCP server, broadcast the Access Point SSID, and boot the web server (usu. 4 to 8 seconds)
/* RFID reader warmup not needed because it currently shares the same power supply source with the STM.
 * We can check the SPI register directly. */

// Timeouts:
#define MOTION_TIMEOUT_MS	3000	// Max allowable silence from sensor
#define ESP_PONG_TIMEOUT_MS	12000	// Max allowable silence after STM's ping.
/* NOTES:
 * RFID reader timeout not needed because it already does periodic pings to wake up the antenna. We check a register to know if it's active.
 * ESP timeout bottleneck is RPi's HTTP GET response time, which is inherently blocking.
 * 	- A param was set to force the ESP to timeout faster in the .ino file, but this is still not ideal behavior.
 * 	- When the Pi was set up to return a non-blocking response, it still takes min ~1-2 seconds.
 * 	In future implementations, whichever MCU that processes camera data should reserve a separate thread just to respond to the HTTP requests. */

// Periodic check timing:
#define ESP_PING_INTERVAL_S	5		// Seconds between each system health check (shouldn't be lower than highest warmup and timeout times)


/* Globally used variables: */
extern volatile uint8_t runHealthCheckFlag; // take from main.c


/* Function prototypes */
int8_t checkMotionHealth(uint32_t currentTick);
int8_t checkEspHealth(uint32_t currentTick);
int8_t processHealthChecks(void);

#endif /* INC_HEALTH_MONITOR_H_ */
