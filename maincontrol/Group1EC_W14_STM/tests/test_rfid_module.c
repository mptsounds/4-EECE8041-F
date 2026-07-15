/* 
 * test_rfid_module.c
 *
 * This file contains unit tests for the RFID authentication function `checkCardAuthorization`.
 * It checks if the function correctly identifies authorized and unauthorized RFID cards 
 * based on their UIDs.
 *
 * Note: The actual implementation of `checkCardAuthorization` should be defined in "system_states.h"
 * and should match the expected behavior for these tests to pass.
 * 
 * List of tests:
 * - Test Case A: test_ValidAdminTap: Verifies that a known admin card UID is correctly authorized.
 * - Test Case B: test_ValidSecurityTap: Verifies that a known security card UID is correctly authorized.
 * - Test Case C: test_UnauthorizedCard: Checks that random, invalid, or mangled UIDs are rejected.
 * - Test Case D: test_NullPointerHandling: Ensures that passing NULL pointers to the function is handled gracefully without crashing.
*/
#include "unity.h"
#include <stdint.h>
#include <stddef.h>

// Include the headers & locations for the functions we want to test:
#include "../Core/Inc/system_states.h"


/* UNITY SETUP & TEARDOWN */
// Unity requires these two setup/teardown functions to run before/after every test
void setUp(void) {
    // Reset state before each test if necessary
}

void tearDown(void) {
    // Clean up after each test
}

// --- TEST CASES ---
// Test Case A: Valid Admin Tap
void test_ValidAdminTap(void) { // for now, same as the security tap since we haven't implemented different roles yet
    uint8_t adminUid1[4] = {0xF0, 0x1E, 0x7A, 0xA5}; // real UID
    // uint8_t adminUid2[4] = {0x50, 0xC4, 0x13, 0xA3}; // example if we have more admin cards in the future
    uint8_t role = 0;
    uint8_t index = 0;

    TEST_ASSERT_EQUAL_INT8(1, checkCardAuthorization(adminUid1, &role, &index)); // expect success
    // TEST_ASSERT_EQUAL_INT8(1, checkCardAuthorization(adminUid2, &role, &index)); // example if we do multiple tests
}

// Test Case B: Valid Security Tap
void test_ValidSecurityTap(void) {
    uint8_t securityUid[4] = {0x63, 0xEA, 0x6F, 0xF6}; // real UID
    uint8_t role = 0;
    uint8_t index = 0;

    int8_t result = checkCardAuthorization(securityUid, &role, &index);

    TEST_ASSERT_EQUAL_INT8(1, result); 
}

// Test Case C: Unauthorized Cards
void test_UnauthorizedCard(void) {
    uint8_t role = 99; // Dummy value
    uint8_t index = 99; // Dummy value

    // Test 1: Completely random/unregistered UID
    uint8_t randUid[4] = {0x11, 0x22, 0x33, 0x44};
    TEST_ASSERT_EQUAL_INT8(0, checkCardAuthorization(randUid, &role, &index)); 
    
    // Test 2: The exact invalid tap from your Capstone Demo log
    uint8_t demoInvalid[4] = {0xE3, 0x6E, 0xED, 0xF4};
    TEST_ASSERT_EQUAL_INT8(0, checkCardAuthorization(demoInvalid, &role, &index)); 
    
    // Test 3: Corrupted/Mangled bytes
    uint8_t mangledUid[4] = {0xFF, 0xFF, 0xFF, 0xFF};
    TEST_ASSERT_EQUAL_INT8(0, checkCardAuthorization(mangledUid, &role, &index)); 
    
    // Ensure the pointers were completely untouched by the rejections
    TEST_ASSERT_EQUAL_INT8(99, role);
    TEST_ASSERT_EQUAL_INT8(99, index);
}

// Test Case D: Null Pointer Handling
void test_NullPointerHandling(void) {
    uint8_t role = 0;
    uint8_t index = 0;
    uint8_t dummyUid[4] = {0x12, 0x34, 0x56, 0x78};

    TEST_ASSERT_EQUAL_INT8(0, checkCardAuthorization(NULL, &role, &index)); 
    TEST_ASSERT_EQUAL_INT8(0, checkCardAuthorization(dummyUid, NULL, &index)); 
    TEST_ASSERT_EQUAL_INT8(0, checkCardAuthorization(dummyUid, &role, NULL)); 
}

// --- MOCK HARDWARE FUNCTIONS (STUBS) ---
/* NOTES:
 * Because system_states.c relies on these hardware/display functions, 
 * we must provide empty "dummy" versions here so the Windows GCC linker doesn't crash.
 * It's also not a good idea to use the real functions not directly related to the test 
 * since we want isolated testing.
*/
uint32_t HAL_GetTick(void) { return 0; }
void pingEspCautioned(void) {}
void pingEspError(void) {}
void pingEspAlert(void) {}
void pingEspOk(void) {}
void displaySystemAlert(const char* t1, const char* t2, int color) {}
void displayAccessStatus(const char* uid, uint8_t granted) {}
void updateOledSystemState(int state) {} 
void triggerCameraRecording(uint8_t sec) {}

// --- MAIN RUNNER ---
int main(void) {
    UNITY_BEGIN(); // Start the testing framework

    RUN_TEST(test_ValidAdminTap);
    RUN_TEST(test_ValidSecurityTap);
    RUN_TEST(test_UnauthorizedCard);
    RUN_TEST(test_NullPointerHandling);

    return UNITY_END(); // Output the final score
}