#ifndef __GOERTZEL_H
#define __GOERTZEL_H

#include <stdint.h>
#include <math.h>
#include "config.h"

extern volatile float DEBUG_tri_ratio3_a;
extern volatile float DEBUG_tri_ratio5_a;
extern volatile float DEBUG_tri_ratio3_b;
extern volatile float DEBUG_tri_ratio5_b;

// Goertzel算法结果
typedef struct {
    float magnitude;    // 幅度
    float phase;        // 相位（度）
    uint32_t frequency; // 检测到的频率
    uint8_t valid;      // 检测是否有效
} Goertzel_Result_t;

// 函数声明
void Goertzel_Init(void);
Goertzel_Result_t Goertzel_Detect(uint16_t *samples, uint32_t sample_count, uint32_t sample_rate, uint32_t target_freq);
void Goertzel_FindPeaks(uint16_t *samples, uint32_t sample_count, uint32_t sample_rate,
                        uint32_t *freq_a, uint32_t *freq_b, float *mag_a, float *mag_b);
void Goertzel_FindSignals(uint16_t *samples, uint32_t sample_count, uint32_t sample_rate,
                          uint32_t *freq_a, uint32_t *freq_b, float *mag_a, float *mag_b,
                          uint8_t *waveform_a, uint8_t *waveform_b);
float Goertzel_GetPhase(uint16_t *samples, uint32_t sample_count, uint32_t sample_rate, uint32_t target_freq);

#endif
