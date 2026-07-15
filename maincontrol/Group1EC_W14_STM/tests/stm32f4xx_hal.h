#ifndef MOCK_STM32_HAL_H
#define MOCK_STM32_HAL_H

#include <stdint.h>
// This is a dummy file. 
// It tricks the PC compiler into succeeding when our modules say #include "stm32f4xx_hal.h"

/* --- 1. DUMMY HARDWARE HANDLES --- */
typedef struct { 
    void *Instance; // Added Instance pointer for USART checks
} UART_HandleTypeDef;typedef struct { int dummy; } SPI_HandleTypeDef;
typedef struct { int dummy; } I2C_HandleTypeDef;
typedef struct { int dummy; } GPIO_TypeDef;
typedef struct { void *Instance; } TIM_HandleTypeDef;

// Dummy Hardware Memory Addresses
#define USART1 ((void *)0x1000)
#define USART2 ((void *)0x2000)
#define USART6 ((void *)0x6000)
#define TIM3  ((void *)0xB000)

/* --- 2. COMMON HAL MACROS --- */
#define HAL_MAX_DELAY 0xFFFFFFFFU

// Dummy GPIO Ports
#define GPIOA ((GPIO_TypeDef *)0x00000000)
#define GPIOB ((GPIO_TypeDef *)0x00000000)
#define GPIOC ((GPIO_TypeDef *)0x00000000)

// Dummy Pin States
typedef enum {
  GPIO_PIN_RESET = 0U,
  GPIO_PIN_SET
} GPIO_PinState;

// Dummy Pin Numbers
#define GPIO_PIN_0   ((uint16_t)0x0001)
#define GPIO_PIN_6   ((uint16_t)0x0040)
#define GPIO_PIN_7   ((uint16_t)0x0080)
#define GPIO_PIN_13  ((uint16_t)0x2000)
#define GPIO_PIN_All ((uint16_t)0xFFFF)

/* --- 3. MOCK HAL FUNCTIONS --- */
// Time
uint32_t HAL_GetTick(void);
void HAL_Delay(uint32_t Delay);

// GPIO
void HAL_GPIO_WritePin(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin, GPIO_PinState PinState);
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef* GPIOx, uint16_t GPIO_Pin);

// UART
int HAL_UART_Transmit(UART_HandleTypeDef *huart, const uint8_t *pData, uint16_t Size, uint32_t Timeout);
int HAL_UART_Receive(UART_HandleTypeDef *huart, uint8_t *pData, uint16_t Size, uint32_t Timeout);
int HAL_UART_Receive_IT(UART_HandleTypeDef *huart, uint8_t *pData, uint16_t Size);

// SPI
int HAL_SPI_Transmit(SPI_HandleTypeDef *hspi, const uint8_t *pData, uint16_t Size, uint32_t Timeout);
int HAL_SPI_TransmitReceive(SPI_HandleTypeDef *hspi, const uint8_t *pTxData, uint8_t *pRxData, uint16_t Size, uint32_t Timeout);

/* --- 4. EXTERN HARDWARE VARIABLES --- */
// These trick the compiler into thinking your huart and hspi variables exist
extern UART_HandleTypeDef huart1;
extern UART_HandleTypeDef huart6;
extern SPI_HandleTypeDef hspi2;


#endif // MOCK_STM32_HAL_H