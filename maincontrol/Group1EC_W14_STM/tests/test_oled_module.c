/* 
 * test_oled_module.c
 * 
 * This file contains unit tests for the OLED module of our STM32 project.
 * 
 * List of tests:
 * - Test Case A:test_runOledTest_Should_CallDisplayStringFunction: Verifies that the runOledTest function attempts 
 *  to draw to the screen by checking if our stubbed display function was called.
 * - Test Case B: test_updateOledSystemState_Should_RenderAlertState: Checks that when the system state is set to ALERT,
 *  the correct alert message and color are sent to the display function.
 * - Test Case C: test_displayAccessStatus_Should_HandleLongStrings: Ensures that the displayAccessStatus function can handle
 *  long UID strings without crashing, relying on safe string handling in the implementation.
 */

 /* 1. INCLUDES */
#include "unity.h"
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "../Core/Inc/ssd1331.h"
#include "../Core/Inc/fonts.h"
#include "../Core/Inc/oled_module.h"

/* 2. CREATING STUBS (FAKE HARDWARE) */
// Variables
int display_called_count = 0;
char last_displayed_text[64];
uint16_t last_displayed_color = 0;

// The functions must match ssd1331.h exactly
void ssd1331_display_string(uint8_t chXpos, uint8_t chYpos, const char *pchString, uint8_t chSize, uint16_t hwColor) {
    display_called_count++; 
    strncpy(last_displayed_text, pchString, sizeof(last_displayed_text) - 1);
    last_displayed_color = hwColor;
    printf("[STUB] Drawing: '%s' Color: 0x%04X\n", pchString, hwColor);
}

void ssd1331_clear_screen(uint16_t hwColor) {}
void ssd1331_fill_rect(uint8_t x1, uint8_t y1, uint8_t x2, uint8_t y2, uint16_t color) {}

/* 3. UNITY SETUP & TEARDOWN */
void setUp(void) { 
    display_called_count = 0; 
    memset(last_displayed_text, 0, sizeof(last_displayed_text));
}
void tearDown(void) {}

/* 4. THE UNIT TESTS */
// Test Case A: Basic Function Call
void test_runOledTest_Should_CallDisplayStringFunction(void) {
    // This calls the function defined in oled_module.c
    runOledTest();
    
    // Verify that the module actually attempted to draw to the hardware
    TEST_ASSERT_TRUE(display_called_count > 0);
}

// Test Case B: State Rendering (Alert)
void test_updateOledSystemState_Should_RenderAlertState(void) {
    updateOledSystemState(SYS_STATE_ALERT);
    
    // In oled_module.c, ALERT calls displaySystemAlert with "DO NOT ENTER!"
    // and the color RED
    TEST_ASSERT_EQUAL_STRING("DO NOT ENTER!", last_displayed_text);
    TEST_ASSERT_EQUAL_HEX16(RED, last_displayed_color);
}

// Test Case C: String Buffer Overflow 
void test_displayAccessStatus_Should_HandleLongStrings(void) {
    // Provide a UID string much longer than the 32-byte internal buffer
    const char *longUid = "ABCD-1234-EFGH-5678-IJKL-9012-MNOP-3456-QRST";
    
    // Call the status display (1 = Access Granted)
    displayAccessStatus(longUid, 1);
    
    // The test passes if the code does not crash. 
    // snprintf in oled_module.c should safely truncate the string.
    TEST_ASSERT_TRUE(display_called_count > 0);
}

/* 5. MAIN RUNNER */
int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_runOledTest_Should_CallDisplayStringFunction);
    RUN_TEST(test_updateOledSystemState_Should_RenderAlertState);
    RUN_TEST(test_displayAccessStatus_Should_HandleLongStrings);
    return UNITY_END();
}