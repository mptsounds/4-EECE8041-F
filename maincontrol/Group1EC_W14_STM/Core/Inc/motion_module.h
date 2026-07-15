/*
 * motion_module.h
 *
 * Created on: Feb 26, 2026
 * Author: Capstone Group 1
 */

#ifndef INC_MOTION_MODULE_H_
#define INC_MOTION_MODULE_H_

#include "stm32f4xx_hal.h"

// Function prototypes:
void initMotionInterrupt(void);
void motionUartRxHandler(UART_HandleTypeDef *huart);
int8_t runMotionTask(void);
int8_t checkRfidHealth(void);

#endif /* INC_MOTION_MODULE_H_ */
