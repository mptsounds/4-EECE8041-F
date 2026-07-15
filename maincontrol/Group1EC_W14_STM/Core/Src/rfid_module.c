/*
 * rfid_module.c
 *
 * Created on: Feb 26, 2026
 *      Author: Capstone Group 1
 */

/* Includes: */
#include <stdio.h>

#include "rfid_module.h"
#include "main.h"			// Needed for CubeMX pin definitions
#include "spi.h"			// Needed to access hspi2
#include "rc522.h"			// RFID reader's library

#include "oled_module.h"	// to print messages to OLED
#include "system_states.h"	// Finite State Machine (FSM)


/* Private Defines (only used within this module): */
// UID-related:
#define RC522_MAX_UID_LEN 10	/* NOTE: Sized to 10 to satisfy rc522.h API (which strictly demands a 10-byte array to work with all RFID card types. Our card type only uses the first few bytes (limited by UID_HEX_BYTES in system_states.h) */
// NOTE: card UIDs have been moved to system_states.c

// Pinging & debouncing:
#define ANTENNA_PING_MS 100		// Every fixed interval, the RFID reader needs to emit a magnetic field to see if a passive card is nearby.
#define TAP_DEBOUNCE_MS	1000	// to prevent the user from spamming their card taps

// Additional Register Definitions (different from what's currently in rc522.c):
#define COM_IRQ_REG  0x04 /* also defined in rc522.c, but redefined here to reduce confusion.
								WRITE to this register to reset IRQ AFTER card is tapped (to prepare for next tap) */
#define COM_IEN_REG  0x02 /* Interrupt Enable - WRITE to this register to tell the chip WHICH events are allowed to pull the IRQ pin LOW
								(e.g. when card detected) */
#define DIV_IRQ_REG  0x05 /* Divisor Interrupt Request - Holds flags for secondary background tasks (e.g. when the chip finishes calculating a CRC 								error check.) */
	/* NOTE: a CRC is an extra number (calculated by some math) added to the data the RC522 reader sends to the RFID card.
	 * When the card receives the message, it does the exact same math.
	 * If the card's math matches the CRC number, it knows the message is perfect.
	 * If the numbers don't match, it knows the data got corrupted by electrical noise or radio interference, and it throws the message away.*/
#define VERSION_REG  0x37 /* Version - A read-only register that returns the hardware version of the RC522 chip to indicate it hasn't malfunctioned. 								(usually returns 0x00 if it malfunctioned REGARDLESS of whether IRQ is enabled) */


/* Local Variables: */
static RC522_Handle_t rc522; // linked to struc in rc522.h
static volatile uint8_t rfidIrqFlag = 0; // ISR flag, '=1' when card is tapped. Volatile var, but 'static' keeps it local to rfid_module.c only
static volatile uint8_t rfidModeEnabled = 0; // Allow RFID module to run or not. Should always be '=1' once whole system's been initialized
static uint32_t lastRfidTick = 0;


/* Functions: */
/*
 * FUNCTION : writeRc522Reg
 * DESCRIPTION : Sends a 1-byte value to a specific RC522 register via SPI.
 * PARAMETERS :
 * uint8_t reg : The target register address
 * uint8_t val : The data payload to write
 * RETURNS : void
 */
static void writeRc522Reg (uint8_t reg, uint8_t val) {
    uint8_t addr = (reg << 1) & 0x7E;
    uint8_t data[2] = {addr, val};

    HAL_GPIO_WritePin(RC522_CS_GPIO_Port, RC522_CS_Pin, GPIO_PIN_RESET);
    HAL_SPI_Transmit(&hspi2, data, 2, HAL_MAX_DELAY);
    HAL_GPIO_WritePin(RC522_CS_GPIO_Port, RC522_CS_Pin, GPIO_PIN_SET);

    return;
} // end of func

/*
 * FUNCTION : readRc522Reg
 * DESCRIPTION : Reads a 1-byte value from a specific RC522 register via SPI.
 * PARAMETERS :
 * uint8_t reg : The target register address to read
 * RETURNS : uint8_t : The data returned from the RC522
 */
static uint8_t readRc522Reg (uint8_t reg) {
    uint8_t addr = ((reg << 1) & 0x7E) | 0x80;
    uint8_t tx[2] = {addr, 0x00};
    uint8_t rx[2] = {0};

    HAL_GPIO_WritePin(RC522_CS_GPIO_Port, RC522_CS_Pin, GPIO_PIN_RESET);
    HAL_SPI_TransmitReceive(&hspi2, tx, rx, 2, HAL_MAX_DELAY);
    HAL_GPIO_WritePin(RC522_CS_GPIO_Port, RC522_CS_Pin, GPIO_PIN_SET);

    return rx[1];
} // end of func

/*
 * FUNCTION : clearRc522Interrupts
 * DESCRIPTION : Clears the internal hardware interrupt registers on the RC522 chip (so ISR hardware can detect the next tap).
 * PARAMETERS : void
 * RETURNS : void
 */
static void clearRc522Interrupts (void) {
    writeRc522Reg(COM_IRQ_REG, 0x7F);
    writeRc522Reg(DIV_IRQ_REG, 0x7F);
    return;
} // end of func

/*
 * FUNCTION : enableRc522IrqOutput
 * DESCRIPTION : Configures the RC522 to drive the IRQ pin LOW on events (for init function)
 * PARAMETERS : void
 * RETURNS : void
 */
static void enableRc522IrqOutput (void) {
    writeRc522Reg(COM_IEN_REG, 0xB0);
    clearRc522Interrupts();
    return;
} // end of func

/*
 * FUNCTION : initRfid
 * DESCRIPTION : Initializes SPI interface, resets the module, and configures the IRQ pin.
 * PARAMETERS : void
 * RETURNS : void
 */
void initRfid (void) {
	// Configure the pins & which SPI:
    rc522.hspi = &hspi2;
    rc522.cs_port = RC522_CS_GPIO_Port;
    rc522.cs_pin = RC522_CS_Pin;
    rc522.rst_port = RC522_RST_GPIO_Port;
    rc522.rst_pin = RC522_RST_Pin;

    RC522_Init(&rc522);
    enableRc522IrqOutput();

    return;
} // end of func

/*
 * FUNCTION : enableRfidMode
 * DESCRIPTION : Enables the state machine variable to allow RFID scanning (for use after initRfid() ).
 * PARAMETERS : void
 * RETURNS : void
 */
void enableRfidMode (void) {
    rfidModeEnabled = 1;
    rfidIrqFlag = 0;
    clearRc522Interrupts();
    return;
} // end of func

/*
 * FUNCTION : disableRfidMode
 * DESCRIPTION : Disables the state machine variable to ignore RFID scans.
 * PARAMETERS : void
 * RETURNS : void
 */
void disableRfidMode (void) {
    rfidModeEnabled = 0;
    rfidIrqFlag = 0;
    return;
} // end of func

/*
 * FUNCTION : rfidExtiHandler
 * DESCRIPTION : ISR callback. Sets a volatile flag. Exits immediately.
 * PARAMETERS :
 * uint16_t GPIO_Pin : The pin that triggered the external interrupt
 * RETURNS : void
 */
void rfidExtiHandler (uint16_t GPIO_Pin) {
    if ((GPIO_Pin == RC522_IRQ_Pin) && (rfidModeEnabled == 1)) {
        rfidIrqFlag = 1;
    }
    return;
} // end of func

/*
 * FUNCTION : rfidProcessTask
 * DESCRIPTION : Hardware polling task. Reads RC522 and delegates FSM logic.
 *  - Pings the antenna periodically.
 *  - If a card is present, the RC522 triggers a hardware interrupt.
 *  - This task waits for that interrupt flag (or yield the CPU) before acting further.
 *  - Delegates FSM logic based on helper functions.
 * PARAMETERS : void
 * RETURNS : int8_t : 0 on success, -1 on hardware failure
 */
int8_t rfidProcessTask (void) {
    // 1. If module is disabled, yield CPU immediately:
    if (!rfidModeEnabled) {
        return -1; // there's rarely any situation where this is possible except a hardware or logic error
    }

	// 2. Ping the antenna periodically so it wakes up:
	/* NOTE: Every fixed interval, emit a magnetic field to see if a passive card is nearby.
		If a card is there, it replies, and the RC522 hardware will pull the IRQ pin LOW. */
    if ((HAL_GetTick() - lastRfidTick) >= ANTENNA_PING_MS) {
        lastRfidTick = HAL_GetTick();
        RC522_IsCardPresent(&rc522);
    }

    // 3. CPU Yield: If no interrupt fired, stop here and free the CPU:
    if (!rfidIrqFlag) {
        return 0;
    }

    /* --- EVERYTHING BELOW THIS LINE ONLY HAPPENS IF THE INTERRUPT FIRED --- */

    // 4. Acknowledge and reset the hardware interrupt pin:
    rfidIrqFlag = 0;
    clearRc522Interrupts();

    // Simple Software Debounce: Prevent 1 card tap from being read twice rapidly:
    static uint32_t lastValidTapTick = 0;
    if ((HAL_GetTick() - lastValidTapTick) < TAP_DEBOUNCE_MS) {
        return 0; // non-blocking
    }

    // 5. Read the card's specific UID:
    uint8_t uid[RC522_MAX_UID_LEN];
    uint8_t uidLen = 0;
    if (RC522_ReadUID(&rc522, uid, &uidLen) == 0) { // If it equals 0, it's likely just a misread, NOT a hardware crash.
        return 0; // Yield the CPU immediately so we can ping the antenna again
    }

    lastValidTapTick = HAL_GetTick(); // ONLY stop consecutive taps (through simple debounce) if we actually successfully read a UID first

    printf("\r\n===\r\nHardware IRQ Fired! Card Tapped!\r\n");
    printf("UID: %02X %02X %02X %02X\r\n", uid[0], uid[1], uid[2], uid[3]);

    // 6. Check if card owner has permission to change system state:
    uint8_t userRole = ROLE_USER;
    uint8_t userIndex = 0; // distinguish this authorized user from others who enter the room later

    // Pass userIndex into the checker function:
	int8_t validCard = checkCardAuthorization(uid, &userRole, &userIndex);

    // 7. FSM Logic Delegation:
    uint8_t finalAccessGranted = 0;

    // 7A. Ask the FSM if this specific card is allowed to do anything right now:
	if (validCard == 1) {
		finalAccessGranted = handleAccessGranted(userRole, userIndex);
	}

	// 7B; Process the final decision:
	if (finalAccessGranted == 1) {
		// Access was completely successful. Ignore any previous accidental taps:
		resetInvalidTapCount();
	} else {
		// Access was denied for ANY reason (unregistered, full capacity, security lockout, etc.):
		handleAccessDenied(HAL_GetTick()); // get timestamp for timeout
	}

    // 8. Update Display Manager:
    char oledUidStr[OLED_UID_STR_SIZE];
    snprintf(oledUidStr, sizeof(oledUidStr), "UID: %02X%02X%02X%02X", uid[0], uid[1], uid[2], uid[3]);

    displayAccessStatus(oledUidStr, finalAccessGranted);

    return 0; // Success
} // end of func

/*
 * FUNCTION : checkRfidHealth
 * DESCRIPTION : Check if RFID module is alive via Version Reg
 * PARAMETERS : void
 * RETURNS : int8_t : 0 on success, -1 on failure
 */
int8_t checkRfidHealth (void) {
    uint8_t version = readRc522Reg(VERSION_REG);
    /* 0x00 means disconnected MISO (module likely unplugged). 0xFF means damaged/shorted bus. */
    if (version == 0x00 || version == 0xFF) {
        return -1; // DEAD
    }
    return 0; // ALIVE
} // end of func
