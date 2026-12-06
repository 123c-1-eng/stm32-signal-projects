/**
 * TJC4827x543_011 淘晶驰串口屏驱动
 * 通信协议: UART, 115200bps, 每条指令以 \xff\xff\xff 结尾
 */

#ifndef __TJC_SCREEN_H
#define __TJC_SCREEN_H

#include "main.h"

void TJC_SendCmd(const char *fmt, ...);
void TJC_SetPage(uint8_t page);
void TJC_SetText(const char *widget, const char *text);
void TJC_SetNumber(const char *widget, int32_t val);
void TJC_SetFloat(const char *widget, float val, uint8_t decimal);
void TJC_Init(void);
void TJC_DisplayAll(const char *wave_type, float freq_hz,
                    float vpp_mv, float duty_pct,
                    float vrms_mv, float thd_pct);
void TJC_ShowNoSignal(void);
void TJC_SendWave(const uint16_t *adc_buf, uint16_t len,
                  float freq_hz, uint32_t sample_rate_hz);

#endif
