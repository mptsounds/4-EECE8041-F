/*
 * system_states.h
 *
 *  Created on: Apr 18, 2026
 *      Author: Capstone Group 1
 *
 * NOTE: This module was configured to handle all higher-level state transition
 * 	logics EXCEPT the ERROR state (handled by health_monitor.c/.h module).
 * 	To change hardware behavior, go to the corresponding function(s) in the
 * 	hardware module.
 *
 * KNOWN SYSTEM LOGIC & HARDWARE LIMITATIONS:
 * 1. Physical time lag (due to no door open/lock logic):
 * 	- There is a KNOWN PHYSICAL TIME LAG between an authorized user tapping
 * 		to exit (occupancy hits 0, system ARMED) and the user physically
 * 		walking out the door. Without a physical door sensor, the motion
 * 		sensor may catch the exiting user.
 * 	- Resolving this lag is out of scope for this project. For demo purposes,
 * 		the motion sensor is simply placed out of range of the exit path.
 * 	- For future implementations, an "Exit Delay" (a 30-second countdown beep)
 * 		can be added, combined with open/close status from physical door reed switches.
 * 2. User not going inside after tapping a card:
 * 	- A user can their card to Enter, but walks away without opening the door
 * 		(e.g. to take a phone call).
 * 	- When they return some time later and tap again to enter, the FSM "thinks"
 * 		they are Exiting, decreases the occupancy, and arms the alarm while
 * 		leaving them stranded outside.
 * 	- For future implementations, it's best to a physical door sensor (reed switch)
 * 		or an inside "Exit Button," which are out of scope for this project.
 * 3. NOT allowing users to EXIT when there's a problem (States: CAUTIONED, ALERT & ERROR):
 * 	- Under this project's scope, we assume that in case of a fire or natural disaster,
 * 		if the RFID reader or other parts of the system partially fail in an unexpected
 * 		or untested way, users can still safely EXIT the room by smashing an emergency
 * 		"Break Glass & Press to Exit" physical button in the room, which is NOT part of
 * 		our system.
 * 	- Because these buttons typically already have separate built-in alerts to the building's
 * 		security personnel, our system can safely prevent all card access during states
 * 		where a user's safety may be at risk if they enter/exit the room.
 *
 * NOTES ON ERROR STATE RECOVERY (PHYSICAL OVERRIDE):
 * 	- NO RFID card can override the SYS_STATE_ERROR condition.
 * 	- Only the building's system admin / maintenance staff should have the
 * 		authorization to override this state (Out of scope for this project).
 * 	- For demo purpose, we assume regular Security staffs hold a physical key
 * 		to access an external switch that restarts the STM32 (i.e. its onboard
 * 		RESET button) to recover the system WITHOUT breaching the tamper-proof
 * 		enclosure. They also have access to on/off power switches.
 */

/*
 * =========================================================================
 * EMBEDGUARD STATE MACHINE
 * =========================================================================
 * * +------------------------------------+
 * |  SYSTEM RESTARTED / HEALTH CHECK   |
 * +------------------------------------+
 * |
 * v
 * +-----------------------------------------------------------------------+
 * |                                                                       |
 * |                 +--------------------+                                |
 * +---------------- |       ARMED        | <----------+                   |
 * |  (Invalid Tap:  |  (Occupancy == 0)  |            |                   |
 * |   Stay ARMED)   +--------------------+            |                   |
 * |                    |               |              |                   |
 * |      (Rapid Motion)|               | (Any Valid   | (Any Valid Tap:   |
 * |                    v               |   Tap)       |  Occupancy hits 0)|
 * |             +------------+         |              |                   |
 * |             |   ALERT    |         v              |                   |
 * |             |            |      +--------------------+   (n Invalid   |
 * |             +------------+      |      DISARMED      |    Taps)       |
 * |                    |            |  (Occupancy > 0)   | --------+      |
 * |                    |            +--------------------+         |      |
 * |     (Security's    |               | ^            ^            v      |
 * |      Tap Only)     |   (Valid Tap: | |            |     +-----------+ |
 * |                    |  Occupancy>0) +-+            |     | CAUTIONED | |
 * |                    +------------------------------+     +-----------+ |
 * |                                   | (Timer Expire)            |       |
 * |                                   +---------------------------+       |
 * |                                                                       |
 * +-----------------------------------------------------------------------+
 * |
 * * ANY STATE jumps to [ ERROR ] if a hardware fault occurs.
 * =========================================================================
 */

#ifndef INC_SYSTEM_STATES_H_
#define INC_SYSTEM_STATES_H_


/* Defines that dictate global system behavior: */
// User roles:
#define ROLE_USER  0	// Standard users. Can inc/dec occupancy with each card tap. Cannot reset ALERT state.
#define ROLE_SECURITY 1	// Security staff. Can enter during ALERT to DISARM. Cannot reset ERROR via software.

// Room occupancy params:
#define MAX_ROOM_OCCUPANCY 2 // Maximum no. of authorized users allowed in the room EXCLUDING the Security staff.

// Caution state:
#define MAX_INVALID_TAP 3 // Maximum no. of invalid taps needed to trigger Cautioned state.
#define INVALID_TAP_RESET_MS 5000 // reset cooldown in case someone realizes they tapped the wrong card a few times by accident
#define CAUTION_TIMEOUT_MS 10000 // system returns to Disarmed after timeout

// Alert state:
#define DEFAULT_REC_DURATION_SEC 10 // default duration of camera recording during alert state

// UID-related:
#define NUM_AUTHORIZED_CARDS 3	// Max 255. If you want to exceed this limit, update this number, size of UID array, role array & userIndex
#define UID_HEX_BYTES 4			// No. of hex values avail for card format. Our current UID format is 4-byte e.g. '1A 2B 3C 4D'
#define OLED_UID_STR_SIZE 32	// Default string buffer for printing the RFID Card UID on the OLED (e.g. card UID or "Granted/Denied"). Dependent on how long UID_HEX_BYTES is.


/* System State Definitions: */
enum SystemStates
{
    SYS_STATE_RESTARTED,    // Boot up / Peripherals initializing
    SYS_STATE_ARMED,        // Room empty (Occupancy = 0), monitoring motion
    SYS_STATE_DISARMED,     // Room occupied (Occupancy > 0), motion ignored
    SYS_STATE_CAUTIONED,    // n invalid taps occurred, active for pre-defined duration (based on non-blocking timer)
    SYS_STATE_ALERT,        // Motion detected while ARMED, system locked down
    SYS_STATE_ERROR,		// Hardware fault detected, infinite loop / halt
};


/* Function declarations: */
// State Management:
enum SystemStates getCurrentState(void);
int8_t setCurrentState(enum SystemStates newState);

// Occupancy Tracking:
uint8_t getRoomOccupancy(void);
int8_t incrementOccupancy(void);
int8_t decrementOccupancy(void);

// Invalid Tap Tracking (for Cautioned state):
uint8_t getInvalidTapCount(void);
int8_t incrementInvalidTapCount(void);
int8_t resetInvalidTapCount(void);

// Timer Management (for Cautioned state):
uint32_t getCautionStartTimeMs(void);
int8_t setCautionStartTimeMs(uint32_t timeMs);
void processStateTimers(uint32_t currentMs);

// Access Authorization Logic:
int8_t checkCardAuthorization(uint8_t *uid, uint8_t *outRole, uint8_t *outIndex);
int8_t handleAccessGranted(uint8_t userRole, uint8_t userIndex);
void handleAccessDenied(uint32_t currentMs);

// Alert state:
void handleMotionAlert(uint16_t delta);


#endif /* INC_SYSTEM_STATES_H_ */
