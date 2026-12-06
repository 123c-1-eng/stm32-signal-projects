#include "freq_measure.h"

#define PERIOD_COUNT     12U
#define CAP_TIMEOUT_MS 2500U
#define TIM2_CLK_HZ  84000000U   /* 84 MHz, Prescaler=0 */
#define FREQ_CAL_FACTOR   0.9524f  /* HSI偏差修正: 1.05kHz→1.00kHz */

static volatile uint32_t periods[PERIOD_COUNT];
static volatile uint8_t period_index = 0U;
static volatile uint8_t valid_count = 0U;
static volatile uint32_t previous_capture = 0U;
static volatile uint32_t last_cap_tick = 0U;
static volatile uint8_t have_previous = 0U;

void FreqMeasure_Init(TIM_HandleTypeDef *htim)
{
    period_index = 0U;
    valid_count = 0U;
    previous_capture = 0U;
    last_cap_tick = 0U;
    have_previous = 0U;
    HAL_TIM_IC_Start_IT(htim, TIM_CHANNEL_1);
}

void FreqMeasure_IC_Callback(TIM_HandleTypeDef *htim)
{
    uint32_t capture;
    uint32_t period;

    if (htim->Instance != TIM2 || htim->Channel != HAL_TIM_ACTIVE_CHANNEL_1)
        return;
    capture = HAL_TIM_ReadCapturedValue(htim, TIM_CHANNEL_1);
    last_cap_tick = HAL_GetTick();
    if (have_previous) {
        period = capture - previous_capture;
        if (period >= 840U && period <= 168000000U) {  /* 50kHz~0.5Hz @84MHz */
            if (valid_count > 0U) {
                uint8_t latest = (period_index == 0U) ?
                                 PERIOD_COUNT - 1U : period_index - 1U;
                uint32_t reference = periods[latest];
                if (period > reference + reference / 2U ||
                    period + period / 2U < reference) {
                    period_index = 0U;
                    valid_count = 0U;
                }
            }
            periods[period_index] = period;
            period_index = (uint8_t)((period_index + 1U) % PERIOD_COUNT);
            if (valid_count < PERIOD_COUNT) valid_count++;
        }
    }
    previous_capture = capture;
    have_previous = 1U;
}

void FreqMeasure_Overflow_Callback(TIM_HandleTypeDef *htim)
{
    (void)htim;
}

float FreqMeasure_GetHz(void)
{
    uint32_t snapshot[PERIOD_COUNT];
    uint8_t count;
    uint8_t index;

    if (HAL_GetTick() - last_cap_tick > CAP_TIMEOUT_MS) return 0.0f;
    __disable_irq();
    count = valid_count;
    for (index = 0U; index < count; index++) snapshot[index] = periods[index];
    __enable_irq();
    if (count == 0U) return 0.0f;

    for (index = 1U; index < count; index++) {
        uint32_t value = snapshot[index];
        uint8_t position = index;
        while (position > 0U && snapshot[position - 1U] > value) {
            snapshot[position] = snapshot[position - 1U];
            position--;
        }
        snapshot[position] = value;
    }
    if ((count & 1U) != 0U)
        return FREQ_CAL_FACTOR * (float)TIM2_CLK_HZ / (float)snapshot[count / 2U];
    return FREQ_CAL_FACTOR * 2.0f * (float)TIM2_CLK_HZ /
           (float)(snapshot[count / 2U - 1U] + snapshot[count / 2U]);
}
