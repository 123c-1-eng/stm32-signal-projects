#ifndef __AD603_H
#define __AD603_H

#include "main.h"
#include <stdint.h>

/* Kangwei dual-AD603 VCA module, external control input driven by PA4 DAC. */
#define AD603_DAC_REF_MV              3300.0f
#define AD603_MODULE_CTRL_MIN_MV       400.0f
#define AD603_MODULE_CTRL_MAX_MV      1446.0f
#define AD603_MODULE_GAIN_MIN_DB       (-20.0f)
#define AD603_MODULE_GAIN_MAX_DB         60.0f

/* Gain-to-control mapping is piecewise calibrated in ad603.c. */

/* Four fixed ranges enabled for wide-range 50mV~10V input. */
#define AD603_AUTO_RANGE_ENABLE             1U
#define AD603_MANUAL_GAIN_DB               40.0f

typedef enum {
    AD603_FRAME_VALID = 0,
    AD603_FRAME_SETTLING = 1
} AD603_FrameState;

typedef enum {
    AD603_RANGE_VERY_HIGH_INPUT = 0,
    AD603_RANGE_HIGH_INPUT = 1,
    AD603_RANGE_MID_INPUT = 2,
    AD603_RANGE_LOW_INPUT = 3
} AD603_Range;

HAL_StatusTypeDef AD603_Init(DAC_HandleTypeDef *hdac);
HAL_StatusTypeDef AD603_SetGainDb(float gain_db);
uint8_t AD603_UpdateRange(uint16_t adc_min, uint16_t adc_max,
                          uint16_t adc_raw_min, uint16_t adc_raw_max);
AD603_FrameState AD603_BeginFrame(void);
AD603_Range AD603_GetRange(void);
float AD603_GetGainDb(void);
float AD603_GetPathGain(void);
float AD603_GetControlMv(void);
uint16_t AD603_GetDacCode(void);

#endif
