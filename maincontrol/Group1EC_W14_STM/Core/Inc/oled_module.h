/*
 * oled_module.h
 *
 *  Created on: Feb 26, 2026
 *      Author: Capstone Group 1
 *	NOTE - OLED is being controlled by 2 modules:
 *	- rfid_module.c calls displayAccessStatus() for card-specific feedback.
 *	- system_states.c calls displaySystemAlert() for global FSM events.
 */

#ifndef INC_OLED_MODULE_H_
#define INC_OLED_MODULE_H_

/* Includes: */
#include "stm32f4xx_hal.h"

#include "ssd1331.h"
#include "fonts.h"

#include "system_states.h"


/* Defines that dictate global system behavior: */
// OLED Text Layout Definitions (Starting Y-pixels for FONT_1206)
#define OLED_LINE1 0
#define OLED_LINE2 16
#define OLED_LINE3 32
#define OLED_LINE4 48


/* Function declarations: */
void runOledTest (void);
void displayAccessStatus(const char *uidStr, uint8_t accessGranted);
void displaySystemAlert(const char *line3, const char *line4, uint16_t color);
void updateOledSystemState(enum SystemStates state);


#endif /* INC_OLED_MODULE_H_ */
