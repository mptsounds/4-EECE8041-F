/*
 * health_monitor.c
 *
 *  Created on: Apr 19, 2026
 *      Author: Capstone Group 1
 */

/* Includes: */
#include "health_monitor.h"
#include "system_states.h"
#include "motion_module.h"
#include "rfid_module.h"
#include "esp_module.h"

#include <stdio.h>


/* Defines only used in this module: */
// none


/* Private Defines (only used within this module): */
// Last active ticks:
extern volatile uint32_t lastMotionRxTick; // from motion module
extern volatile uint32_t lastEspPongTick; // from ESP module

// State tracking & flags:
/* NOTE: module initialization: 0 = from "cold start" (power not supplied), 1 = from quick restart */
volatile uint8_t runHealthCheckFlag = 0; // Set by timer ISR, cleared by Main
uint8_t motionInitialized = 0; // removed 'static' from below vars for unit testing
uint8_t espInitialized = 0;
uint8_t espPingTimer = 0;


/* Functions: */
/*
 * FUNCTION : checkMotionHealth
 * DESCRIPTION : Evaluates if the motion sensor is actively sending data.
 * PARAMETERS : uint32_t currentTick
 * RETURNS : int8_t (0 for OK, -1 for FAULT)
 */
int8_t checkMotionHealth (uint32_t currentTick) {
	// 1. Check if the sensor module has finished its initial boot:
    if (motionInitialized == 0) {
    	// 1A. If we received any data, initialization is complete:
        if (lastMotionRxTick > 0) {
            motionInitialized = 1;
            return 0; // healthy status
        } else if (currentTick > MOTION_WARMUP_MS) return -1; // 1B. Exceeding the warmup allowance, flag a fault

        return 0; // 1C. If we are still within the warmup grace period, allow it
    }

    // 2. Normal operational phase (system is warm):
    // 2A. If the silence exceeds the timeout threshold, flag it
    if ((currentTick - lastMotionRxTick) > MOTION_TIMEOUT_MS) {
    	return -1;
    } else return 0; // 2B. Else, we received data recently

    // 3. Fail-safe default return to catch unexpected edge cases:
    return -1;
} // end of func

/*
 * FUNCTION : checkEspHealth
 * DESCRIPTION : Manages the PING/PONG periodic check with the ESP8266.
 * PARAMETERS : uint32_t currentTick
 * RETURNS : int8_t (0 for OK, -1 for FAULT)
 */
int8_t checkEspHealth (uint32_t currentTick) {
    espPingTimer++;

    // 1. Ping the ESP every 1s during initial boot, then slow down to interval timing:
    if (espInitialized == 0 || espPingTimer >= ESP_PING_INTERVAL_S) {
            espPingTimer = 0;
            pingEspHealth();
        }

    // 2. Check if the ESP has finished initializing:
    if (espInitialized == 0) {
    	// 2A. If UART response caught, init complete:
        if (lastEspPongTick > 0) {
            espInitialized = 1;
            return 0;
        } else if (currentTick > ESP_WARMUP_MS) { // 2B. Warmup period expires without a response
        	return -1;
        } else return 0; // 2C. otherwise, we're still within the warmup grace period, allow it
    }

    // 3. Normal operation phase:
    // 3A. If silence exceeds the timeout threshold, module is dead:
    if ((currentTick - lastEspPongTick) > ESP_PONG_TIMEOUT_MS) {
    	return -1;
    } else return 0; // 3A. Response received on time

    // 3. Fail-safe default return to catch unexpected edge cases:
    return -1;
} // end of func

/*
 * FUNCTION : HAL_TIM_PeriodElapsedCallback
 * DESCRIPTION : the ISR STRICTLY sets a flag, then exit. No blocking operations allowed.
 * PARAMETERS : TIM_HandleTypeDef *htim
 * RETURNS : void
 */
void HAL_TIM_PeriodElapsedCallback (TIM_HandleTypeDef *htim) {
    if (htim->Instance == TIM3) {
        runHealthCheckFlag = 1;
    }
	return;
} // end of func

/*
 * FUNCTION : processHealthChecks
 * DESCRIPTION : Poll this func in a loop. Executes health logic if flag is set.
 * 	During system init, automatically transitions to ARMED when boot completes.
 * PARAMETERS : void
 * RETURNS : int8_t (0 for OK, -1 for FAULT)
 */
int8_t processHealthChecks (void) {
	// 1. Exit immediately if the timer flag hasn't been set:
    if (runHealthCheckFlag == 0) return 0;

    runHealthCheckFlag = 0; // Acknowledge and clear flag

    // Halt all monitoring if system has already catastrophically failed:
    if (getCurrentState() == SYS_STATE_ERROR) {
    	pingEspError(); // tell the ESP (will only work if it's still alive)
    	return -1;
    }

    uint32_t currentTick = HAL_GetTick(); // timestamp b4 running the check

    // Check motion sensor integrity:
    if (checkMotionHealth(currentTick) == -1) {
        printf("\r\n[FAULT] Motion sensor disconnected!\r\n");
    	pingEspError(); // tell the ESP (will only work if it's still alive)
        setCurrentState(SYS_STATE_ERROR);
    }

    // Check RFID reader integrity:
    if (checkRfidHealth() == -1) {
        printf("\r\n[FAULT] RFID reader disconnected!\r\n");
    	pingEspError(); // tell the ESP (will only work if it's still alive)
        setCurrentState(SYS_STATE_ERROR);
    }

    // Check ESP module integrity:
    if (checkEspHealth(currentTick) == -1) {
        printf("\r\n[FAULT] ESP8266 Wi-Fi Module disconnected!\r\n");
        setCurrentState(SYS_STATE_ERROR);
    }

    // AUTO-ARM LOGIC: Check if system is waiting to boot:
    if (getCurrentState() == SYS_STATE_RESTARTED) {
		// If all dependent subsystems successfully completed warmup:
		if (motionInitialized == 1 && espInitialized == 1) {
			printf("\r\nInit sequence finished. All subsystems ready...\r\n");
			pingEspOk();
			setCurrentState(SYS_STATE_ARMED);
			printf("System is ARMED. Tap authorized card to disable motion sensor.\r\n===\r\n");
		}
	}

    return 0; // by the time we've reached here, nothing should be wrong.
} // end of func

