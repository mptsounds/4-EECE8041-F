/*
 * esp_module.h
 *
 * Created on: Feb 26, 2026
 * Author: Capstone Group 1
 */

#ifndef INC_ESP_MODULE_H_
#define INC_ESP_MODULE_H_

#include "stm32f4xx_hal.h"

// Function prototypes
void initEspInterrupt(void);
void espUartRxHandler(UART_HandleTypeDef *huart);
int8_t runEspTask(void);
void triggerCameraRecording(uint8_t sec);
void pingEspHealth(void);
void pingEspError(void);
void pingEspAlert(void);
void pingEspOk(void);
void pingEspCautioned(void);

#endif /* INC_ESP_MODULE_H_ */
