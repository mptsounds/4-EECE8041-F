/*
 * system_states.c
 *
 *  Created on: Apr 18, 2026
 *      Author: Capstone Group 1
 *
 * NOTE: I strictly avoided including existing modules & libraries as much as possible
 * in this module for code reusability (e.g. if we change sensors or other peripherals).
 * */

/* Includes: */
#include <stdint.h>	// to use vars like uint8_t, uint32_t etc.
#include <stdio.h>	// for printf
#include <string.h>	// for memcmp()

#include "system_states.h"
#include "main.h"			// for core HAL functions
#include "esp_module.h" 	// to trigger camera recording
#include "oled_module.h"	// to show system states on the OLED


/* Private Defines (only used within this module): */
// none


/* Local Variables: */
// System state vars:
static volatile enum SystemStates currentState = SYS_STATE_RESTARTED; // System starts in the RESTARTED state to run health checks first
static volatile uint8_t roomOccupancy = 0;

// Repeated invalid card tap handling for (Cautioned state):
static volatile uint8_t invalidTapCount = 0;
static volatile uint32_t cautionStartTimeMs = 0;	// timer for the state
static volatile uint32_t lastInvalidTapTimeMs = 0;	// track when the last invalid tap happened

// Authorized cards:
static const uint8_t authorizedUids[NUM_AUTHORIZED_CARDS] [UID_HEX_BYTES] = {
    {0x50, 0xC4, 0x13, 0xA3},	// 0. User card: 50 C4 13 A3
    {0x63, 0xEA, 0x6F, 0xF6},	// 1. User card
    {0xF0, 0x1E, 0x7A, 0xA5}	// 2. Admin/security card
};

// Roles matching authorized card list
static const uint8_t authorizedRoles[NUM_AUTHORIZED_CARDS] = {
    ROLE_USER,      // 0.
    ROLE_USER,      // 1.
    ROLE_SECURITY   // 2.
};

// Track who is currently inside the room:
static uint8_t userInRoom[NUM_AUTHORIZED_CARDS] = {0}; // for the nth user tracked by the system: 0 = outside (exited), 1 = inside (entered)


/* Functions: */
/*
 * FUNCTION : getCurrentState
 * DESCRIPTION : Retrieves the current global state of the security system.
 * PARAMETERS : void
 * RETURNS : enum SystemStates
 */
enum SystemStates getCurrentState (void) {
    return currentState;
} // end of func

/*
 * FUNCTION : setCurrentState
 * DESCRIPTION : Updates the global state of the security system safely.
 * PARAMETERS : enum SystemStates newState
 * RETURNS : int8_t : 0 on success, -1 on invalid state
 */
int8_t setCurrentState (enum SystemStates newState) {
    // Exit if state transition hasn't happened:
	if (newState == currentState) {
		return 0;
	}

	// Return error if invalid state:
    if (newState > SYS_STATE_ERROR) {
        return -1;
    }
    // String array for easy debug printing:
	const char* stateNames[] = {
		"RESTARTED",
		"ARMED",
		"DISARMED",
		"CAUTIONED",
		"ALERT",
		"ERROR"
	};
	printf("[FSM] Transition: %s -> %s\r\n", stateNames[currentState], stateNames[newState]);

    currentState = newState;

    updateOledSystemState(newState); // Update OLED status

    return 0;
} // end of func

/*
 * FUNCTION : getRoomOccupancy
 * DESCRIPTION : Retrieves the current number of authorized users in the room.
 * PARAMETERS : void
 * RETURNS : uint8_t
 */
uint8_t getRoomOccupancy (void) {
    return roomOccupancy;
} // end of func

/*
 * FUNCTION : incrementOccupancy
 * DESCRIPTION : Adds one person to the room count up to the maximum capacity.
 * PARAMETERS : void
 * RETURNS : int8_t : 0 on success, -1 if room is at max capacity
 */
int8_t incrementOccupancy (void) {
    if (roomOccupancy < MAX_ROOM_OCCUPANCY) {
        roomOccupancy++;
        return 0;
    }
    return -1;
} // end of func

/*
 * FUNCTION : decrementOccupancy
 * DESCRIPTION : Removes one person from the room count.
 * PARAMETERS : void
 * RETURNS : int8_t : 0 on success, -1 if room is already empty
 */
int8_t decrementOccupancy (void) {
    if (roomOccupancy > 0) {
        roomOccupancy--;
        return 0;
    }
    return -1;
} // end of func

/*
 * FUNCTION : getInvalidTapCount
 * DESCRIPTION : Retrieves the number of consecutive invalid RFID taps.
 * PARAMETERS : void
 * RETURNS : uint8_t
 */
uint8_t getInvalidTapCount (void) {
    return invalidTapCount;
} // end of func

/*
 * FUNCTION : incrementInvalidTapCount
 * DESCRIPTION : Adds to the consecutive invalid tap counter.
 * PARAMETERS : void
 * RETURNS : int8_t : always 0 for success
 */
int8_t incrementInvalidTapCount (void) {
    invalidTapCount++;
    lastInvalidTapTimeMs = HAL_GetTick(); // get timestamp
    return 0;
} // end of func

/*
 * FUNCTION : resetInvalidTapCount
 * DESCRIPTION : Clears the invalid tap counter.
 * PARAMETERS : void
 * RETURNS : int8_t : always 0 for success
 */
int8_t resetInvalidTapCount (void) {
    invalidTapCount = 0;
    return 0;
} // end of func

/*
 * FUNCTION : getCautionStartTimeMs
 * DESCRIPTION : Retrieves the timestamp (in ticks) from when the system entered CAUTIONED state.
 * PARAMETERS : void
 * RETURNS : uint32_t
 */
uint32_t getCautionStartTimeMs (void) {
    return cautionStartTimeMs;
} // end of func

/*
 * FUNCTION : setCautionStartTimeMs
 * DESCRIPTION : Records the current system time (in ms) to begin the caution cooldown.
 * PARAMETERS : uint32_t timeMs
 * RETURNS : int8_t : always 0 for success
 */
int8_t setCautionStartTimeMs (uint32_t timeMs) {
    cautionStartTimeMs = timeMs;
    return 0;
} // end of func

/*
 * FUNCTION : checkCardAuthorization
 * DESCRIPTION : Compares a scanned UID (e.g. '1A 2B 3C 4D')
 * 	 against the database and assigns a role.
 * PARAMETERS : uint8_t *uid, uint8_t *outRole, uint8_t *outIndex
 * RETURNS : int8_t : 1 if granted, 0 if denied
 */
int8_t checkCardAuthorization (uint8_t *uid, uint8_t *outRole, uint8_t *outIndex) {
	// Cycle through the list of authorized UIDs:
    for (uint8_t i = 0; i < NUM_AUTHORIZED_CARDS; i++) {
    	// Prevent memory access violations:
		if (uid == NULL || outRole == NULL || outIndex == NULL) {
			return 0;
		}

		// Check who's tapping:
        if (memcmp(uid, authorizedUids[i], UID_HEX_BYTES) == 0) {
            *outRole = authorizedRoles[i];
            *outIndex = i; // Tell the system the user's index (i.e. who tapped the card)
            return 1;
        }
    }
    return 0;
} // end of func

/*
 * FUNCTION : handleSecurityAlertOverride
 * DESCRIPTION : Allows Security/Admin to bypass normal room occupancy limits during an Alert.
 * PARAMETERS : uint8_t userRole, uint8_t userIndex
 * RETURNS : int8_t : 1 if access actually granted, 0 if denied
 */
static int8_t handleSecurityAlertOverride (uint8_t userRole, uint8_t userIndex) {
    if (userRole == ROLE_SECURITY) {

        if (userInRoom[userIndex] == 0) {
            // 1. Security Entering to handle the intruder:
            userInRoom[userIndex] = 1;
            roomOccupancy++; /* Instead of using incrementOccupancy(), which strictly enforces MAX_ROOM_OCCUPANCY,
            					we force the variable to increment directly to bypass that limit. */

            printf("Security Entered during ALERT. Occupancy: %d. System remains in ALERT.\r\n", roomOccupancy);
        } else {
            // 2. Security Exiting after resolving the situation:
            userInRoom[userIndex] = 0;

            // 3. Reset room occupancy:
            if (roomOccupancy > 0) {
                roomOccupancy = 0; // set to 0 instead of decrementing, in case multiple security guards entered the room
            }

            // 4. Everyone left, so Arm the system again:
            if (roomOccupancy == 0) {
                setCurrentState(SYS_STATE_ARMED);
                pingEspOk();
                printf("Security resolved ALERT and exited. Room empty. System ARMED.\r\n");
            } else {
                printf("Security exited. Occupancy: %u. System remains in ALERT.\r\n", roomOccupancy);
            }
        }
        return 1;
    } // end of outermost if

    printf("Access Denied: Standard user cannot enter during ALERT.\r\n");
    return 0;
} // end of func

/*
 * FUNCTION : processStateTimers
 * DESCRIPTION : Non-blocking check for state timeouts.
 * 	Call this in main while(1) loop to transition out of Cautioned state.
 * PARAMETERS : uint32_t currentMs
 * RETURNS : void
 */
void processStateTimers (uint32_t currentMs) {
	// 1. When entering Cautioned state:
    if (getCurrentState() == SYS_STATE_CAUTIONED) {

        // Check if the state timer has expired:
        if ((currentMs - getCautionStartTimeMs()) >= CAUTION_TIMEOUT_MS) {
            resetInvalidTapCount(); // Reset the invalid taps

            // Revert to the correct state based on who is in the room:
            if (getRoomOccupancy() > 0) {
                setCurrentState(SYS_STATE_DISARMED);
            } else {
                setCurrentState(SYS_STATE_ARMED);
            }
            pingEspOk(); // system is still functioning fine. Just send a brief warning to Security.
            printf("Caution period expired. System returned to normal operation.\r\n");
        }
    } // end of outer if

    // 2. If invalid counts < max count, then the user leaves:
	if (invalidTapCount > 0 && getCurrentState() != SYS_STATE_CAUTIONED) { // a valid user might have tapped the wrong card by reflex
		if ((currentMs - lastInvalidTapTimeMs) >= INVALID_TAP_RESET_MS) {
			resetInvalidTapCount();
			printf("Invalid taps count reset due to timeout.\r\n");
		}
	} // end of outer if

    return;
} // end of func

/*
 * FUNCTION : handleAccessGranted
 * DESCRIPTION : Manages FSM state transitions based on WHO tapped.
 * PARAMETERS : uint8_t userRole, uint8_t userIndex
 * RETURNS : int8_t : 1 if access actually granted, 0 if denied
 */
int8_t handleAccessGranted (uint8_t userRole, uint8_t userIndex) {
	// 1. Handle authorization in different states:
    // 1A. If in ALERT state, handle it immediately & exit:
    if (getCurrentState() == SYS_STATE_ALERT) {
        return handleSecurityAlertOverride(userRole, userIndex); // Only special authorized users can override the ALERT state
    }

    // 1B. If in ERROR state, don't allow anyone in or out:
    if (getCurrentState() == SYS_STATE_ERROR) {
		printf("Access Denied: System is in a critical ERROR state. Security staff needs to restart the system.\r\n");
		return 0; // Return 0 so rfid_module.c knows access was denied
	}

    // 1C. If in CAUTIONED state, block all user entry & exit:
    if (getCurrentState() == SYS_STATE_CAUTIONED) {
            printf("Access Denied: System is currently locked (CAUTIONED state). Wait until timer expires.\r\n");
            return 0; // Returning 0 ensures rfid_module.c treats it as an invalid tap
        }

    // 2. Prevent Security from entering the room during normal operation:
    if (userRole == ROLE_SECURITY && userInRoom[userIndex] == 0) {
        printf("Access Denied: Security staff only authorized during active ALERT.\r\n");
        return 0;
    }

    // 3. Normal exit logic:
    if (userInRoom[userIndex] == 1) {
        userInRoom[userIndex] = 0; // reset the specific user's index
        decrementOccupancy();

        if (getRoomOccupancy() == 0) {
            setCurrentState(SYS_STATE_ARMED);
            printf("Last user exited. Room empty. System ARMED.\r\n");
        } else {
            setCurrentState(SYS_STATE_DISARMED);
            printf("User exited. Occupancy: %d. System remains DISARMED.\r\n", getRoomOccupancy());
        }
        return 1;
    }

    // 4. Normal entry logic:
    // 4A. Check if we still have capacity in the room:
    if (incrementOccupancy() == -1) {
        printf("Access Denied: Room is at MAX CAPACITY (%d).\r\n", MAX_ROOM_OCCUPANCY);
        return 0;
    }

    // 4B. User has entered, disarm the system (if not already disarmed):
    userInRoom[userIndex] = 1;
    setCurrentState(SYS_STATE_DISARMED);
    printf("User Entered. Occupancy: %d. System DISARMED.\r\n", getRoomOccupancy());
    return 1;

} // end of func

/*
 * FUNCTION : handleAccessDenied
 * DESCRIPTION : Manages invalid tap counters and triggers CAUTIONED state.
 * PARAMETERS : uint32_t currentMs
 * RETURNS : void
 */
void handleAccessDenied (uint32_t currentMs) {
    if (getCurrentState() == SYS_STATE_DISARMED || getCurrentState() == SYS_STATE_CAUTIONED) {
        incrementInvalidTapCount();
        printf("Invalid Tap! Count: %d\r\n", getInvalidTapCount());

        if (getInvalidTapCount() >= MAX_INVALID_TAP) {
            setCurrentState(SYS_STATE_CAUTIONED);
            setCautionStartTimeMs(currentMs);
            printf("CAUTION TRIGGERED: %d Invalid Taps.\r\n", getInvalidTapCount());
            pingEspCautioned();
        }
    } else {
        printf("Access Denied.\r\n");
    }
} // end of func

/*
 * FUNCTION : handleMotionAlert
 * DESCRIPTION : Processes a rapid motion event from the sensor.
 * PARAMETERS : uint16_t delta
 * RETURNS : void
 */
void handleMotionAlert (uint16_t delta) {
    // We only care about motion if the system is actively guarding an empty room:
    if (getCurrentState() == SYS_STATE_ARMED) {
        printf("--- RAPID MOTION DETECTED! Delta: %u cm ---\r\n", delta);

        setCurrentState(SYS_STATE_ALERT); // Go to ALERT state
        triggerCameraRecording(DEFAULT_REC_DURATION_SEC); // Trigger camera recording via the ESP module
    	pingEspAlert(); // tell the ESP
    }

    // If not in Armed state, exit the function.
    return;

} // end of func
