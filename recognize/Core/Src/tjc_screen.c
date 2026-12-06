/**
 * TJC4827x543_011 淘晶驰串口屏驱动实现
 */

#include "tjc_screen.h"
#include <stdio.h>
#include <stdarg.h>

extern UART_HandleTypeDef huart2;
#define TJC_UART  huart2

static char tjc_buf[128];

void TJC_SendCmd(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int len = vsnprintf(tjc_buf, sizeof(tjc_buf) - 3, fmt, args);
    va_end(args);

    if (len < 0) return;
    if (len > (int)sizeof(tjc_buf) - 4) len = sizeof(tjc_buf) - 4;
    tjc_buf[len]     = 0xFF;
    tjc_buf[len + 1] = 0xFF;
    tjc_buf[len + 2] = 0xFF;

    HAL_UART_Transmit(&TJC_UART, (uint8_t *)tjc_buf, len + 3, 100);
}

void TJC_SetPage(uint8_t page)
{
    TJC_SendCmd("page %d", page);
    HAL_Delay(100);
}

void TJC_SetText(const char *widget, const char *text)
{
    TJC_SendCmd("%s.txt=\"%s\"", widget, text);
}

void TJC_Init(void)
{
    HAL_Delay(500);
    TJC_SetPage(0);
    HAL_Delay(200);
    TJC_SetText("t0", "SYS READY");
    TJC_SetText("t1", "--- Hz");
    TJC_SetText("t2", "--- V");
    TJC_SetText("t3", "---");
    TJC_SetText("t4", "--- Vmax");
    TJC_SetText("t5", "--- Vmin");
    TJC_SetText("t6", "--- Vrms");
    TJC_SetText("t7", "--- THD");
}

void TJC_DisplayAll(const char *wave_type, float freq_hz,
                    float vpp_mv, float duty_pct,
                    float vrms_mv, float thd_pct)
{
    char buf[48];
    float vmax_mv = vpp_mv * 0.5f;
    float vmin_mv = -vmax_mv;

    /* t0: 波形类型 */
    snprintf(buf, sizeof(buf), "WAVE=%s", wave_type);
    TJC_SendCmd("t0.txt=\"%s\"", buf);

    /* t1: 频率 */
    if (freq_hz >= 1000.0f)
        snprintf(buf, sizeof(buf), "f=%.2f kHz", freq_hz / 1000.0f);
    else
        snprintf(buf, sizeof(buf), "f=%.1f Hz", freq_hz);
    TJC_SendCmd("t1.txt=\"%s\"", buf);

    /* t2: Vpp */
    if (vpp_mv >= 1000.0f)
        snprintf(buf, sizeof(buf), "Vpp=%.2f V", vpp_mv / 1000.0f);
    else
        snprintf(buf, sizeof(buf), "Vpp=%.1f mV", vpp_mv);
    TJC_SendCmd("t2.txt=\"%s\"", buf);

    /* t3: 占空比 */
    if (duty_pct > 0.1f)
        snprintf(buf, sizeof(buf), "D=%.1f %%", duty_pct);
    else
        snprintf(buf, sizeof(buf), "D=---");
    TJC_SendCmd("t3.txt=\"%s\"", buf);

    /* t4: Vmax */
    if (vmax_mv >= 1000.0f)
        snprintf(buf, sizeof(buf), "Vmax=%.2f V", vmax_mv / 1000.0f);
    else
        snprintf(buf, sizeof(buf), "Vmax=%.1f mV", vmax_mv);
    TJC_SendCmd("t4.txt=\"%s\"", buf);

    /* t5: Vmin */
    if (vmin_mv <= -1000.0f)
        snprintf(buf, sizeof(buf), "Vmin=%.2f V", vmin_mv / 1000.0f);
    else
        snprintf(buf, sizeof(buf), "Vmin=%.1f mV", vmin_mv);
    TJC_SendCmd("t5.txt=\"%s\"", buf);

    /* t6: Vrms */
    if (vrms_mv >= 1000.0f)
        snprintf(buf, sizeof(buf), "Vrms=%.2f V", vrms_mv / 1000.0f);
    else if (vrms_mv > 0.1f)
        snprintf(buf, sizeof(buf), "Vrms=%.1f mV", vrms_mv);
    else
        snprintf(buf, sizeof(buf), "Vrms=---");
    TJC_SendCmd("t6.txt=\"%s\"", buf);

    /* t7: THD */
    if (thd_pct > 0.05f)
        snprintf(buf, sizeof(buf), "THD=%.1f%%", thd_pct);
    else
        snprintf(buf, sizeof(buf), "THD=---");
    TJC_SendCmd("t7.txt=\"%s\"", buf);
}

void TJC_ShowNoSignal(void)
{
    TJC_SetText("t0", "NO SIGNAL");
    TJC_SetText("t1", "--- Hz");
    TJC_SetText("t2", "--- V");
    TJC_SetText("t3", "NO DET");
    TJC_SetText("t4", "---");
    TJC_SetText("t5", "---");
    TJC_SetText("t6", "---");
    TJC_SetText("t7", "---");
}

void TJC_SendWave(const uint16_t *adc_buf, uint16_t len,
                  float freq_hz, uint32_t sample_rate_hz)
{
    uint8_t data[128];
    uint32_t window_len = len;
    uint32_t start = 0U;
    uint32_t index;
    uint16_t minimum = 4095U;
    uint16_t maximum = 0U;

    if (freq_hz > 0.5f && sample_rate_hz > 0U) {
        uint32_t two_period_samples =
            (uint32_t)(2.0f * (float)sample_rate_hz / freq_hz + 0.5f) + 1U;
        if (two_period_samples >= 2U && two_period_samples < window_len)
            window_len = two_period_samples;
    }
    start = ((uint32_t)len - window_len) / 2U;

    for (index = 0U; index < (uint32_t)len; index++) {
        if (adc_buf[index] < minimum) minimum = adc_buf[index];
        if (adc_buf[index] > maximum) maximum = adc_buf[index];
    }
    if (maximum - minimum >= 8U) {
        uint16_t middle = (uint16_t)(((uint32_t)minimum + maximum) / 2U);
        uint16_t hysteresis = (uint16_t)((maximum - minimum) / 20U);
        uint16_t low = middle - hysteresis;
        uint16_t high = middle + hysteresis;
        uint32_t max_start = (window_len < (uint32_t)len) ?
                             (uint32_t)len - window_len : (uint32_t)len - 1U;
        uint8_t armed = 0U;

        for (index = 1U; index <= max_start; index++) {
            if (adc_buf[index] <= low) armed = 1U;
            if (armed && adc_buf[index] >= high) {
                uint32_t crossing = index;
                while (crossing > 0U && adc_buf[crossing - 1U] >= middle)
                    crossing--;
                if (crossing <= max_start) start = crossing;
                break;
            }
        }
    }

    for (index = 0U; index < 128U; index++) {
        uint32_t position = index * (window_len - 1U);
        uint32_t offset = position / 127U;
        uint32_t fraction = position % 127U;
        uint32_t first = (start + offset) % (uint32_t)len;
        uint32_t second = (first + 1U) % (uint32_t)len;
        uint32_t sample = ((uint32_t)adc_buf[first] * (127U - fraction) +
                           (uint32_t)adc_buf[second] * fraction) / 127U;
        data[index] = (uint8_t)(sample * 200U / 4095U + 27U);
    }

    /* addt 9,0,128: 波形控件ID=9, 通道0 */
    char hdr[16];
    int n = snprintf(hdr, sizeof(hdr), "addt 9,0,128");
    uint8_t e[] = {0xFF,0xFF,0xFF};

    HAL_UART_Transmit(&TJC_UART, (uint8_t *)hdr, n, 50);
    HAL_UART_Transmit(&TJC_UART, e, 3, 50);
    HAL_Delay(5);
    HAL_UART_Transmit(&TJC_UART, data, sizeof(data), 200);
}
