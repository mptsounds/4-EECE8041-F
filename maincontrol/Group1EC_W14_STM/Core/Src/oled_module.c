/*
 * oled_module.c
 *
 *  Created on: Feb 26, 2026
 *      Author: Capstone Group 1
 */

/* Includes: */
#include <stdio.h>

#include "oled_module.h"
#include "system_states.h"


/* Defines used only within this module: */
// none


/* Functions: */
/*
 * FUNCTION : runOledTest
 * DESCRIPTION : Display a fixed string on the OLED
 * 	Remember to successfully initialize main.c first ( ssd1331_init() )
 * PARAMETERS : void
 * RETURNS : void
*/
void runOledTest (void) {
	// Short description of the test
	printf("=== OLED Display Test ===\n\r");
	printf("This test displays a fixed message on the OLED screen.\n\r");

	const char *testString = {"Monica's OLED!"}; // the string
	ssd1331_display_string(0, 0, testString, FONT_1206, WHITE); // don't need to think about string buffer here

	return;
} // end of func


/*
 * FUNCTION : displayAccessStatus
 * DESCRIPTION : Displays the scanned RFID UID and whether access was granted/denied.
 * PARAMETERS :
 * 		const char *uidStr		: UID read from RFID reader
 * 		uint8_t accessGranted	: Access granted/denied status
 * RETURNS : void (output directly to screen)
 */
void displayAccessStatus (const char *uidStr, uint8_t accessGranted) {
	// Clear only the top half of the screen:
	ssd1331_fill_rect(0, OLED_LINE1, 96, 32, BLACK);

    // Print the UID on the top row (Y position 0) in White:
    ssd1331_display_string(0, OLED_LINE1, uidStr, FONT_1206, WHITE);

    // Print the status on the second row:
    if (accessGranted) {
        ssd1331_display_string(0, OLED_LINE2, "Granted!", FONT_1206, GREEN); // Y position 16 = 2nd row
    } else {
        ssd1331_display_string(0, OLED_LINE2, "Denied!", FONT_1206, RED);
    }

    return;
} // end of func

/*
 * FUNCTION : displaySystemAlert
 * DESCRIPTION : Show 2 lines of status text starting from Line 3.
 * Does NOT clear the lines above it so UID info remains visible if needed.
 */
void displaySystemAlert (const char *line3, const char *line4, uint16_t color) {
    // Clear only the bottom half of the screen (from Y=32 to Y=64)
	ssd1331_fill_rect(0, OLED_LINE3, 96, 32, BLACK);

    if (line3 != NULL) {
        ssd1331_display_string(0, OLED_LINE3, line3, FONT_1206, color);
    }
    if (line4 != NULL) {
        ssd1331_display_string(0, OLED_LINE4, line4, FONT_1206, color);
    }
} // end of func


/*
 * FUNCTION : updateOledSystemState
 * DESCRIPTION : Evaluates the current system state and pushes the corresponding
 * text and color to lines 3 and 4 of the OLED screen.
 * PARAMETERS : enum SystemStates state
 * RETURNS : void
 */
void updateOledSystemState (enum SystemStates state) {
	/* NOTE: It's not a good idea to signal to anyone outside the room whether the system's armed or disarmed.
	 * So we're only displaying "Monitoring..." and instructions for specific problems. */

    // Determine which message to show based on the active FSM state:
    switch(state) {
        case SYS_STATE_RESTARTED:
            displaySystemAlert("SYSTEM START", "Initializing...", WHITE);
            break;
        case SYS_STATE_ARMED:
            displaySystemAlert("Monitoring...", " ", GREEN);
            break;
        case SYS_STATE_DISARMED:
        	displaySystemAlert("Monitoring...", " ", GREEN);
            break;
        case SYS_STATE_CAUTIONED:
        	displaySystemAlert("TOO MANY TAPS", "SECURITY ALERTED", RED);
            break;
        case SYS_STATE_ALERT:
        	displaySystemAlert("INTRUDER INSIDE", "DO NOT ENTER!", RED);
            break;
        case SYS_STATE_ERROR:
        	displaySystemAlert("SYSTEM ERROR", "INFORM SECURITY", RED);
            break;
        default:
            displaySystemAlert("UNKNOWN ERR", "INFORM SECURITY", RED);
            break;
    }
    return;
} // end of func
