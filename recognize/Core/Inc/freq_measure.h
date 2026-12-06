/**
 * 频率测量模块 —— 基于 TIM2 输入捕获
 */

#ifndef __FREQ_MEASURE_H
#define __FREQ_MEASURE_H

#include "main.h"

#define FREQ_CAPTURE_CYCLES  8

void  FreqMeasure_Init(TIM_HandleTypeDef *htim);
float FreqMeasure_GetHz(void);
void  FreqMeasure_IC_Callback(TIM_HandleTypeDef *htim);
void  FreqMeasure_Overflow_Callback(TIM_HandleTypeDef *htim);

#endif
