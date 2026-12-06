#include "goertzel.h"
#include <string.h>

#define PI 3.14159265358979f
// ADC_OFFSET已在config.h中定义

volatile float DEBUG_tri_ratio3_a __attribute__((used)) = 0.0f;
volatile float DEBUG_tri_ratio5_a __attribute__((used)) = 0.0f;
volatile float DEBUG_tri_ratio3_b __attribute__((used)) = 0.0f;
volatile float DEBUG_tri_ratio5_b __attribute__((used)) = 0.0f;

static float DetectMagnitude(uint16_t *samples, uint32_t sample_count,
                             uint32_t sample_rate, uint32_t target_freq)
{
    if (target_freq == 0 || target_freq >= sample_rate / 2) {
        return 0.0f;
    }

    return Goertzel_Detect(samples, sample_count, sample_rate, target_freq).magnitude;
}

static uint32_t FoldToAdcBand(uint32_t freq, uint32_t sample_rate)
{
    if (sample_rate == 0) {
        return 0;
    }

    uint32_t folded = freq % sample_rate;
    if (folded > sample_rate / 2) {
        folded = sample_rate - folded;
    }

    if (folded == 0 || folded >= sample_rate / 2) {
        return 0;
    }

    return folded;
}

static uint8_t SameFreq(uint32_t a, uint32_t b)
{
    if (a == 0 || b == 0) {
        return 0;
    }

    return (a > b) ? ((a - b) <= FREQ_SCAN_STEP_COARSE / 2)
                   : ((b - a) <= FREQ_SCAN_STEP_COARSE / 2);
}

static uint8_t IsLikelyHarmonicOfSelected(uint32_t candidate_freq, float candidate_mag,
                                          uint32_t selected_freq, float selected_mag)
{
    if (selected_freq == 0 || candidate_freq <= selected_freq || selected_mag <= 0.0f) {
        return 0;
    }

    if ((candidate_freq % selected_freq) != 0) {
        return 0;
    }

    uint32_t multiple = candidate_freq / selected_freq;
    if (multiple < 3 || (multiple % 2) == 0) {
        return 0;
    }

    return (candidate_mag / selected_mag) < HARMONIC_REJECT_RATIO;
}

static uint8_t DetectSingleWaveform(uint16_t *samples, uint32_t sample_count,
                                    uint32_t sample_rate, uint32_t freq, float mag, uint32_t other_freq,
                                    volatile float *ratio3_out, volatile float *ratio5_out)
{
    if (ratio3_out != 0) {
        *ratio3_out = 0.0f;
    }
    if (ratio5_out != 0) {
        *ratio5_out = 0.0f;
    }

#if FEATURE_TRIANGLE_WAVE && FEATURE_AUTO_DETECT
    if (freq == 0 || mag <= 0.0f) {
        return 0;
    }

    uint32_t third_probe = FoldToAdcBand(freq * 3, sample_rate);
    uint32_t fifth_probe = FoldToAdcBand(freq * 5, sample_rate);
    float ratio3 = 0.0f;
    float ratio5 = 0.0f;

    if (third_probe != 0 && !SameFreq(third_probe, other_freq)) {
        float third_mag = DetectMagnitude(samples, sample_count, sample_rate, third_probe);
        ratio3 = third_mag / mag;
    }

    if (fifth_probe != 0 && !SameFreq(fifth_probe, other_freq)) {
        float fifth_mag = DetectMagnitude(samples, sample_count, sample_rate, fifth_probe);
        ratio5 = fifth_mag / mag;
    }

    if (ratio3_out != 0) {
        *ratio3_out = ratio3;
    }
    if (ratio5_out != 0) {
        *ratio5_out = ratio5;
    }

    if ((ratio3 >= TRIANGLE_3RD_RATIO_MIN && ratio3 <= TRIANGLE_3RD_RATIO_MAX) ||
        (ratio5 >= TRIANGLE_5TH_RATIO_MIN && ratio5 <= TRIANGLE_5TH_RATIO_MAX)) {
        return 1;
    }
#endif

    return 0;
}

// 初始化
void Goertzel_Init(void)
{
    // 当前无需初始化操作
}

// Goertzel算法检测单个频率
Goertzel_Result_t Goertzel_Detect(uint16_t *samples, uint32_t sample_count,
                                   uint32_t sample_rate, uint32_t target_freq)
{
    Goertzel_Result_t result = {0};

    if (sample_count == 0 || sample_rate == 0) {
        return result;
    }

    // 计算系数
    float k = (float)target_freq * sample_count / sample_rate;
    float omega = (2.0f * PI * k) / sample_count;
    float coeff = 2.0f * cosf(omega);

    // Goertzel算法核心
    float q0 = 0, q1 = 0, q2 = 0;

    for (uint32_t i = 0; i < sample_count; i++) {
        float sample = (float)samples[i] - ADC_OFFSET;  // 去直流偏置
        q0 = coeff * q1 - q2 + sample;
        q2 = q1;
        q1 = q0;
    }

    // 计算实部和虚部
    float real = q1 - q2 * cosf(omega);
    float imag = q2 * sinf(omega);

    // 计算幅度和相位
    result.magnitude = sqrtf(real * real + imag * imag) * 2.0f / sample_count;
    result.phase = atan2f(imag, real) * 180.0f / PI;
    result.frequency = target_freq;
    result.valid = (result.magnitude > SIGNAL_MAG_THRESHOLD) ? 1 : 0;

    return result;
}

// 查找两个主要频率分量
void Goertzel_FindPeaks(uint16_t *samples, uint32_t sample_count, uint32_t sample_rate,
                        uint32_t *freq_a, uint32_t *freq_b, float *mag_a, float *mag_b)
{
    uint8_t waveform_a, waveform_b;
    Goertzel_FindSignals(samples, sample_count, sample_rate, freq_a, freq_b, mag_a, mag_b,
                         &waveform_a, &waveform_b);
}

// 查找两个题目合法频点，并分别估计A/B输入波形（0=正弦，1=三角）
void Goertzel_FindSignals(uint16_t *samples, uint32_t sample_count, uint32_t sample_rate,
                          uint32_t *freq_a, uint32_t *freq_b, float *mag_a, float *mag_b,
                          uint8_t *waveform_a, uint8_t *waveform_b)
{
    float max_mag1 = 0, max_mag2 = 0;
    uint32_t peak1_freq = 0, peak2_freq = 0;

    for (uint32_t freq = FREQ_SCAN_START; freq <= FREQ_SCAN_END; freq += FREQ_SCAN_STEP_COARSE) {
        Goertzel_Result_t result = Goertzel_Detect(samples, sample_count, sample_rate, freq);
        if (!result.valid) {
            continue;
        }

        if (IsLikelyHarmonicOfSelected(freq, result.magnitude, peak1_freq, max_mag1)) {
            continue;
        }

        if (result.magnitude > max_mag1) {
            max_mag2 = max_mag1;
            peak2_freq = peak1_freq;
            max_mag1 = result.magnitude;
            peak1_freq = freq;
        } else if (result.magnitude > max_mag2) {
            if (IsLikelyHarmonicOfSelected(freq, result.magnitude, peak1_freq, max_mag1)) {
                continue;
            }
            max_mag2 = result.magnitude;
            peak2_freq = freq;
        }
    }

    if (peak1_freq != 0 && peak2_freq != 0 &&
        (peak2_freq > peak1_freq ? peak2_freq - peak1_freq : peak1_freq - peak2_freq) < MIN_FREQ_SEPARATION) {
        if (max_mag1 >= max_mag2) {
            peak2_freq = 0;
            max_mag2 = 0.0f;
        } else {
            peak1_freq = 0;
            max_mag1 = 0.0f;
        }
    }

    // 按频率从低到高排序
    if (peak1_freq != 0 && peak2_freq != 0 && peak1_freq > peak2_freq) {
        uint32_t temp_freq = peak1_freq;
        peak1_freq = peak2_freq;
        peak2_freq = temp_freq;

        float temp_mag = max_mag1;
        max_mag1 = max_mag2;
        max_mag2 = temp_mag;
    }

    *freq_a = peak1_freq;
    *freq_b = peak2_freq;
    *mag_a = max_mag1;
    *mag_b = max_mag2;
    if (waveform_a != 0) {
        *waveform_a = DetectSingleWaveform(samples, sample_count, sample_rate, peak1_freq, max_mag1, peak2_freq,
                                           &DEBUG_tri_ratio3_a, &DEBUG_tri_ratio5_a);
    }
    if (waveform_b != 0) {
        *waveform_b = DetectSingleWaveform(samples, sample_count, sample_rate, peak2_freq, max_mag2, peak1_freq,
                                           &DEBUG_tri_ratio3_b, &DEBUG_tri_ratio5_b);
    }
}

// 获取指定频率的相位
float Goertzel_GetPhase(uint16_t *samples, uint32_t sample_count,
                        uint32_t sample_rate, uint32_t target_freq)
{
    Goertzel_Result_t result = Goertzel_Detect(samples, sample_count, sample_rate, target_freq);
    return result.phase;
}
