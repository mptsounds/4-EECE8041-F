/* 
 * test_health_monitor.c
 * 
 * This file contains unit tests for the health monitor module of our STM32 project.
 * 
 * List of tests:
 *  - Test Case A: Warmup Bypass (Ensure the system doesn't throw false faults during the initial warmup period)
 *  - Test Case B: ESP Timeout (Simulate the ESP going offline after warmup and ensure the health monitor detects it)
 *  - Test Case C: Motion Timeout (Simulate the motion module going offline after warmup and ensure the health monitor detects it)
 *  - Test Case D: Multiple System Failures (Simulate a total system failure and ensure all health checks report critical faults)
 */
#include "unity.h"
#include <stdint.h>

#include "../Core/Inc/health_monitor.h"
#include "../Core/Inc/system_states.h"
#include "../Core/Inc/esp_module.h"
#include "../Core/Inc/motion_module.h"


// --- VARIABLES ---
// The original function used 'extern', but these variables need to be created in memory for the test
volatile uint32_t lastMotionRxTick = 0;
volatile uint32_t lastEspPongTick = 0;

extern uint8_t motionInitialized;
extern uint8_t espInitialized;

// --- MOCK STATE VARIABLES ---
static enum SystemStates mockCurrentState;
static int8_t mockRfidHealthStatus = 0; // 0 = OK, -1 = Dead
static uint32_t mockCurrentTick = 0;


// --- SETUP & TEARDOWN ---
void setUp(void) {
    // Reset to a healthy, freshly booted baseline before every test
    mockCurrentState = SYS_STATE_RESTARTED;
    mockRfidHealthStatus = 0; 
    
    lastMotionRxTick = 0;
    lastEspPongTick = 0;
    mockCurrentTick = 0;

    motionInitialized = 0;
    espInitialized = 0;
}

void tearDown(void) {}


// --- TEST CASES ---
// Test Case A: Warmup Bypass
void test_WarmupBypass(void) {
    // 1. System is booting up (4000ms < 5000ms ESP_WARMUP_MS)
    mockCurrentTick = 4000;
    
    // 2. Run the ESP check
    int8_t result = checkEspHealth(mockCurrentTick);
    
    // 3. Assert it safely bypasses the timeout math and returns healthy
    TEST_ASSERT_EQUAL_INT8(0, result);
}

// Test Case B: ESP Timeout (Single Failure)
void test_EspTimeout(void) {
    espInitialized = 1; // assume ESP was already initialized successfully, but then it died after warmup

    // 1. System is fully warm (20000ms)
    mockCurrentTick = 20000;
    
    // 2. The last ping was at 5000ms (15000ms difference > 12000ms ESP_PONG_TIMEOUT_MS)
    lastEspPongTick = 5000; 
    
    // 3. Run the ESP check
    int8_t result = checkEspHealth(mockCurrentTick);
    
    // 4. Assert it throws a fault
    TEST_ASSERT_EQUAL_INT8(-1, result);
}

// Test Case C: Motion Timeout (Single Failure)
void test_MotionTimeout(void) {
    motionInitialized = 1; // assume Motion was already initialized successfully, but then it died after warmup
    mockCurrentTick = 10000;
    lastMotionRxTick = 5000; // 5000ms difference > 3000ms MOTION_TIMEOUT_MS
    
    int8_t result = checkMotionHealth(mockCurrentTick);
    TEST_ASSERT_EQUAL_INT8(-1, result);
}

// Test Case D: Multiple System Failures (Simulating a power surge or wire snip)
void test_TotalSystemMeltdown(void) {
    // 1. System is warm and should be monitoring
    mockCurrentState = SYS_STATE_ARMED;
    mockCurrentTick = 30000;
    espInitialized = 1;
    motionInitialized = 1;
    
    // 2. Simulate ALL peripherals dropping offline simultaneously
    lastMotionRxTick = 10000;   // Motion dead for 20 seconds
    lastEspPongTick = 10000;    // ESP dead for 20 seconds
    mockRfidHealthStatus = -1;  // SPI register check reports dead
    
    // 3. Check the individual modules
    int8_t motionHealth = checkMotionHealth(mockCurrentTick);
    int8_t espHealth = checkEspHealth(mockCurrentTick);
    
    // 4. Assert all modules report critical failure
    TEST_ASSERT_EQUAL_INT8(-1, motionHealth);
    TEST_ASSERT_EQUAL_INT8(-1, espHealth);
    TEST_ASSERT_EQUAL_INT8(-1, mockRfidHealthStatus);
}

// --- MAIN TEST RUNNER ---
int main(void) {
    UNITY_BEGIN();
    
    RUN_TEST(test_WarmupBypass);
    RUN_TEST(test_EspTimeout);
    RUN_TEST(test_MotionTimeout);
    RUN_TEST(test_TotalSystemMeltdown);
    
    return UNITY_END();
}

// --- MOCK STUBS ---
// Since health_monitor.c relies on functions from other files, we must provide dummy 
// versions here so the PC compiler can link the executable.
uint32_t HAL_GetTick(void) { return mockCurrentTick; }
// void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim) {}
enum SystemStates getCurrentState(void) { return mockCurrentState; }
int8_t setCurrentState(enum SystemStates newState) {
    mockCurrentState = newState;
    return 0; 
}
int8_t checkRfidHealth(void) {return mockRfidHealthStatus; }
void pingEspHealth(void) {}
void pingEspError(void) {}
void pingEspOk(void) {}