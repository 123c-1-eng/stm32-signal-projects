#include "wave_detect.h"
#include <math.h>
#include <string.h>

#define MAX_SAMPLES       4096U
#define MAX_PERIODS       64U
#define ADC_FULL_SCALE    4095.0f
#ifndef M_PI
#define M_PI              3.14159265358979323846f
#endif

static uint16_t g_adc_ref_mv = 3300U;
static float g_frontend_gain = 1.0f;
static uint16_t sort_buf[MAX_SAMPLES];

volatile float g_dbg_crest = 0.0f;
volatile float g_dbg_form = 0.0f;
volatile float g_dbg_top = 0.0f;
volatile float g_dbg_asym = 0.0f;
volatile int g_dbg_debug1 = 0;
volatile uint16_t g_dbg_adc_trim_low = 0;
volatile uint16_t g_dbg_adc_trim_high = 0;

static void sort_u16(uint16_t *data, uint16_t len)
{
    uint16_t gap;
    for (gap = len / 2U; gap > 0U; gap /= 2U) {
        uint16_t index;
        for (index = gap; index < len; index++) {
            uint16_t value = data[index];
            uint16_t position = index;
            while (position >= gap && data[position - gap] > value) {
                data[position] = data[position - gap];
                position -= gap;
            }
            data[position] = value;
        }
    }
}

static void sort_float(float *data, uint16_t len)
{
    uint16_t index;
    for (index = 1U; index < len; index++) {
        float value = data[index];
        uint16_t position = index;
        while (position > 0U && data[position - 1U] > value) {
            data[position] = data[position - 1U];
            position--;
        }
        data[position] = value;
    }
}

static uint16_t find_rising_edges(const uint16_t *data, uint16_t len,
                                  float low_threshold, float high_threshold,
                                  float middle, float *edges, uint16_t max_edges)
{
    uint16_t edge_count = 0U;
    uint16_t index;
    uint8_t armed = 0U;

    for (index = 0U; index < len; index++) {
        if ((float)data[index] <= low_threshold) armed = 1U;
        if (armed && (float)data[index] >= high_threshold) {
            uint16_t crossing = index;
            while (crossing > 0U && (float)data[crossing - 1U] >= middle)
                crossing--;
            if (edge_count < max_edges) {
                float y0 = (crossing > 0U) ? (float)data[crossing - 1U] : (float)data[crossing];
                float y1 = (float)data[crossing];
                float fraction = (y1 != y0) ? (middle - y0) / (y1 - y0) : 0.0f;
                edges[edge_count++] = (float)crossing - 1.0f + fraction;
            }
            armed = 0U;
        }
    }
    return edge_count;
}

static float measure_frequency(const uint16_t *data, uint16_t len,
                               float low, float high, uint32_t sample_rate,
                               float *edges, uint16_t *edge_count)
{
    float periods[MAX_PERIODS];
    float span = high - low;
    float middle = (high + low) * 0.5f;
    uint16_t count = find_rising_edges(data, len, middle - span * 0.08f,
                                       middle + span * 0.08f, middle,
                                       edges, MAX_PERIODS + 1U);
    uint16_t period_count = 0U;
    uint16_t index;

    *edge_count = count;
    for (index = 1U; index < count && period_count < MAX_PERIODS; index++) {
        float period = edges[index] - edges[index - 1U];
        if (period >= 8.0f) periods[period_count++] = period;
    }
    if (period_count == 0U) return 0.0f;

    sort_float(periods, period_count);
    if ((period_count & 1U) != 0U)
        return (float)sample_rate / periods[period_count / 2U];
    return (float)sample_rate /
           ((periods[period_count / 2U - 1U] + periods[period_count / 2U]) * 0.5f);
}

static float measure_duty(const uint16_t *data, float middle,
                          const float *edges, uint16_t edge_count)
{
    uint32_t first;
    uint32_t last;
    uint32_t high_count = 0U;
    uint32_t index;

    if (edge_count < 2U) return 0.0f;
    first = (uint32_t)(edges[0] + 0.5f);
    last = (uint32_t)(edges[edge_count - 1U] + 0.5f);
    if (last <= first) return 0.0f;
    for (index = first; index < last; index++) {
        if ((float)data[index] >= middle) high_count++;
    }
    return 100.0f * (float)high_count / (float)(last - first);
}

void WaveDetect_Init(uint16_t adc_ref_mv)
{
    g_adc_ref_mv = adc_ref_mv;
}

void WaveDetect_SetGain(float gain_linear)
{
    if (gain_linear > 0.01f) g_frontend_gain = gain_linear;
}

float WaveDetect_GetGain(void)
{
    return g_frontend_gain;
}

const char *WaveDetect_TypeStr(WaveType type)
{
    if (type == WAVE_SIN)   return "SIN";
    if (type == WAVE_TRI)   return "TRI";
    if (type == WAVE_RECT)  return "RECT";
    if (type == WAVE_SAW)   return "SAW";
    if (type == WAVE_TRAP)  return "TRAP";
    if (type == WAVE_PULSE) return "PULSE";
    return "NONE";
}

/* ─── Goertzel 算法: 检测基频分量幅度 ─── */
static float goertzel_fundamental(const uint16_t *data, uint16_t len,
                                   float freq_hz, float sample_rate_hz)
{
    float k_f;
    float omega;
    float cosine;
    float coeff;
    float s0, s1, s2;
    float mean;
    float real_part, imag_part;
    uint16_t i;

    if (freq_hz < 0.5f || len < 4U) return 0.0f;

    /* 移除直流分量 */
    mean = 0.0f;
    for (i = 0U; i < len; i++) mean += (float)data[i];
    mean /= (float)len;

    k_f = freq_hz * (float)len / sample_rate_hz;
    if (k_f < 0.5f || k_f > (float)len - 0.5f) return 0.0f;

    omega  = 2.0f * M_PI * k_f / (float)len;
    cosine = cosf(omega);
    coeff  = 2.0f * cosine;

    s0 = 0.0f; s1 = 0.0f; s2 = 0.0f;
    for (i = 0U; i < len; i++) {
        float sample = (float)data[i] - mean;
        s0 = sample + coeff * s1 - s2;
        s2 = s1;
        s1 = s0;
    }

    real_part = s1 - s2 * cosine;
    imag_part = s2 * sinf(omega);
    return sqrtf(real_part * real_part + imag_part * imag_part) * 2.0f / (float)len;
}

/* ─── 斜率不对称度: 正斜率总和 vs 负斜率总和 ─── */
static float slope_asymmetry(const uint16_t *data, uint16_t len)
{
    float pos_sum = 0.0f, neg_sum = 0.0f;
    uint16_t i;

    for (i = 1U; i < len; i++) {
        float diff = (float)data[i] - (float)data[i - 1U];
        if (diff > 0.0f) pos_sum += diff;
        else             neg_sum -= diff;  /* neg_sum 存正值 */
    }
    if (pos_sum + neg_sum < 1.0f) return 0.0f;
    return (pos_sum - neg_sum) / (pos_sum + neg_sum);
}

int WaveDetect_Analyze(const uint16_t *adc_buf, uint16_t buf_len,
                       uint32_t sample_rate_hz, MeasureResult *result)
{
    float edges[MAX_PERIODS + 1U];
    float low, high, middle, half_span;
    float sum_centered, sum_abs, sum_square;
    float plateau_count;
    float frequency;
    float shape_factor, plateau_ratio, asym;
    float vdc_adc, vrms_adc;
    float scale_factor;  /* ADC code → mV (after gain correction) */
    uint16_t trim;
    uint16_t edge_count;
    uint16_t index;

    if (adc_buf == 0 || result == 0 || buf_len < 128U || sample_rate_hz == 0U)
        return -1;
    if (buf_len > MAX_SAMPLES) buf_len = MAX_SAMPLES;

    /* ── 排序去毛刺, 取高低分位 ── */
    memcpy(sort_buf, adc_buf, (uint32_t)buf_len * sizeof(uint16_t));
    sort_u16(sort_buf, buf_len);
    trim = buf_len / 500U;
    low  = (float)sort_buf[trim];
    high = (float)sort_buf[buf_len - trim - 1U];
    g_dbg_adc_trim_low  = (uint16_t)low;
    g_dbg_adc_trim_high = (uint16_t)high;

    if (high - low < 8.0f) {
        memset(result, 0, sizeof(*result));
        result->type = WAVE_UNKNOWN;
        strcpy(result->type_str, "NO SIG");
        return -1;
    }

    /* ── 基础统计量 ── */
    middle    = (high + low) * 0.5f;
    half_span = (high - low) * 0.5f;

    sum_centered = 0.0f;
    sum_abs      = 0.0f;
    sum_square   = 0.0f;
    plateau_count = 0.0f;

    for (index = 0U; index < buf_len; index++) {
        float centered = (float)adc_buf[index] - middle;
        float absolute = fabsf(centered);
        sum_centered += centered;
        sum_abs      += absolute;
        sum_square   += centered * centered;
        if (absolute >= half_span * 0.82f) plateau_count += 1.0f;
    }

    /* ── 频率与边沿 ── */
    frequency = measure_frequency(adc_buf, buf_len, low, high,
                                  sample_rate_hz, edges, &edge_count);

    /* ── 三个分类特征 ── */
    shape_factor  = sum_abs / ((float)buf_len * half_span);
    plateau_ratio = plateau_count / (float)buf_len;
    asym          = slope_asymmetry(adc_buf, buf_len);

    g_dbg_form  = shape_factor;
    g_dbg_top   = plateau_ratio;
    g_dbg_asym  = asym;
    g_dbg_crest = half_span / sqrtf(sum_square / (float)buf_len);

    /* ── 波形分类 ── */
    if (plateau_ratio > 0.50f || shape_factor > 0.78f) {
        /* 矩形类: 计算占空比进一步细分 */
        float duty = measure_duty(adc_buf, middle, edges, edge_count);
        if (duty > 15.0f && duty < 85.0f) {
            result->type = WAVE_RECT;
            g_dbg_debug1 = 2;
        } else if (duty > 0.0f) {
            result->type = WAVE_PULSE;
            g_dbg_debug1 = 5;
        } else {
            result->type = WAVE_RECT;
            g_dbg_debug1 = 2;
        }
    } else if (fabsf(asym) > 0.25f) {
        /* 斜率不对称 → 锯齿波 */
        result->type = WAVE_SAW;
        g_dbg_debug1 = 3;
    } else if (shape_factor < 0.53f) {
        /* 低波形因子 → 三角波 */
        result->type = WAVE_TRI;
        g_dbg_debug1 = 1;
    } else if (shape_factor > 0.53f && shape_factor < 0.60f
               && plateau_ratio > 0.20f && plateau_ratio < 0.48f) {
        /* 梯形波: 有平台但非全平, 有斜率但非纯三角 */
        result->type = WAVE_TRAP;
        g_dbg_debug1 = 4;
    } else {
        result->type = WAVE_SIN;
        g_dbg_debug1 = 0;
    }

    /* ── 所有参数计算 ── */
    scale_factor = (float)g_adc_ref_mv / ADC_FULL_SCALE / g_frontend_gain;

    /* Vpp */
    result->vpp_mv = (high - low) * scale_factor;
    if (result->type == WAVE_RECT) {
        uint16_t plateau_offset = buf_len / 10U;
        float low_plateau = (float)sort_buf[plateau_offset];
        float high_plateau =
            (float)sort_buf[buf_len - plateau_offset - 1U];
        result->vpp_mv = (high_plateau - low_plateau) * scale_factor;
    }
    if (result->type == WAVE_TRI) {
        if (buf_len < 500U) {
            float mean_centered = sum_centered / (float)buf_len;
            float ac_variance = sum_square / (float)buf_len -
                                mean_centered * mean_centered;
            if (ac_variance > 0.0f)
                result->vpp_mv = 3.46410162f * sqrtf(ac_variance) *
                                 scale_factor;
        } else if (frequency > 0.5f &&
                   (float)sample_rate_hz / frequency <= 32.0f) {
            uint16_t diff_count = buf_len - 1U;
            for (index = 1U; index < buf_len; index++) {
                int32_t difference = (int32_t)adc_buf[index] -
                                     (int32_t)adc_buf[index - 1U];
                if (difference < 0) difference = -difference;
                sort_buf[index - 1U] = (uint16_t)difference;
            }
            sort_u16(sort_buf, diff_count);
            result->vpp_mv = (float)sort_buf[diff_count / 2U] *
                             (float)sample_rate_hz /
                             (2.0f * frequency) * scale_factor;
        }
    }
    if (result->type == WAVE_SIN && sample_rate_hz <= 1000U &&
        frequency > 0.5f) {
        float sine_peak = goertzel_fundamental(adc_buf, buf_len,
                                                frequency,
                                                (float)sample_rate_hz);
        if (sine_peak > 0.5f)
            result->vpp_mv = 2.0f * sine_peak * scale_factor;
    }

    /* 频率 */
    result->freq_hz = frequency;

    /* 占空比(矩形/脉冲类) */
    if (result->type == WAVE_RECT || result->type == WAVE_PULSE) {
        result->duty_pct = measure_duty(adc_buf, middle, edges, edge_count);
    } else {
        result->duty_pct = 0.0f;
    }

    /* Vrms */
    vrms_adc = sqrtf(sum_square / (float)buf_len);
    result->vrms_mv = vrms_adc * scale_factor;

    /* Vdc (直流偏置) */
    vdc_adc = sum_centered / (float)buf_len + middle;
    result->vdc_mv = vdc_adc * scale_factor;

    /* 峰值因子 (Crest Factor) */
    if (result->vrms_mv > 0.1f) {
        result->crest_factor = (half_span * scale_factor) / result->vrms_mv;
    } else {
        result->crest_factor = 0.0f;
    }

    /* THD: 使用 Goertzel 提取基波, THD = sqrt(Vrms² - V1rms²) / V1rms */
    if (frequency > 0.5f && vrms_adc > 0.5f) {
        float v1_peak = goertzel_fundamental(adc_buf, buf_len,
                                              frequency, (float)sample_rate_hz);
        float v1_rms = v1_peak * 0.70710678f;  /* /√2 */
        if (v1_rms > 0.05f) {
            float v2_sum = vrms_adc * vrms_adc - v1_rms * v1_rms;
            if (v2_sum < 0.0f) v2_sum = 0.0f;
            result->thd_pct = sqrtf(v2_sum) / v1_rms * 100.0f;
            if (result->thd_pct > 99.9f) result->thd_pct = 99.9f;
        } else {
            result->thd_pct = 0.0f;
        }
    } else {
        result->thd_pct = 0.0f;
    }

    strcpy(result->type_str, WaveDetect_TypeStr(result->type));
    result->timestamp = HAL_GetTick();
    (void)sum_centered;
    return (frequency > 0.0f) ? 0 : -1;
}
