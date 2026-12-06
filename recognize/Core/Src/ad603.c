#include "ad603.h"
#include <math.h>

#define DAC_MAX_CODE              4095.0f
#define RANGE_SAT_MIN                  95U
#define RANGE_SAT_MAX                4000U
#define RANGE_LOW_TO_MID_SPAN        3500U
#define RANGE_MID_TO_LOW_SPAN         450U
#define RANGE_MID_TO_HIGH_SPAN       3000U
#define RANGE_HIGH_TO_MID_SPAN        800U
#define RANGE_HIGH_TO_VERY_HIGH_SPAN 2550U
#define RANGE_VERY_HIGH_TO_HIGH_SPAN 1160U
#define AD603_SETTLE_FRAMES           2U
#define AD603_CAL_POINT_COUNT         5U
#define PATH_CAL_POINT_COUNT         11U

/* Per-module calibration, ordered by gain. */
static const float g_cal_gain_db[AD603_CAL_POINT_COUNT] = {
    -20.0f, 0.0f, 20.0f, 40.0f, 60.0f
};
static const float g_cal_control_mv[AD603_CAL_POINT_COUNT] = {
    410.183f, 681.758f, 953.333f, 1199.621f, 1445.909f
};

static const float g_path_gain_db[PATH_CAL_POINT_COUNT] = {
    -13.0f, -7.60f, -6.60f, -6.0f, -5.58f, -4.57f,
    -4.0f, -3.56f, 5.0f, 8.0f, 20.0f
};
static const float g_path_fixed_factor[PATH_CAL_POINT_COUNT] = {
    0.49930f, 0.505512f, 0.499641f, 0.485027f, 0.489284f,
    0.498772f, 0.51350f, 0.512964f, 0.53791f, 0.58229f, 0.69304f
};

static const float g_range_gain_db[4] = {
    -13.0f, -6.0f, 5.0f, 20.0f
};

static DAC_HandleTypeDef *g_dac = 0;
static float g_gain_db = AD603_MODULE_GAIN_MIN_DB;
static float g_control_mv = AD603_MODULE_CTRL_MIN_MV;
static uint16_t g_dac_code = 0U;
static uint8_t g_settle_frames = 0U;
static AD603_Range g_range = AD603_RANGE_LOW_INPUT;

static float clampf(float value, float low, float high)
{
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

static float interpolate(float x, float x0, float x1, float y0, float y1)
{
    if (x1 == x0) return y0;
    return y0 + (x - x0) * (y1 - y0) / (x1 - x0);
}

static float gain_to_control_mv(float gain_db)
{
    uint8_t index;

    gain_db = clampf(gain_db, g_cal_gain_db[0],
                     g_cal_gain_db[AD603_CAL_POINT_COUNT - 1U]);
    for (index = 1U; index < AD603_CAL_POINT_COUNT; index++) {
        if (gain_db <= g_cal_gain_db[index]) {
            return interpolate(gain_db,
                               g_cal_gain_db[index - 1U], g_cal_gain_db[index],
                               g_cal_control_mv[index - 1U],
                               g_cal_control_mv[index]);
        }
    }
    return g_cal_control_mv[AD603_CAL_POINT_COUNT - 1U];
}

static float control_mv_to_gain(float control_mv)
{
    uint8_t index;

    control_mv = clampf(control_mv, g_cal_control_mv[0],
                        g_cal_control_mv[AD603_CAL_POINT_COUNT - 1U]);
    for (index = 1U; index < AD603_CAL_POINT_COUNT; index++) {
        if (control_mv <= g_cal_control_mv[index]) {
            return interpolate(control_mv,
                               g_cal_control_mv[index - 1U],
                               g_cal_control_mv[index],
                               g_cal_gain_db[index - 1U],
                               g_cal_gain_db[index]);
        }
    }
    return g_cal_gain_db[AD603_CAL_POINT_COUNT - 1U];
}

static float path_fixed_factor(float gain_db)
{
    uint8_t index;

    gain_db = clampf(gain_db, g_path_gain_db[0],
                     g_path_gain_db[PATH_CAL_POINT_COUNT - 1U]);
    for (index = 1U; index < PATH_CAL_POINT_COUNT; index++) {
        if (gain_db <= g_path_gain_db[index]) {
            return interpolate(gain_db,
                               g_path_gain_db[index - 1U],
                               g_path_gain_db[index],
                               g_path_fixed_factor[index - 1U],
                               g_path_fixed_factor[index]);
        }
    }
    return g_path_fixed_factor[PATH_CAL_POINT_COUNT - 1U];
}

HAL_StatusTypeDef AD603_SetGainDb(float gain_db)
{
    float control_mv;
    float actual_control_v;
    uint32_t code;
    HAL_StatusTypeDef status;

    if (g_dac == 0) return HAL_ERROR;
    gain_db = clampf(gain_db, AD603_MODULE_GAIN_MIN_DB,
                     AD603_MODULE_GAIN_MAX_DB);
    control_mv = gain_to_control_mv(gain_db);
    control_mv = clampf(control_mv, AD603_MODULE_CTRL_MIN_MV,
                        AD603_MODULE_CTRL_MAX_MV);
    code = (uint32_t)(control_mv * DAC_MAX_CODE /
                      AD603_DAC_REF_MV + 0.5f);

    status = HAL_DAC_SetValue(g_dac, DAC_CHANNEL_1, DAC_ALIGN_12B_R, code);
    if (status == HAL_OK) {
        g_dac_code = (uint16_t)code;
        g_control_mv = (float)code * AD603_DAC_REF_MV / DAC_MAX_CODE;
        actual_control_v = g_control_mv / 1000.0f;
        g_gain_db = control_mv_to_gain(actual_control_v * 1000.0f);
    }
    return status;
}

HAL_StatusTypeDef AD603_Init(DAC_HandleTypeDef *hdac)
{
    HAL_StatusTypeDef status;

    if (hdac == 0) return HAL_ERROR;
    g_dac = hdac;
    status = HAL_DAC_Start(g_dac, DAC_CHANNEL_1);
    if (status != HAL_OK) return status;
    g_range = AD603_RANGE_LOW_INPUT;
    status = AD603_SetGainDb(g_range_gain_db[g_range]);
    g_settle_frames = AD603_SETTLE_FRAMES;
    return status;
}

AD603_FrameState AD603_BeginFrame(void)
{
    if (g_settle_frames > 0U) {
        g_settle_frames--;
        return AD603_FRAME_SETTLING;
    }
    return AD603_FRAME_VALID;
}

uint8_t AD603_UpdateRange(uint16_t adc_min, uint16_t adc_max,
                          uint16_t adc_raw_min, uint16_t adc_raw_max)
{
    uint16_t span;
    AD603_Range requested_range;

    if (adc_max <= adc_min) return 0U;
    span = (uint16_t)(adc_max - adc_min);
    requested_range = g_range;

    if (adc_raw_min <= RANGE_SAT_MIN || adc_raw_max >= RANGE_SAT_MAX) {
        if (requested_range > AD603_RANGE_VERY_HIGH_INPUT)
            requested_range = (AD603_Range)(requested_range - 1);
    } else if (g_range == AD603_RANGE_LOW_INPUT) {
        if (span > RANGE_LOW_TO_MID_SPAN)
            requested_range = AD603_RANGE_MID_INPUT;
    } else if (g_range == AD603_RANGE_MID_INPUT) {
        if (span > RANGE_MID_TO_HIGH_SPAN)
            requested_range = AD603_RANGE_HIGH_INPUT;
        else if (span < RANGE_MID_TO_LOW_SPAN)
            requested_range = AD603_RANGE_LOW_INPUT;
    } else if (g_range == AD603_RANGE_HIGH_INPUT) {
        if (span > RANGE_HIGH_TO_VERY_HIGH_SPAN)
            requested_range = AD603_RANGE_VERY_HIGH_INPUT;
        else if (span < RANGE_HIGH_TO_MID_SPAN)
            requested_range = AD603_RANGE_MID_INPUT;
    } else if (span < RANGE_VERY_HIGH_TO_HIGH_SPAN) {
        requested_range = AD603_RANGE_HIGH_INPUT;
    }

    if (requested_range == g_range) return 0U;

    if (AD603_SetGainDb(g_range_gain_db[requested_range]) != HAL_OK)
        return 0U;
    g_range = requested_range;
    g_settle_frames = AD603_SETTLE_FRAMES;
    return 1U;
}

AD603_Range AD603_GetRange(void)
{
    return g_range;
}

float AD603_GetGainDb(void)
{
    return g_gain_db;
}

float AD603_GetPathGain(void)
{
    return path_fixed_factor(g_gain_db) * powf(10.0f, g_gain_db / 20.0f);
}

float AD603_GetControlMv(void)
{
    return g_control_mv;
}

uint16_t AD603_GetDacCode(void)
{
    return g_dac_code;
}
