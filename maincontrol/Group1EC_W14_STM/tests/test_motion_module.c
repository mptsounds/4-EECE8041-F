/* 
 * test_motion_module.c
 * 
 * This file contains unit tests for the motion data processing module of our STM32 project.
 * 
 * Note: Some vars in the module were originally static but have been made extern for testing purposes.
*/
#include "unity.h"
#include <stdint.h>
#include <string.h>
#include <stdio.h>

// Include the headers & locations for the functions we want to test:
#include "../Core/Inc/system_states.h"
#include "../Core/Inc/motion_module.h"

// --- EXTERN VARIABLES FROM MOTION_MODULE.C ---
// Circular buffer
extern uint16_t motionBuffer[10];
extern uint8_t bufferHead;
extern uint8_t bufferIsFull;
extern uint16_t lastDistance;

// UART variables:
extern char rxBuffer[];
extern volatile uint8_t msgReady;
extern volatile uint8_t rxIndex;

// --- TARGET FUNCTIONS ---
extern uint16_t calculateMotionDelta(void);
extern int8_t runMotionTask(void); /* the existing main task function. Since it doesn't have a return value, 
we can make it return int8_t for testing purposes to indicate success/failure of processing the buffer */

// --- HELPER FUNCTION ---
// Tricks the STM32 into thinking a string just arrived over UART
void simulateUartRx(const char* mockString) {
    strcpy(rxBuffer, mockString);
    rxIndex = strlen(mockString);
    msgReady = 1;      // Trip the flag that the UART RX Complete interrupt usually sets
    runMotionTask();   // Run the task to process the buffer
}

void setUp(void) {
    // Wipe all memory clean before every single test
    bufferHead = 0;
    bufferIsFull = 0;
    lastDistance = 0;
    msgReady = 0;
    memset(motionBuffer, 0, sizeof(motionBuffer));
    memset(rxBuffer, 0, 50); // Assumes MSG_SIZE_CHAR is 50. The define was inside the .c file, not .h (for readability), so we just hardcode it here for testing.
}

void tearDown(void) {}

// --- TEST CASES ---

void test_ValidDataExtraction(void) {
    simulateUartRx("Range 15\n");

    TEST_ASSERT_EQUAL_UINT16(15, motionBuffer[0]); 
    TEST_ASSERT_EQUAL_UINT8(1, bufferHead);        
}

void test_OutOfBoundsRejection(void) {
    simulateUartRx("Range 601\n"); // Max ceiling
    simulateUartRx("Range 0\n");   // Min floor

    // Buffer should remain completely empty because the values were rejected
    TEST_ASSERT_EQUAL_UINT8(0, bufferHead); 
}

void test_DuplicateFilter(void) {
    simulateUartRx("Range 20\n"); // First reading (Accepted)
    simulateUartRx("Range 20\n"); // Duplicate reading (Should be ignored)

    TEST_ASSERT_EQUAL_UINT8(1, bufferHead); // Head should only advance ONCE
}

void test_DeltaCalculation(void) {
    // Manually inject values into the circular buffer
    /* Fill all 10 slots (change this if we change the max buffer size) because 
    the actual code only runs delta math when the buffer is full */
    motionBuffer[0] = 20;
    motionBuffer[1] = 21;
    motionBuffer[2] = 19; // Min
    motionBuffer[3] = 45; // Max
    motionBuffer[4] = 20;
    motionBuffer[5] = 20;
    motionBuffer[6] = 20;
    motionBuffer[7] = 20;
    motionBuffer[8] = 20;
    motionBuffer[9] = 20;
    
    // Tell the system the buffer has data
    bufferHead = 5; 
    bufferIsFull = 1; // Flag it as full so the delta calculation runs

    // Delta should be Max (45) - Min (19) = 26
    uint16_t delta = calculateMotionDelta();
    TEST_ASSERT_EQUAL_UINT16(26, delta);
}

void test_BufferWrapAround(void) {
    // Simulate 11 continuous valid distance readings
    for (int i = 1; i <= 11; i++) {
        char mockString[20];
        sprintf(mockString, "Range %d\n", i * 10); // Generates 10, 20, 30...
        simulateUartRx(mockString);
    }

    TEST_ASSERT_EQUAL_UINT8(0, bufferIsFull); // Flag should be cleared by the cooldown
    TEST_ASSERT_EQUAL_UINT8(1, bufferHead);   // Head advanced to 1 after the 11th reading
}

// --- MOCK HARDWARE & SYSTEM FSM FUNCTIONS (STUBS) ---
uint32_t HAL_GetTick(void) { return 0; }
enum SystemStates getCurrentState(void) { return SYS_STATE_ARMED; } // Mock system as ARMED
int8_t setCurrentState(enum SystemStates newState) { return 0; }
void handleMotionAlert(uint16_t delta) {}
void pingEspAlert(void) {}
void triggerCameraRecording(uint8_t sec) {}
int HAL_UART_Transmit(UART_HandleTypeDef *huart, const uint8_t *pData, uint16_t Size, uint32_t Timeout) { return 0; }
UART_HandleTypeDef huart1; // Allocate memory for the dummy UART handler
int HAL_UART_Receive_IT(UART_HandleTypeDef *huart, uint8_t *pData, uint16_t Size) { return 0; }

// --- MAIN RUNNER ---
int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_ValidDataExtraction);
    RUN_TEST(test_OutOfBoundsRejection);
    RUN_TEST(test_DuplicateFilter);
    RUN_TEST(test_DeltaCalculation);
    RUN_TEST(test_BufferWrapAround);
    return UNITY_END(); 
}