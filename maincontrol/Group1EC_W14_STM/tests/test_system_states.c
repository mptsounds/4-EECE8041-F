/* 
 * test_system_states.c
 * 
 * This file contains unit tests for the system states module of our STM32 project.
 * 
 * List of tests:
 * - Test Case A: Normal Entry Flow
 * - Test Case B: Caution Triggering
 * - Test Case C: Caution Lockout Behavior
 * - Test Case D: Security Role Denied During Normal Operation
 * - Test Case E: Normal User Denied During Active Alert
 * - Test Case F: Security Role Allowed During Active Alert (Entry)
 * - Test Case G: Security Exiting Clears the Alert
 */

#include "unity.h"
#include <stdint.h>

#include "../Core/Inc/system_states.h"
#include "../Core/Inc/main.h" // for the HAL functions used in the stubs


// --- SETUP & TEARDOWN ---
void setUp(void) {
    // Reset FSM to a known baseline before every test
    setCurrentState(SYS_STATE_ARMED);
    resetInvalidTapCount();
    
    // Clear occupancy
    while(getRoomOccupancy() > 0) {
        decrementOccupancy();
    }
}

void tearDown(void) {}


// --- TEST CASES ---
// Test Case A
void test_NormalEntry(void) {
    // 1. System starts ARMED
    setCurrentState(SYS_STATE_ARMED);
    
    // 2. Simulate a valid card tap from a normal user (Passing dummy role and index)
    handleAccessGranted(0, 1);
    
    // 3. Assert transitions and occupancy updates
    TEST_ASSERT_EQUAL(SYS_STATE_DISARMED, getCurrentState());
    TEST_ASSERT_EQUAL_UINT8(1, getRoomOccupancy());
}

// Test Case B
void test_CautionTrigger(void) {
    // 1. System starts DISARMED
    setCurrentState(SYS_STATE_DISARMED);
    
    // 2. Simulate 3 invalid taps (passing dummy timestamps)
    handleAccessDenied(1000); 
    handleAccessDenied(2000);
    handleAccessDenied(3000);
    
    // 3. Assert that the FSM successfully transitions to CAUTIONED
    TEST_ASSERT_EQUAL(SYS_STATE_CAUTIONED, getCurrentState());
    TEST_ASSERT_EQUAL_UINT8(3, getInvalidTapCount());
}

// Test Case C
void test_CautionLockout(void) {
    // 1. Force the FSM into CAUTIONED
    setCurrentState(SYS_STATE_CAUTIONED);
    
    // 2. Simulate an authorized user tapping a valid card
    handleAccessGranted(1, 1); 
    
    // 3. Assert access is strictly denied and state is preserved
    TEST_ASSERT_EQUAL(SYS_STATE_CAUTIONED, getCurrentState());
}

// Test Case D: Security Role Denied During Normal Operation
void test_SecurityDeniedWhenArmed(void) {
    setCurrentState(SYS_STATE_ARMED);
    
    // Security Guard (Role 1) taps while nothing is wrong
    handleAccessGranted(1, 1); 
    
    // FSM should reject them and remain ARMED
    TEST_ASSERT_EQUAL(SYS_STATE_ARMED, getCurrentState());
    TEST_ASSERT_EQUAL_UINT8(0, getRoomOccupancy());
}

// Test Case E: Normal User Denied During Active Alert
void test_NormalUserDeniedDuringAlert(void) {
    // Motion sensor tripped, system is locked down
    setCurrentState(SYS_STATE_ALERT);
    
    // Normal Employee (Role 0) tries to enter the active crime scene
    handleAccessGranted(0, 1); 
    
    // FSM must aggressively deny access and preserve the ALERT lockdown
    TEST_ASSERT_EQUAL(SYS_STATE_ALERT, getCurrentState());
    TEST_ASSERT_EQUAL_UINT8(0, getRoomOccupancy());
}

// Test Case F: Security Role Allowed During Active Alert (Entry)
void test_SecurityAllowedDuringAlert(void) {
    // Motion sensor tripped, system is locked down
    setCurrentState(SYS_STATE_ALERT);
    
    // Security Guard (Role 1) taps to enter and investigate
    handleAccessGranted(1, 1); 
    
    // FSM should grant access but PRESERVE the ALERT lockdown
    TEST_ASSERT_EQUAL(SYS_STATE_ALERT, getCurrentState());
    TEST_ASSERT_EQUAL_UINT8(1, getRoomOccupancy());
}

// Test Case G: Security Exiting Clears the Alert
void test_SecurityExitClearsAlert(void) {
    // Guard is already inside handling the intrusion
    setCurrentState(SYS_STATE_ALERT);
    
    // Force occupancy to 1 (Guard is inside)
    while(getRoomOccupancy() == 0) {
        incrementOccupancy();
    }
    
    // Security Guard (Role 1) taps to exit after securing the room
    handleAccessGranted(1, 1); 
    
    // FSM should clear the alert, re-arm the system, and clear occupancy
    TEST_ASSERT_EQUAL(SYS_STATE_ARMED, getCurrentState());
    TEST_ASSERT_EQUAL_UINT8(0, getRoomOccupancy());
}

// --- MAIN TEST RUNNER ---
int main(void) {
    UNITY_BEGIN();
    
    RUN_TEST(test_NormalEntry);
    RUN_TEST(test_CautionTrigger);
    RUN_TEST(test_CautionLockout);
    RUN_TEST(test_SecurityDeniedWhenArmed);
    RUN_TEST(test_SecurityAllowedDuringAlert);
    RUN_TEST(test_NormalUserDeniedDuringAlert);
    RUN_TEST(test_SecurityExitClearsAlert);
    
    return UNITY_END();
}

// --- MOCK STUBS ---
// Unity requires empty stubs for functions outside this module to compile
void pingEspCautioned(void) {}
void pingEspError(void) {}
void pingEspAlert(void) {}
void pingEspOk(void) {}
void updateOledSystemState(int state) {}
void triggerCameraRecording(void) {};
uint32_t HAL_GetTick(void) { return 1000; } // Returns a fixed dummy timestamp