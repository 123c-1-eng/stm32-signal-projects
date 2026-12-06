#include "hmi.h"
#include "signal_processor.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define HMI_BAUDRATE 9600U
#define HMI_STATUS_IDLE 0
#define HMI_STATUS_RUNNING 1
#define HMI_STATUS_DONE 2
#define HMI_STATUS_ERROR 3
#define HMI_CMD_SET_PHASE 0x01U
#define HMI_CMD_START     0x02U
#define HMI_CMD_PHASE_INC 0x03U

UART_HandleTypeDef huart2;

static volatile uint8_t rx_state = 0;
static volatile uint8_t rx_command = 0;
static volatile uint8_t rx_parameter = 0;
static volatile uint8_t command_pending = 0;
static volatile uint8_t pending_command = 0;
static volatile uint8_t phase_code = 0;
static uint8_t uart_rx_byte = 0;
static uint32_t last_refresh_tick = 0;
static uint32_t last_wave_tick = 0;
static System_State_t last_state = STATE_ERROR;
volatile uint32_t DEBUG_hmi_rx_bytes __attribute__((used)) = 0;
volatile uint32_t DEBUG_hmi_rx_packets __attribute__((used)) = 0;
volatile uint32_t DEBUG_hmi_tx_commands __attribute__((used)) = 0;
volatile uint8_t DEBUG_hmi_last_rx __attribute__((used)) = 0;
volatile uint8_t DEBUG_hmi_last_phase_code __attribute__((used)) = 0;
volatile uint8_t DEBUG_hmi_last_command __attribute__((used)) = 0;

static void HMI_USART2_Init(void)
{
    huart2.Instance = USART2;
    huart2.Init.BaudRate = HMI_BAUDRATE;
    huart2.Init.WordLength = UART_WORDLENGTH_8B;
    huart2.Init.StopBits = UART_STOPBITS_1;
    huart2.Init.Parity = UART_PARITY_NONE;
    huart2.Init.Mode = UART_MODE_TX_RX;
    huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart2.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&huart2) != HAL_OK) {
        Error_Handler();
    }

    if (HAL_UART_Receive_IT(&huart2, &uart_rx_byte, 1) != HAL_OK) {
        Error_Handler();
    }
}

void HMI_SendCommand(const char *command)
{
    static const uint8_t end_bytes[3] = {0xFF, 0xFF, 0xFF};

    if (command == 0) {
        return;
    }

    DEBUG_hmi_tx_commands++;
    HAL_UART_Transmit(&huart2, (uint8_t *)command, (uint16_t)strlen(command), 100);
    HAL_UART_Transmit(&huart2, (uint8_t *)end_bytes, 3, 100);
}

void HMI_SetText(const char *component, const char *text)
{
    char command[96];

    if (component == 0 || text == 0) {
        return;
    }

    snprintf(command, sizeof(command), "%s.txt=\"%s\"", component, text);
    HMI_SendCommand(command);
}

void HMI_SetValue(const char *component, int32_t value)
{
    char command[40];

    if (component == 0) {
        return;
    }

    snprintf(command, sizeof(command), "%s.val=%ld", component, (long)value);
    HMI_SendCommand(command);
}

void HMI_SetFrequency(const char *component, uint32_t frequency_hz)
{
    char text[32];

    snprintf(text, sizeof(text), "%lu.%03lukHz",
             (unsigned long)(frequency_hz / 1000U),
             (unsigned long)(frequency_hz % 1000U));
    HMI_SetText(component, text);
}

static uint8_t HMI_WaveSample(uint32_t index, uint8_t waveform)
{
    float phase = (float)(index & 0x3FU) / 64.0f;

    if (waveform != 0U) {
        if (phase < 0.5f) {
            return (uint8_t)(20.0f + phase * 2.0f * 215.0f);
        }
        return (uint8_t)(235.0f - (phase - 0.5f) * 2.0f * 215.0f);
    }

    return (uint8_t)(128.0f + 105.0f * sinf(6.2831853f * phase));
}

static void HMI_ClearWaveforms(void)
{
    HMI_SendCommand("cle s0,0");
    HMI_SendCommand("cle s1,0");
}

static void HMI_UpdateWaveforms(void)
{
    static uint32_t wave_index = 0;
    char command[32];
    Signal_Info_t *info = SignalProcessor_GetInfo();

    if (HAL_GetTick() - last_wave_tick < 25U) {
        return;
    }
    last_wave_tick = HAL_GetTick();

    snprintf(command, sizeof(command), "add s0,0,%u",
             (unsigned int)HMI_WaveSample(wave_index, info->waveform_a));
    HMI_SendCommand(command);

    snprintf(command, sizeof(command), "add s1,0,%u",
             (unsigned int)HMI_WaveSample(wave_index, info->waveform_b));
    HMI_SendCommand(command);

    wave_index++;
}

static uint16_t HMI_PhaseCodeToDegree(uint8_t code)
{
    if (code > 36U) {
        code = 36U;
    }

    return (uint16_t)code * 5U;
}

static void HMI_HandleRxByte(uint8_t data)
{
    DEBUG_hmi_rx_bytes++;
    DEBUG_hmi_last_rx = data;

    switch (rx_state) {
        case 0:
            if (data == 0xAA) {
                rx_state = 1;
            }
            break;

        case 1:
            rx_command = data;
            rx_state = 2;
            break;

        case 2:
            rx_parameter = data;
            rx_state = 3;
            break;

        case 3:
            if (data == 0x55 &&
                (rx_command == HMI_CMD_SET_PHASE ||
                 rx_command == HMI_CMD_START ||
                 rx_command == HMI_CMD_PHASE_INC)) {
                pending_command = rx_command;
                phase_code = rx_parameter;
                DEBUG_hmi_rx_packets++;
                DEBUG_hmi_last_command = rx_command;
                DEBUG_hmi_last_phase_code = rx_parameter;
                command_pending = 1;
            }
            rx_state = 0;
            break;

        default:
            rx_state = 0;
            break;
    }
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart != 0 && huart->Instance == USART2) {
        uint8_t data = uart_rx_byte;
        HMI_HandleRxByte(data);
        HAL_UART_Receive_IT(&huart2, &uart_rx_byte, 1);
    }
}

void HMI_Init(void)
{
    HMI_USART2_Init();
    HAL_Delay(1000);

    HMI_SetValue("va1", HMI_STATUS_IDLE);
    HMI_SetFrequency("t1", 0);
    HMI_SetFrequency("t2", 0);
    HMI_SetText("t3", "READY");
    HMI_ClearWaveforms();
}

static void HMI_UpdateStatus(void)
{
    System_State_t state = SignalProcessor_GetState();
    Signal_Info_t *info = SignalProcessor_GetInfo();
    const char *status_text = "IDLE";

    if (state == last_state && (HAL_GetTick() - last_refresh_tick) < 500U) {
        return;
    }

    last_state = state;
    last_refresh_tick = HAL_GetTick();

    switch (state) {
        case STATE_IDLE:
            HMI_SetValue("va1", HMI_STATUS_IDLE);
            status_text = "IDLE";
            break;

        case STATE_SAMPLING:
        case STATE_DETECTING:
            HMI_SetValue("va1", HMI_STATUS_RUNNING);
            status_text = "TRACK";
            break;

        case STATE_RUNNING:
            HMI_SetFrequency("t1", info->freq_a);
            HMI_SetFrequency("t2", info->freq_b);
            HMI_SetValue("va1", HMI_STATUS_DONE);
            status_text = DEBUG_phase_locked ? "LOCK" : "RUN";
            HMI_UpdateWaveforms();
            break;

        case STATE_ERROR:
        default:
            HMI_SetValue("va1", HMI_STATUS_ERROR);
            status_text = "ERR";
            break;
    }

    HMI_SetText("t3", status_text);
}

void HMI_Task(void)
{
    uint8_t local_command;
    uint8_t local_phase_code;
    uint16_t phase_degree;

    if (command_pending != 0) {
        __disable_irq();
        local_command = pending_command;
        local_phase_code = phase_code;
        command_pending = 0;
        __enable_irq();

        if (local_command == HMI_CMD_SET_PHASE) {
            phase_degree = HMI_PhaseCodeToDegree(local_phase_code);
            SignalProcessor_SetPhaseOffset((float)phase_degree);
            HMI_SetValue("va1", (int32_t)phase_degree);
            HMI_SetText("t3", "PHASE");
        } else if (local_command == HMI_CMD_PHASE_INC) {
            float next_phase = SignalProcessor_GetPhaseOffset() + PHASE_OFFSET_STEP;
            if (next_phase > PHASE_OFFSET_MAX) {
                next_phase = PHASE_OFFSET_MIN;
            }
            SignalProcessor_SetPhaseOffset(next_phase);
            HMI_SetValue("va1", (int32_t)SignalProcessor_GetPhaseOffset());
            HMI_SetText("t3", "PHASE");
        } else if (local_command == HMI_CMD_START) {
            HMI_SetValue("va1", HMI_STATUS_RUNNING);
            HMI_SetText("t3", "START");
            SignalProcessor_Start();
        }
    }

    HMI_UpdateStatus();
    if (SignalProcessor_GetState() == STATE_RUNNING) {
        HMI_UpdateWaveforms();
    }
}
