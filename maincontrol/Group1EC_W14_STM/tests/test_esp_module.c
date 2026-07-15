/* 
 * test_esp_module.c
 * 
 * This file contains unit tests for the ESP module of our STM32 project.
 * 
 * Note: Some vars in the module were originally static but have been made extern for testing purposes.
 * 
 * List of tests:
 *  - Test Case A: Successful HTTP 200 response is correctly identified and processed.
 *  - Test Case B: Hardware network disconnect (HTTP code -1) is correctly identified
 *  - Test Case C: Garbage UART data (like the ESP8266 boot message) is safely ignored without causing errors.
*/
#include "unity.h"
#include <stdint.h>
#include <string.h>

#include "../Core/Inc/esp_module.h"

// --- EXTERN VARIABLES ---
extern char espRxBuffer[];
extern volatile uint8_t espMsgReady;


// --- HELPER FUNCTION ---
// Bypasses the hardware interrupt and injects a string straight into the buffer
void simulateEspUartRx(const char* mockString) {
    strcpy(espRxBuffer, mockString);
    espMsgReady = 1; 
}


// --- SETUP & TEARDOWN ---
void setUp(void) {
    // Reset flags and wipe the buffer clean before every single test
    espMsgReady = 0;
    memset((void*)espRxBuffer, 0, 160); 
}

void tearDown(void) {}


// --- TEST CASES ---
// Test Case A
void test_SuccessfulHttp200(void) {
    // 1. Inject the success string
    simulateEspUartRx("HTTP code: 200\n");
    
    // 2. Run the task
    int8_t result = runEspTask();
    
    // 3. Assert the module
    TEST_ASSERT_EQUAL_INT8(0, result); // match the original function
}

// Test Case B
void test_HardwareNetworkDisconnect(void) {
    // 1. Inject the failure string
    simulateEspUartRx("HTTP code: -1\n");
    
    // 2. Run the task
    int8_t result = runEspTask();
    
    // 3. Assert the module returns -1
    TEST_ASSERT_EQUAL_INT8(-1, result);
}

// Test Case C
void test_GarbageUartData(void) {
    // 1. Inject the standard ESP8266 boot garbage string
    simulateEspUartRx("ets Jan 8 2013,rst cause:2\n");
    
    // 2. Run the task
    int8_t result = runEspTask();
    
    // 3. Assert the module safely ignores it and returns 0 (idle)
    TEST_ASSERT_EQUAL_INT8(0, result);
}


// --- MOCK HARDWARE FUNCTIONS (STUBS) ---
uint32_t HAL_GetTick(void) { return 1000; } // Return a fixed dummy time
int HAL_UART_Transmit(UART_HandleTypeDef *huart, const uint8_t *pData, uint16_t Size, uint32_t Timeout) { return 0; }
int HAL_UART_Receive_IT(UART_HandleTypeDef *huart, uint8_t *pData, uint16_t Size) { return 0; }

// Dummy hardware handles to prevent undefined reference errors
UART_HandleTypeDef huart6;


// --- MAIN TEST RUNNER ---
int main(void) {
    UNITY_BEGIN(); // Initialize the Unity framework
    
    // Run the tests
    RUN_TEST(test_SuccessfulHttp200);
    RUN_TEST(test_HardwareNetworkDisconnect);
    RUN_TEST(test_GarbageUartData);
    
    return UNITY_END(); // Tally the results and exit
}