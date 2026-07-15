/*
 * rfid_module.h
 *
 *  Created on: Feb 26, 2026
 *      Author: Capstone Group 1
 */

#ifndef INC_RFID_MODULE_H_
#define INC_RFID_MODULE_H_

#include "stm32f4xx_hal.h"
#include "rc522.h"

// Function prototypes:
void initRfid(void);
void enableRfidMode(void);
void disableRfidMode(void);
void rfidExtiHandler(uint16_t GPIO_Pin);
int8_t rfidProcessTask(void);

#endif /* INC_RFID_MODULE_H_ */
