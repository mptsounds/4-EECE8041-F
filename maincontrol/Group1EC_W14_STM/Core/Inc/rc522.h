#ifndef __RC522_H
#define __RC522_H

#include "stm32f4xx_hal.h"
#include <stdint.h>

typedef struct
{
    SPI_HandleTypeDef *hspi;
    GPIO_TypeDef *cs_port;
    uint16_t cs_pin;
    GPIO_TypeDef *rst_port;
    uint16_t rst_pin;
} RC522_Handle_t;

void RC522_Init(RC522_Handle_t *dev);
uint8_t RC522_IsCardPresent(RC522_Handle_t *dev);
uint8_t RC522_ReadUID(RC522_Handle_t *dev, uint8_t uid[10], uint8_t *uid_len);

#endif