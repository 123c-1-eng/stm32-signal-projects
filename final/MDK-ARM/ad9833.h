#ifndef __AD9833_H
#define __AD9833_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f4xx_hal.h"

/* ================================================================
 *  User config: change this to match your module's crystal
 * ================================================================ */
#define AD9833_MCLK_HZ      25000000UL   /* Typical module: 25 MHz */

/* ================================================================
 *  Waveform type
 * ================================================================ */
typedef enum {
    AD9833_SINE      = 0,   /* Sine wave */
    AD9833_TRIANGLE  = 1,   /* Triangle wave */
    AD9833_SQUARE    = 2,   /* Square wave (full rate) */
    AD9833_SQUARE_D2 = 3,   /* Square wave (divided by 2) */
} AD9833_Waveform;

/* ================================================================
 *  Device handle
 * ================================================================ */
typedef struct {
    SPI_HandleTypeDef *hspi;
    GPIO_TypeDef      *fsync_port;   /* ????,??? FSYNC_GPIO_Port */
    uint16_t           fsync_pin;    /* ????,??? FSYNC_Pin        */
    uint16_t           ctrlReg;
} AD9833_t;

/* ================================================================
 *  Public API
 * ================================================================ */

/**
 * @brief  Initialize AD9833. Default: 1kHz sine, output NOT active.
 * @param  dev        Pointer to device handle
 * @param  hspi       HAL SPI handle, e.g. &hspi1
 * @param  fsync_port FSYNC GPIO port, e.g. FSYNC_GPIO_Port
 * @param  fsync_pin  FSYNC GPIO pin,  e.g. FSYNC_Pin
 */
void AD9833_Init(AD9833_t *dev,
                 SPI_HandleTypeDef *hspi,
                 GPIO_TypeDef *fsync_port,
                 uint16_t fsync_pin);

/**
 * @brief  Set output frequency for a frequency register.
 * @param  dev      Device handle pointer
 * @param  freqReg  0 = FREQ0, 1 = FREQ1
 * @param  freqHz   Target frequency in Hz (0 ~ MCLK/2)
 */
void AD9833_SetFrequency(AD9833_t *dev, uint8_t freqReg, double freqHz);

/**
 * @brief  Set output phase for a phase register.
 * @param  dev       Device handle pointer
 * @param  phaseReg  0 = PHASE0, 1 = PHASE1
 * @param  phaseDeg  Phase in degrees (0.0 ~ 360.0)
 */
void AD9833_SetPhase(AD9833_t *dev, uint8_t phaseReg, float phaseDeg);

/**
 * @brief  Set output waveform type.
 * @param  dev   Device handle pointer
 * @param  wave  AD9833_SINE / AD9833_TRIANGLE / AD9833_SQUARE / AD9833_SQUARE_D2
 */
void AD9833_SetWaveform(AD9833_t *dev, AD9833_Waveform wave);

/**
 * @brief  Select which frequency register drives the output.
 * @param  dev  Device handle pointer
 * @param  reg  0 = FREQ0, 1 = FREQ1
 */
void AD9833_SelectFreqReg(AD9833_t *dev, uint8_t reg);

/**
 * @brief  Select which phase register drives the output.
 * @param  dev  Device handle pointer
 * @param  reg  0 = PHASE0, 1 = PHASE1
 */
void AD9833_SelectPhaseReg(AD9833_t *dev, uint8_t reg);

/**
 * @brief  Enable output (clear reset and sleep bits).
 * @param  dev  Device handle pointer
 */
void AD9833_EnableOutput(AD9833_t *dev);

/**
 * @brief  Reset AD9833 (output zeroed, frequency/phase registers kept).
 * @param  dev  Device handle pointer
 */
void AD9833_Reset(AD9833_t *dev);

/**
 * @brief  Enter sleep mode (stop MCLK and DAC to save power).
 * @param  dev  Device handle pointer
 */
void AD9833_Sleep(AD9833_t *dev);

#ifdef __cplusplus
}
#endif

#endif /* __AD9833_H */