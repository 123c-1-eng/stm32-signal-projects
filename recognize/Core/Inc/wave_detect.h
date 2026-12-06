/**
 * 波形识别与参数测量 —— 核心算法模块
 */

#ifndef __WAVE_DETECT_H
#define __WAVE_DETECT_H

#include "main.h"
#include <stdint.h>

typedef enum {
    WAVE_SIN = 0,
    WAVE_TRI = 1,
    WAVE_RECT = 2,
    WAVE_SAW = 3,
    WAVE_TRAP = 4,
    WAVE_PULSE = 5,
    WAVE_UNKNOWN = 6
} WaveType;

typedef struct {
    WaveType type;
    char     type_str[16];
    float    freq_hz;
    float    vpp_mv;
    float    duty_pct;
    float    vrms_mv;
    float    thd_pct;
    float    vdc_mv;
    float    crest_factor;
    uint32_t timestamp;
} MeasureResult;

void WaveDetect_Init(uint16_t adc_ref_mv);
int  WaveDetect_Analyze(const uint16_t *adc_buf, uint16_t buf_len,
                        uint32_t sample_rate_hz, MeasureResult *result);
const char *WaveDetect_TypeStr(WaveType type);
void WaveDetect_SetGain(float gain_linear);
float WaveDetect_GetGain(void);

/* 调试用: 分类器内部值 */
extern volatile float g_dbg_crest;
extern volatile float g_dbg_form;
extern volatile float g_dbg_top;
extern volatile float g_dbg_asym;
extern volatile int   g_dbg_debug1;
extern volatile uint16_t g_dbg_adc_trim_low;
extern volatile uint16_t g_dbg_adc_trim_high;

#endif
