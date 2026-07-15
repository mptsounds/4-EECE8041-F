/*
 * motion_module.c
 *
 *  Created on: Feb 26, 2026
 * 	Author: Capstone Group 1
 */

/* Includes: */
#include <stdio.h>
#include <string.h>

#include "motion_module.h"
#include "usart.h" // To access huart1
#include "main.h"  // To access named pins in .ioc file where required
#include "esp_module.h" // To use commands in ESP module
#include "system_states.h"


/* Private Defines (only used within this module): */
// UART-related:
#define MSG_SIZE_CHAR 50 // how long a tx or rx msg buffer should be (arbitrary value for now)

// Circular buffer:
#define MOTION_BUFFER_SIZE 10
#define MOTION_ALERT_DELTA 20 // reduce this value to increase detection sensitivity

// Distance or range-related:
#define MAX_RANGE_CM 600 // according to datasheet: 6m for ceiling mount, 10m for wall-mount. Adjust according to room size


/* Local Variables: */
// Buffer-related:
// I removed 'static' from the vars for unit testing
uint8_t rxByte; // contains 1 byte (send from sensor to the STM board)
char rxBuffer[MSG_SIZE_CHAR];
volatile uint8_t rxIndex = 0;
volatile uint8_t msgReady = 0;

// Circular Buffer Variables:
uint16_t motionBuffer[MOTION_BUFFER_SIZE] = {0}; // I removed 'static' from the vars for unit testing
uint8_t bufferHead = 0;
uint8_t bufferIsFull = 0;

uint16_t lastDistance = 0; // needed to define it here instead of inside runMotionTask() for unit testing to work
uint16_t parsedDistance = 65535; // same as above

// System health check:
volatile uint32_t lastMotionRxTick = 0;


/* Functions: */
/*
 * FUNCTION : initMotionInterrupt
 * DESCRIPTION : Starts the initial non-blocking UART interrupt for the motion sensor.
 * PARAMETERS : void
 * RETURNS : void
 */
void initMotionInterrupt (void) {
    // Ask HAL to listen for exactly 1 byte on USART1 and trigger an interrupt when it arrives:
    HAL_UART_Receive_IT(&huart1, &rxByte, 1);
    return;
} // end of func

/*
 * FUNCTION : motionUartRxHandler
 * DESCRIPTION : Hardware interrupt callback specifically for the motion sensor (USART1).
 * Accumulates bytes into a string until a newline is found, then toggles LED.
 * PARAMETERS :
 * UART_HandleTypeDef *huart : Pointer to the UART instance that triggered the interrupt.
 * RETURNS : void
 */
void motionUartRxHandler (UART_HandleTypeDef *huart) {
    // 1. Double-check this is actually USART1:
    if (huart->Instance == USART1) {
    	// Record last response time (for system health check):
    	lastMotionRxTick = HAL_GetTick();

        // 2. Check if the byte is a newline (meaning the sensor finished its sentence):
        if (rxByte == '\n') {
            rxBuffer[rxIndex] = '\0'; // Null-terminate the string safely
            rxIndex = 0;              // Reset the array index for the next sentence
            msgReady = 1;             // Flag that a full message is ready for Stage 2

        }
        // 3. Ignore carriage returns, and prevent buffer overflow:
        else if (rxByte != '\r' && rxIndex < (MSG_SIZE_CHAR - 1) ) {
            rxBuffer[rxIndex] = rxByte; // Store the byte
            rxIndex++;                  // Move to the next slot in the array
        }

        // 4. Re-arm the interrupt to listen for the next byte!
        // If we forget this, USART1 will go permanently deaf after the first byte.
        HAL_UART_Receive_IT(&huart1, &rxByte, 1);
    }
    return;
} // end of func

/*
 * FUNCTION : calculateMotionDelta
 * DESCRIPTION : Finds the max and min values in the circular buffer and returns the difference.
 * PARAMETERS : void
 * RETURNS : uint16_t : The calculated delta
 */
uint16_t calculateMotionDelta (void) { // had to remove 'static' from here to make unit testing work
    uint16_t maxDist = 0;
    uint16_t minDist = 65535;

    // Prevent delta calculation until the buffer is 100% full:
    if (bufferIsFull == 0) {
            return 0;
        }

    for (uint8_t i = 0; i < MOTION_BUFFER_SIZE; i++) {
        if (motionBuffer[i] > maxDist) maxDist = motionBuffer[i];
        if (motionBuffer[i] < minDist) minDist = motionBuffer[i];
    }
    return (maxDist - minDist);
} // end of func

/*
 * FUNCTION : runMotionTask
 * DESCRIPTION : Polled in the main loop.
 * 	- Checks if a full UART message arrived.
 * 	- Parses UART string, filters noise, checks FSM.
 * 	- Filters out noise/duplicates.
 * 	- Transitions to the correct FSM.
 * PARAMETERS : void
 * RETURNS : int8_t : 0 on success, -1 on fatal hardware error
 */
int8_t runMotionTask (void) {
    // 1. Do nothing if the interrupt hasn't finished a full sentence:
    if (msgReady == 0) {
        return 0;
    }
    msgReady = 0; // If we reach this point, flag's been consumed/used. Reset the flag for the next interrupt regardless of system state (FSM)

    // 2. If the system is NOT armed, completely ignore the motion data:
    if (getCurrentState() != SYS_STATE_ARMED) {
        return 0;
    }

    // 3. Sensor's active. Parse the motion value from it:
    if (sscanf(rxBuffer, "Range%*[: ]%hu", &parsedDistance) != 1) { /* NOTE: because we're dealing with uint16_t, we're using '%hu' instead of %d.
    															The h stands for "half" (a 16-bit short integer) and the u stands for "unsigned".
																sscanf requires '%u', printf is ok with '%d'. Using 'u' for all for consistency. */
        return 0;
    }

    // 4. Filter out duplicate readings and extreme error spikes
    if ((parsedDistance == lastDistance) || (parsedDistance == 0) || (parsedDistance >= MAX_RANGE_CM)) {
        return 0;
    }

    // --- 5. INVALID SCENARIOS & DATA FILTERED OUT. PROCESS DATA FROM ACTIVE MOTION SENSOR ---

    lastDistance = parsedDistance; // Save the valid data as the new baseline
    printf("Dist: %u cm\r\n", parsedDistance);

    // 5A. Push the clean data into the circular buffer:
    motionBuffer[bufferHead] = parsedDistance;
    bufferHead++;

    // 5B. Wrap the head around if it hits the end:
    if (bufferHead >= MOTION_BUFFER_SIZE) {
        bufferHead = 0;
        bufferIsFull = 1;
    }

    // 5C. Exit func if we don't have enough data to analyze yet:
    if (bufferIsFull == 0) {
        return 0;
    }

    // 5D. Calculate the Delta (max - min):
    uint16_t delta = calculateMotionDelta();

    if (delta > MOTION_ALERT_DELTA) {
		handleMotionAlert(delta); // PASS TO FSM: Let system_states.c decide what to do with this event
    }

	// COOLDOWN RESET: Clear the buffer state so we don't spam alerts.
	// The system must collect max no. of fresh samples before alerting again.
	bufferIsFull = 0;
	bufferHead = 0;

	return 0;
} // end of func
