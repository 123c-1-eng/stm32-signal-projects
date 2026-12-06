#include "signal_processor.h"
#include "ad9833.h"
#include "goertzel.h"
#include "main.h"
#include <math.h>
#include <string.h>

extern ADC_HandleTypeDef hadc1;
extern TIM_HandleTypeDef htim2;

static uint16_t adc_buffer_input[ADC_BUFFER_SIZE];
static uint16_t adc_buffer_out_a[ADC_BUFFER_SIZE];
static uint16_t adc_buffer_out_b[ADC_BUFFER_SIZE];
static volatile uint8_t buffer_ready = 0;
static uint8_t phase_sampling_active = 0;
static uint32_t last_phase_update = 0;
static uint32_t sampling_start_tick = 0;
static uint32_t capture_start_tick[3] = {0};
static uint32_t capture_end_tick[3] = {0};
static uint8_t capture_stage = 0;

static System_State_t system_state = STATE_IDLE;
static Signal_Info_t signal_info = {0};

static void StartAdcCapture(uint32_t channel, uint16_t *buffer, uint8_t stage);
static void StopInputCapture(void);

volatile uint32_t DEBUG_freq_a __attribute__((used)) = 0;
volatile uint32_t DEBUG_freq_b __attribute__((used)) = 0;
volatile float DEBUG_phase_a __attribute__((used)) = 0.0f;
volatile float DEBUG_phase_b __attribute__((used)) = 0.0f;
volatile uint8_t DEBUG_state __attribute__((used)) = 0;
volatile uint8_t DEBUG_key_pressed __attribute__((used)) = 0;
volatile uint32_t DEBUG_history[10] __attribute__((used)) = {0};
volatile uint8_t DEBUG_history_index = 0;
volatile uint32_t DEBUG_sampling_time_us __attribute__((used)) = 0;
volatile uint32_t DEBUG_actual_sample_rate __attribute__((used)) = 0;
volatile uint32_t DEBUG_tim2_counter_start __attribute__((used)) = 0;
volatile uint32_t DEBUG_tim2_counter_end __attribute__((used)) = 0;
volatile uint32_t DEBUG_tim2_running __attribute__((used)) = 0;
volatile uint32_t DEBUG_adc_callback_count __attribute__((used)) = 0;
volatile float DEBUG_mag_a __attribute__((used)) = 0.0f;
volatile float DEBUG_mag_b __attribute__((used)) = 0.0f;
volatile uint8_t DEBUG_waveform __attribute__((used)) = 0;
volatile uint8_t DEBUG_waveform_a __attribute__((used)) = 0;
volatile uint8_t DEBUG_waveform_b __attribute__((used)) = 0;
volatile float DEBUG_phase_offset __attribute__((used)) = 0.0f;
volatile float DEBUG_phase_error_a __attribute__((used)) = 0.0f;
volatile float DEBUG_phase_error_b __attribute__((used)) = 0.0f;
volatile float DEBUG_phase_correction_a __attribute__((used)) = 0.0f;
volatile float DEBUG_phase_correction_b __attribute__((used)) = 0.0f;
volatile uint32_t DEBUG_phase_update_count __attribute__((used)) = 0;
volatile uint8_t DEBUG_phase_locked __attribute__((used)) = 0;
volatile uint32_t DEBUG_track_freq_a __attribute__((used)) = 0;
volatile uint32_t DEBUG_track_freq_b __attribute__((used)) = 0;
volatile uint8_t DEBUG_feedback_stage __attribute__((used)) = 0;
volatile float DEBUG_feedback_phase_a __attribute__((used)) = 0.0f;
volatile float DEBUG_feedback_phase_b __attribute__((used)) = 0.0f;
volatile uint32_t DEBUG_feedback_dt_a_us __attribute__((used)) = 0;
volatile uint32_t DEBUG_feedback_dt_b_us __attribute__((used)) = 0;

static void DEBUG_Log(uint32_t value)
{
    if (DEBUG_history_index < 10) {
        DEBUG_history[DEBUG_history_index++] = value;
    }
}

static float NormalizePhase(float phase)
{
    while (phase < 0.0f) phase += 360.0f;
    while (phase >= 360.0f) phase -= 360.0f;
    return phase;
}

static float PhaseError(float target, float current)
{
    float error = NormalizePhase(target) - NormalizePhase(current);
    if (error > 180.0f) error -= 360.0f;
    else if (error < -180.0f) error += 360.0f;
    return error;
}

static void ConfigureAdcGpio(uint32_t channel)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;

    if (channel == ADC_CHANNEL_0) {
        GPIO_InitStruct.Pin = GPIO_PIN_0;
        HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
    } else if (channel == ADC_CHANNEL_1) {
        GPIO_InitStruct.Pin = GPIO_PIN_1;
        HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
    } else if (channel == ADC_CHANNEL_6) {
        GPIO_InitStruct.Pin = GPIO_PIN_6;
        HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
    }
}

static void StartAdcCapture(uint32_t channel, uint16_t *buffer, uint8_t stage)
{
    ADC_ChannelConfTypeDef sConfig = {0};

    StopInputCapture();
    ConfigureAdcGpio(channel);

    sConfig.Channel = channel;
    sConfig.Rank = 1;
    sConfig.SamplingTime = ADC_SAMPLETIME_3CYCLES;
    HAL_ADC_ConfigChannel(&hadc1, &sConfig);

    capture_stage = stage;
    DEBUG_feedback_stage = stage;
    buffer_ready = 0;
    sampling_start_tick = HAL_GetTick();
    capture_start_tick[stage] = sampling_start_tick;
    HAL_ADC_Start_DMA(&hadc1, (uint32_t*)buffer, ADC_BUFFER_SIZE);
    __HAL_TIM_SET_COUNTER(&htim2, 0);
    HAL_TIM_Base_Start(&htim2);
}

static void StopInputCapture(void)
{
    HAL_ADC_Stop_DMA(&hadc1);
    HAL_TIM_Base_Stop(&htim2);
}

void SignalProcessor_Init(void)
{
    AD9833_Init();
    Goertzel_Init();
    memset(&signal_info, 0, sizeof(signal_info));
    signal_info.phase_offset = DEFAULT_PHASE_OFFSET;
    signal_info.waveform_a = DEFAULT_WAVEFORM;
    signal_info.waveform_b = DEFAULT_WAVEFORM;
    DEBUG_phase_offset = signal_info.phase_offset;
    DEBUG_waveform = DEFAULT_WAVEFORM;
    DEBUG_waveform_a = signal_info.waveform_a;
    DEBUG_waveform_b = signal_info.waveform_b;
    DEBUG_phase_update_count = 0;
    DEBUG_phase_locked = 0;
    DEBUG_track_freq_a = 0;
    DEBUG_track_freq_b = 0;
    DEBUG_feedback_stage = 0;
    phase_sampling_active = 0;
    system_state = STATE_IDLE;
}

void SignalProcessor_Start(void)
{
    if (system_state != STATE_IDLE) {
        StopInputCapture();
        AD9833_Reset(AD9833_CS1);
        AD9833_Reset(AD9833_CS2);
    }
    DEBUG_key_pressed = 1;
    DEBUG_history_index = 0;
    DEBUG_adc_callback_count = 0;
    DEBUG_phase_update_count = 0;
    DEBUG_phase_locked = 0;
    DEBUG_Log(0x11111111);
    system_state = STATE_SAMPLING;
    DEBUG_state = system_state;
    phase_sampling_active = 0;
    StartAdcCapture(ADC_CHANNEL_0, adc_buffer_input, 0);
    DEBUG_tim2_counter_start = __HAL_TIM_GET_COUNTER(&htim2);
    HAL_Delay(1);
    DEBUG_tim2_counter_end = __HAL_TIM_GET_COUNTER(&htim2);
    DEBUG_tim2_running = (DEBUG_tim2_counter_end != DEBUG_tim2_counter_start) ? 1 : 0;
}

void SignalProcessor_Process(void)
{
    switch (system_state) {
    case STATE_IDLE:
        DEBUG_state = system_state;
        HAL_GPIO_WritePin(LED_STATUS_GPIO_Port, LED_STATUS_Pin, GPIO_PIN_RESET);
        break;
    case STATE_SAMPLING:
        DEBUG_state = system_state;
        if (buffer_ready) {
            buffer_ready = 0;
            system_state = STATE_DETECTING;
        }
        break;
    case STATE_DETECTING:
    {
        uint32_t actual_rate = SAMPLING_RATE;
        DEBUG_Log(0x33333333);
        StopInputCapture();
        Goertzel_FindSignals(adc_buffer_input, ADC_BUFFER_SIZE, actual_rate,
                             &signal_info.freq_a, &signal_info.freq_b,
                             &DEBUG_mag_a, &DEBUG_mag_b,
                             &signal_info.waveform_a, &signal_info.waveform_b);
        if (signal_info.freq_a > signal_info.freq_b) {
            uint32_t temp_freq = signal_info.freq_a;
            signal_info.freq_a = signal_info.freq_b;
            signal_info.freq_b = temp_freq;
        }
        DEBUG_freq_a = signal_info.freq_a;
        DEBUG_freq_b = signal_info.freq_b;
        DEBUG_waveform = signal_info.waveform_a;
        DEBUG_waveform_a = signal_info.waveform_a;
        DEBUG_waveform_b = signal_info.waveform_b;
        DEBUG_phase_offset = signal_info.phase_offset;
        DEBUG_Log(signal_info.freq_a);
        DEBUG_Log(signal_info.freq_b);
        if (signal_info.freq_a == 0 || signal_info.freq_b == 0) {
            system_state = STATE_ERROR;
            DEBUG_state = system_state;
            HAL_GPIO_WritePin(LED_STATUS_GPIO_Port, LED_STATUS_Pin, GPIO_PIN_RESET);
            break;
        }
        signal_info.phase_a = Goertzel_GetPhase(adc_buffer_input, ADC_BUFFER_SIZE, actual_rate, signal_info.freq_a);
        signal_info.phase_b = Goertzel_GetPhase(adc_buffer_input, ADC_BUFFER_SIZE, actual_rate, signal_info.freq_b);
        DEBUG_phase_a = signal_info.phase_a;
        DEBUG_phase_b = signal_info.phase_b;
        AD9833_Wakeup(AD9833_CS1);
        AD9833_Wakeup(AD9833_CS2);
        HAL_Delay(10);
#if FORCE_TRIANGLE_OUTPUT
        signal_info.waveform_a = 1;
        signal_info.waveform_b = 1;
        DEBUG_waveform = 1;
        DEBUG_waveform_a = 1;
        DEBUG_waveform_b = 1;
#endif
        uint16_t waveform_a_type = (signal_info.waveform_a == 0) ? AD9833_OUT_SINE : AD9833_OUT_TRIANGLE;
        uint16_t waveform_b_type = (signal_info.waveform_b == 0) ? AD9833_OUT_SINE : AD9833_OUT_TRIANGLE;
        AD9833_SetComplete(AD9833_CS1, signal_info.freq_a, 0.0f, waveform_a_type);
        AD9833_SetComplete(AD9833_CS2, signal_info.freq_b, signal_info.phase_offset, waveform_b_type);
        system_state = STATE_RUNNING;
        DEBUG_state = system_state;
        last_phase_update = HAL_GetTick();
        phase_sampling_active = 0;
        DEBUG_phase_update_count = 0;
        DEBUG_phase_locked = 0;
        HAL_GPIO_WritePin(LED_STATUS_GPIO_Port, LED_STATUS_Pin, GPIO_PIN_SET);
        break;
    }
    case STATE_RUNNING:
#if PHASE_UPDATE_ENABLE
        if (!phase_sampling_active && !buffer_ready &&
            (HAL_GetTick() - last_phase_update >= PHASE_UPDATE_MS)) {
            phase_sampling_active = 1;
            StartAdcCapture(ADC_CHANNEL_0, adc_buffer_input, 0);
        }
        if (buffer_ready) {
            buffer_ready = 0;
            if (capture_stage == 0) {
                StopInputCapture();
                StartAdcCapture(ADC_CHANNEL_1, adc_buffer_out_a, 1);
            } else if (capture_stage == 1) {
                StopInputCapture();
                StartAdcCapture(ADC_CHANNEL_6, adc_buffer_out_b, 2);
            } else {
                StopInputCapture();
                SignalProcessor_UpdatePhase();
                last_phase_update = HAL_GetTick();
                phase_sampling_active = 0;
                capture_stage = 0;
                DEBUG_feedback_stage = 0;
            }
        }
#else
        buffer_ready = 0;
        phase_sampling_active = 0;
#endif
        break;
    case STATE_ERROR:
        DEBUG_state = system_state;
        HAL_GPIO_WritePin(LED_STATUS_GPIO_Port, LED_STATUS_Pin, GPIO_PIN_RESET);
        break;
    }
}

void SignalProcessor_UpdatePhase(void)
{
    static float phase_reg_a = 0.0f;
    static float phase_reg_b = 0.0f;
    static float track_freq_a = 0.0f;
    static float track_freq_b = 0.0f;
    static uint32_t prev_update_tick = 0;
    static uint8_t initialized = 0;
    if (signal_info.freq_a == 0 || signal_info.freq_b == 0) return;

    float input_phase_a = Goertzel_GetPhase(adc_buffer_input, ADC_BUFFER_SIZE, SAMPLING_RATE, signal_info.freq_a);
    float input_phase_b = Goertzel_GetPhase(adc_buffer_input, ADC_BUFFER_SIZE, SAMPLING_RATE, signal_info.freq_b);
    float output_phase_a = Goertzel_GetPhase(adc_buffer_out_a, ADC_BUFFER_SIZE, SAMPLING_RATE, signal_info.freq_a);
    float output_phase_b = Goertzel_GetPhase(adc_buffer_out_b, ADC_BUFFER_SIZE, SAMPLING_RATE, signal_info.freq_b);

    float dt_a = (float)(capture_start_tick[1] - capture_start_tick[0]) / 1000.0f;
    float dt_b = (float)(capture_start_tick[2] - capture_start_tick[0]) / 1000.0f;
    if (dt_a < 0.0f || dt_a > 0.2f) dt_a = 0.0f;
    if (dt_b < 0.0f || dt_b > 0.2f) dt_b = 0.0f;

    float target_a = input_phase_a + (float)signal_info.freq_a * dt_a * 360.0f;
    float target_b = input_phase_b + (float)signal_info.freq_b * dt_b * 360.0f + signal_info.phase_offset;
    float phase_error_a = PhaseError(target_a, output_phase_a);
    float phase_error_b = PhaseError(target_b, output_phase_b);

    uint32_t now = HAL_GetTick();
    float loop_dt = (float)(now - prev_update_tick) / 1000.0f;
    if (loop_dt < 0.02f || loop_dt > 1.0f) loop_dt = (float)PHASE_UPDATE_MS / 1000.0f;

    if (!initialized || DEBUG_phase_update_count == 0) {
        track_freq_a = (float)signal_info.freq_a;
        track_freq_b = (float)signal_info.freq_b;
        phase_reg_a = NormalizePhase(phase_error_a);
        phase_reg_b = NormalizePhase(phase_error_b);
        prev_update_tick = now;
        initialized = 1;
    } else {
        float freq_error_a = phase_error_a / (360.0f * loop_dt);
        float freq_error_b = phase_error_b / (360.0f * loop_dt);
        if (freq_error_a > PHASE_FREQ_CORR_LIMIT) freq_error_a = PHASE_FREQ_CORR_LIMIT;
        if (freq_error_a < -PHASE_FREQ_CORR_LIMIT) freq_error_a = -PHASE_FREQ_CORR_LIMIT;
        if (freq_error_b > PHASE_FREQ_CORR_LIMIT) freq_error_b = PHASE_FREQ_CORR_LIMIT;
        if (freq_error_b < -PHASE_FREQ_CORR_LIMIT) freq_error_b = -PHASE_FREQ_CORR_LIMIT;

        track_freq_a += freq_error_a * PHASE_TRACK_GAIN;
        track_freq_b += freq_error_b * PHASE_TRACK_GAIN;
        if (track_freq_a < AD9833_MIN_FREQ) track_freq_a = AD9833_MIN_FREQ;
        if (track_freq_a > AD9833_MAX_FREQ) track_freq_a = AD9833_MAX_FREQ;
        if (track_freq_b < AD9833_MIN_FREQ) track_freq_b = AD9833_MIN_FREQ;
        if (track_freq_b > AD9833_MAX_FREQ) track_freq_b = AD9833_MAX_FREQ;

        phase_reg_a = NormalizePhase(phase_reg_a + phase_error_a * PHASE_TRACK_GAIN);
        phase_reg_b = NormalizePhase(phase_reg_b + phase_error_b * PHASE_TRACK_GAIN);
        prev_update_tick = now;
    }

    uint16_t waveform_a_type = (signal_info.waveform_a == 0) ? AD9833_OUT_SINE : AD9833_OUT_TRIANGLE;
    uint16_t waveform_b_type = (signal_info.waveform_b == 0) ? AD9833_OUT_SINE : AD9833_OUT_TRIANGLE;
    AD9833_UpdateFrequency(AD9833_CS1, (uint32_t)(track_freq_a + 0.5f), waveform_a_type);
    AD9833_UpdateFrequency(AD9833_CS2, (uint32_t)(track_freq_b + 0.5f), waveform_b_type);
    AD9833_SetPhase(AD9833_CS1, phase_reg_a);
    AD9833_SetPhase(AD9833_CS2, phase_reg_b);

    DEBUG_phase_a = input_phase_a;
    DEBUG_phase_b = input_phase_b;
    DEBUG_feedback_phase_a = output_phase_a;
    DEBUG_feedback_phase_b = output_phase_b;
    DEBUG_phase_error_a = phase_error_a;
    DEBUG_phase_error_b = phase_error_b;
    DEBUG_phase_correction_a = phase_reg_a;
    DEBUG_phase_correction_b = phase_reg_b;
    DEBUG_track_freq_a = (uint32_t)(track_freq_a + 0.5f);
    DEBUG_track_freq_b = (uint32_t)(track_freq_b + 0.5f);
    DEBUG_feedback_dt_a_us = (uint32_t)(dt_a * 1000000.0f);
    DEBUG_feedback_dt_b_us = (uint32_t)(dt_b * 1000000.0f);
    DEBUG_phase_update_count++;
    DEBUG_phase_locked = (phase_error_a < PHASE_LOCK_TOLERANCE && phase_error_a > -PHASE_LOCK_TOLERANCE &&
                          phase_error_b < PHASE_LOCK_TOLERANCE && phase_error_b > -PHASE_LOCK_TOLERANCE) ? 1 : 0;
    signal_info.phase_a = input_phase_a;
    signal_info.phase_b = input_phase_b;
}

System_State_t SignalProcessor_GetState(void)
{
    return system_state;
}

void SignalProcessor_SetPhaseOffset(float phase_offset)
{
    if (phase_offset < PHASE_OFFSET_MIN) phase_offset = PHASE_OFFSET_MIN;
    if (phase_offset > PHASE_OFFSET_MAX) phase_offset = PHASE_OFFSET_MAX;
    int32_t step_count = (int32_t)((phase_offset - PHASE_OFFSET_MIN) / PHASE_OFFSET_STEP + 0.5f);
    signal_info.phase_offset = PHASE_OFFSET_MIN + step_count * PHASE_OFFSET_STEP;
    DEBUG_phase_offset = signal_info.phase_offset;
}

float SignalProcessor_GetPhaseOffset(void)
{
    return signal_info.phase_offset;
}

Signal_Info_t* SignalProcessor_GetInfo(void)
{
    return &signal_info;
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef* hadc)
{
    if (hadc->Instance == ADC1 &&
        (system_state == STATE_SAMPLING || system_state == STATE_RUNNING)) {
        DEBUG_adc_callback_count++;
        capture_end_tick[capture_stage] = HAL_GetTick();
        uint32_t elapsed_ms = capture_end_tick[capture_stage] - sampling_start_tick;
        if (elapsed_ms > 0) {
            DEBUG_actual_sample_rate = (ADC_BUFFER_SIZE * 1000U) / elapsed_ms;
            DEBUG_sampling_time_us = elapsed_ms * 1000U;
        } else {
            DEBUG_actual_sample_rate = SAMPLING_RATE;
            DEBUG_sampling_time_us = (ADC_BUFFER_SIZE * 1000000U) / SAMPLING_RATE;
        }
        buffer_ready = 1;
        if (system_state == STATE_SAMPLING) {
            StopInputCapture();
        }
    }
}
