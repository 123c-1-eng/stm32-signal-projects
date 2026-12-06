#ifndef __AD9959_H
#define __AD9959_H

#include "main.h"

#define AD9959_CS_HIGH()  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_SET)
#define AD9959_CS_LOW()   HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET)

#define AD9959_PDC_HIGH() HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_SET)
#define AD9959_PDC_LOW()  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_1, GPIO_PIN_RESET)

#define AD9959_UP_HIGH()  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_SET)
#define AD9959_UP_LOW()   HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_RESET)

#define CSR_ADDR    0x00
#define FR1_ADDR    0x01
#define FR2_ADDR    0x02
#define CFR_ADDR    0x03
#define CFTW0_ADDR  0x04
#define CPOW0_ADDR  0x05

void AD9959_Init(void);
void AD9959_SetFreq(uint8_t ch, uint32_t freq);

#endif