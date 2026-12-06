/*
 * ad9833.h
 */

#ifndef INC_AD9833_H_
#define INC_AD9833_H_

#include "main.h" // ?? main.h ??? HAL ???? GPIO ??

// AD9833 ?????
#define AD9833_REG_CMD      (0 << 14)
#define AD9833_REG_FREQ0    (1 << 14)
#define AD9833_REG_FREQ1    (2 << 14)
#define AD9833_REG_PHASE0   (6 << 13)
#define AD9833_REG_PHASE1   (7 << 13)

// ????????
#define AD9833_B28          (1 << 13) // 28????????
#define AD9833_HLB          (1 << 12) // ?/? 14???
#define AD9833_FSELECT      (1 << 11) // ??????? (0=FREQ0, 1=FREQ1)
#define AD9833_PSELECT      (1 << 10) // ??????? (0=PHASE0, 1=PHASE1)
#define AD9833_RESET        (1 << 8)  // ??
#define AD9833_SLEEP1       (1 << 7)  // ??????
#define AD9833_SLEEP12      (1 << 6)  // DAC??
#define AD9833_OPBITEN      (1 << 5)  // ??????
#define AD9833_DIV2         (1 << 3)  // ??????
#define AD9833_MODE         (1 << 1)  // ???? (0=??/??, 1=??)

// ??????
typedef enum {
    AD9833_WAVE_SINE = 0,
    AD9833_WAVE_TRIANGLE,
    AD9833_WAVE_SQUARE,
    AD9833_WAVE_SQUARE_DIV2
} AD9833_Waveform_t;

// ????
void AD9833_Init(SPI_HandleTypeDef *hspi);
void AD9833_SetFrequency(uint32_t freq_hz);
void AD9833_SetWaveform(AD9833_Waveform_t wave);
void AD9833_OutputEnable(uint8_t enable);

#endif /* INC_AD9833_H_ */
