/*
 * esp_module.c
 *
 * Created on: Feb 26, 2026
 * Author: Capstone Group 1
 */

/* Includes: */
#include <stdio.h>
#include <string.h>

#include "esp_module.h"
#include "usart.h" // For huart6
#include "main.h"


/* Private Defines (only used within this module): */
#define ESP_RX_BUFFER_SIZE 160 // size of the message the ESP can receive. Max 255 (or based on data type of espRxIndex)
#define LED_TOGGLE_MS 500
#define ESP_CMD_TIMEOUT_MS 2000 // check if the ESP has timed out instead of sending 'ACK'

// UART State Variables:
uint8_t espRxByte; // removed 'static' from these for unit testing
char espRxBuffer[ESP_RX_BUFFER_SIZE];
volatile uint8_t espRxIndex = 0;
volatile uint8_t espMsgReady = 0;

// Command Timeout Variables:
uint32_t lastCommandTick = 0; // removed 'static' for unit testing
uint8_t pendingAck = 0;

// System health check:
volatile uint32_t lastEspPongTick = 0;


/* Functions: */
/*
 * FUNCTION: initEspInterrupt
 * DESCRIPTION: Starts the non-blocking UART interrupt for the ESP module (USART6).
 * PARAMETERS : void
 * RETURNS : void
 */
void initEspInterrupt (void) {
    HAL_UART_Receive_IT(&huart6, &espRxByte, 1);
    return;
} //end of func

/*
 * FUNCTION: triggerCameraRecording
 * DESCRIPTION: Called by the motion module to command the ESP to start the camera.
 * PARAMETERS: uint8_t sec - Number of seconds to record
 * RETURNS : void
 */
void triggerCameraRecording (uint8_t sec) {
    char msg[32];

    // Format the command string exactly how the ESP expects it:
    snprintf(msg, sizeof(msg), "REC,%d\r\n", sec);

    // Send it over USART6:
    HAL_UART_Transmit(&huart6, (uint8_t*)msg, strlen(msg), HAL_MAX_DELAY);

    printf("Sent to ESP: %s", msg);

    // Start counting ESP module timeout:
    lastCommandTick = HAL_GetTick();
    pendingAck = 1;
    return;
} // end of func

/*
 * FUNCTION: espUartRxHandler
 * DESCRIPTION: Hardware interrupt callback for USART6.
 * Every time the ESP8266 sends a single character (byte),
 * Catch that char & decide what to do.
 * PARAMETERS : UART_HandleTypeDef *huart - uart pointer
 * RETURNS : void
 */
void espUartRxHandler (UART_HandleTypeDef *huart) {
	// When a single byte's given to UART6:
    if (huart->Instance == USART6) {
    	// Check if it's the end of the message:
        if (espRxByte == '\n') {
            espRxBuffer[espRxIndex] = '\0';
            espRxIndex = 0;
            espMsgReady = 1; // Flag another loop/function to process msg
        } else if ( espRxByte != '\r' && espRxIndex < (sizeof(espRxBuffer) - 1) ) { // If not, keep adding to buffer as long as we have space
            espRxBuffer[espRxIndex++] = espRxByte;
        } // else, ignore the byte

        // Finally, reset the interrupt ( to allow for future responses):
        HAL_UART_Receive_IT(&huart6, &espRxByte, 1);
    } // end of outer if

    return;
} // end of func

/*
 * FUNCTION : runEspTask
 * DESCRIPTION : Processes ESP8266 responses and manages recording feedback LED.
 * PARAMETERS : void
 * RETURNS : int8_t : 0 on success/idle, -1 if the ESP reports a camera/network error.
 */
int8_t runEspTask(void) {
    int8_t status = 0;

    // 1. Check for ESP timeout:
    if (pendingAck == 1) {
		if ((HAL_GetTick() - lastCommandTick) > ESP_CMD_TIMEOUT_MS) {
			pendingAck = 0;
			return -1; // Trigger System Health Error
		}
	}

    // 2. Process incoming messages from ESP:
    if (espMsgReady == 1) {
        espMsgReady = 0; // Acknowledge and clear immediately

        // 2A. If ESP responds with PONG, update health tick & exit immediately:
        if (strstr(espRxBuffer, "PONG") != NULL) {
			lastEspPongTick = HAL_GetTick();
			memset((void*)espRxBuffer, 0, ESP_RX_BUFFER_SIZE);
			return 0;
		}

        // 2B. Print the raw buffer if it contains expected keywords:
        if (strstr(espRxBuffer, "ACK") != NULL || strstr(espRxBuffer, "HTTP") != NULL ||
			strstr(espRxBuffer, "OK:") != NULL || strstr(espRxBuffer, "REC") != NULL ||
			strstr(espRxBuffer, "PINGPI") != NULL ||
			strstr(espRxBuffer, "ERROR") != NULL ) {
        		printf("ESP Response: %s\r\n", espRxBuffer);
		}

        // 2C. Check for the immediate ACK to clear timeout clock:
		if ( pendingAck == 1 && (strstr(espRxBuffer, "ACK") != NULL || strstr(espRxBuffer, "HTTP GET") != NULL) ) {
			pendingAck = 0;
			printf("[ESP] Command acknowledged by Wi-Fi module.\r\n");
		}

        // 2D. SUCCESS: Camera started recording:
        if (strstr(espRxBuffer, "HTTP code: 200") != NULL || strstr(espRxBuffer, "OK: recording") != NULL) {
            printf("[ESP] Camera recording started successfully.\r\n");
            status = 0; // Success!
        }

        // 2E. FAILURE: ESP couldn't reach camera or server (Catches HTTP code: -1 or Errors):
        else if (strstr(espRxBuffer, "HTTP code: -") != NULL || strstr(espRxBuffer, "ERROR") != NULL) {
            printf("[ESP] ERROR: Camera/Network Failure! (%s)\r\n", espRxBuffer);
            status = -1; // Notify system of hardware-level failure
        }

	    // 2F. Completely wipe the buffer memory after processing:
	    memset((void*)espRxBuffer, 0, ESP_RX_BUFFER_SIZE);

    } // end of outermost if (espMsgReady)

    return status;
} // end of func


/*
 * FUNCTION: pingEspHealth
 * DESCRIPTION: Send the ESP a ping
 * PARAMETERS : void
 * RETURNS : void
 */
void pingEspHealth (void) {
    char *pingStr = "PINGESP\n";
    HAL_UART_Transmit(&huart6, (uint8_t*)pingStr, strlen(pingStr), HAL_MAX_DELAY);
    return;
} // end of func;

/*
 * FUNCTION: pingEspError
 * DESCRIPTION: Send the ESP a note that system state's changed
 * PARAMETERS : void
 * RETURNS : void
 */
void pingEspError (void) {
    char *pingStr = "STATE: ERR\n";
    HAL_UART_Transmit(&huart6, (uint8_t*)pingStr, strlen(pingStr), HAL_MAX_DELAY);
    return;
} // end of func;

/*
 * FUNCTION: pingEspAlert
 * DESCRIPTION: Send the ESP a note that system state's changed
 * PARAMETERS : void
 * RETURNS : void
 */
void pingEspAlert (void) {
    char *pingStr = "STATE: ALR\n";
    HAL_UART_Transmit(&huart6, (uint8_t*)pingStr, strlen(pingStr), HAL_MAX_DELAY);
    return;
} // end of func;

/*
 * FUNCTION: pingEspCautioned
 * DESCRIPTION: Send the ESP a note that system state's changed
 * PARAMETERS : void
 * RETURNS : void
 */
void pingEspCautioned (void) {
    char *pingStr = "STATE: CAU\n";
    HAL_UART_Transmit(&huart6, (uint8_t*)pingStr, strlen(pingStr), HAL_MAX_DELAY);
    return;
} // end of func;

/*
 * FUNCTION: pingEspOk
 * DESCRIPTION: Send the ESP a note that system state's changed
 * PARAMETERS : void
 * RETURNS : void
 */
void pingEspOk (void) {
    char *pingStr = "STATE: OK\n";
    HAL_UART_Transmit(&huart6, (uint8_t*)pingStr, strlen(pingStr), HAL_MAX_DELAY);
    return;
} // end of func;
