/**
 * @file ad9833.c
 * @brief AD9833 Driver (Reference Implementation)
 */

#include "ad9833.h"
#include "main.h"

/* 宏定义 */
#define FMCLK 25000000  // 25MHz晶振

/* 引脚定义（映射到我们的引脚）*/
#define AD9833_SDATA_PORT   AD9833_SPI_MOSI_PORT
#define AD9833_SDATA_PIN    AD9833_SPI_MOSI_PIN
#define AD9833_SCLK_PORT    AD9833_SPI_SCK_PORT
#define AD9833_SCLK_PIN     AD9833_SPI_SCK_PIN
#define AD9833_FSYNC1_PORT  AD9833_CS1_GPIO_Port
#define AD9833_FSYNC1_PIN   AD9833_CS1_Pin
#define AD9833_FSYNC2_PORT  AD9833_CS2_GPIO_Port
#define AD9833_FSYNC2_PIN   AD9833_CS2_Pin

/* 内部变量 */
uint16_t FRQLW_CS1 = 0, FRQHW_CS1 = 0;
uint16_t FRQLW_CS2 = 0, FRQHW_CS2 = 0;
uint32_t phaseVal_CS1 = 0, phaseVal_CS2 = 0;
uint8_t WKNOWN_CS1 = 0, WKNOWN_CS2 = 0;

volatile uint32_t DEBUG_ad9833_write_count __attribute__((used)) = 0;
volatile uint32_t DEBUG_ad9833_cs1_writes __attribute__((used)) = 0;
volatile uint32_t DEBUG_ad9833_cs2_writes __attribute__((used)) = 0;
volatile uint32_t DEBUG_ad9833_last_freq1 __attribute__((used)) = 0;
volatile uint32_t DEBUG_ad9833_last_freq2 __attribute__((used)) = 0;
volatile uint16_t DEBUG_ad9833_last_word __attribute__((used)) = 0;
volatile uint32_t DEBUG_gpioa_moder __attribute__((used)) = 0;
volatile uint32_t DEBUG_gpioa_odr __attribute__((used)) = 0;
volatile uint32_t DEBUG_gpioa_idr __attribute__((used)) = 0;
volatile uint32_t DEBUG_gpioc_moder __attribute__((used)) = 0;
volatile uint32_t DEBUG_gpioc_odr __attribute__((used)) = 0;
volatile uint32_t DEBUG_gpioc_idr __attribute__((used)) = 0;

static void AD9833_DebugSnapshot(void)
{
    DEBUG_gpioa_moder = GPIOA->MODER;
    DEBUG_gpioa_odr = GPIOA->ODR;
    DEBUG_gpioa_idr = GPIOA->IDR;
    DEBUG_gpioc_moder = GPIOC->MODER;
    DEBUG_gpioc_odr = GPIOC->ODR;
    DEBUG_gpioc_idr = GPIOC->IDR;
}

static void AD9833_SpiDelay(void)
{
    for (volatile uint32_t i = 0; i < AD9833_SPI_DELAY_CYCLES; i++) {
    }
}

static uint16_t AD9833_PhaseToReg(float phase_deg)
{
    while (phase_deg < 0.0f) {
        phase_deg += 360.0f;
    }
    while (phase_deg >= 360.0f) {
        phase_deg -= 360.0f;
    }

    return (uint16_t)((phase_deg / 360.0f) * 4096.0f) & 0x0FFF;
}

/**
 * @brief 软件SPI写16位（参考代码原版）
 */
void AD9833_Write(uint16_t data)
{
    uint8_t i = 0;
    DEBUG_ad9833_write_count++;
    DEBUG_ad9833_last_word = data;

    HAL_GPIO_WritePin(AD9833_SDATA_PORT, AD9833_SDATA_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(AD9833_SCLK_PORT, AD9833_SCLK_PIN, GPIO_PIN_SET);
    AD9833_SpiDelay();

    for (i = 0; i < 16; i++)
    {
        if (data & 0x8000)
            HAL_GPIO_WritePin(AD9833_SDATA_PORT, AD9833_SDATA_PIN, GPIO_PIN_SET);
        else
            HAL_GPIO_WritePin(AD9833_SDATA_PORT, AD9833_SDATA_PIN, GPIO_PIN_RESET);

        AD9833_SpiDelay();

        // AD9833在SCLK下降沿锁存数据，保持与已验证旧驱动一致。
        HAL_GPIO_WritePin(AD9833_SCLK_PORT, AD9833_SCLK_PIN, GPIO_PIN_RESET);
        AD9833_SpiDelay();

        HAL_GPIO_WritePin(AD9833_SCLK_PORT, AD9833_SCLK_PIN, GPIO_PIN_SET);
        AD9833_SpiDelay();

        data <<= 1;
    }

    HAL_GPIO_WritePin(AD9833_SDATA_PORT, AD9833_SDATA_PIN, GPIO_PIN_RESET);
    AD9833_SpiDelay();
}

/**
 * @brief 频率寄存器写入
 */
void AD9833_WaveSeting(uint32_t Freq, uint32_t Freq_SFR, uint32_t Phase, uint32_t Phase_SFR, AD9833_CS_TypeDef cs)
{
    uint16_t FRQLW, FRQHW, PHREG, t;

    /* 计算频率调谐字 */
    t = (uint16_t)(Freq >> 14);
    FRQLW = (uint16_t)Freq;
    FRQHW = t;
    FRQLW &= 0x3fff;
    FRQHW &= 0x3fff;
    FRQLW |= Freq_SFR;
    FRQHW |= Freq_SFR;

    /* 计算相位调谐字 */
    t = (uint16_t)(Phase >> 3);
    PHREG = t;
    PHREG &= 0x0fff;
    PHREG |= Phase_SFR;

    /* 选择芯片 */
    if (cs == AD9833_CS1) {
        HAL_GPIO_WritePin(AD9833_FSYNC1_PORT, AD9833_FSYNC1_PIN, GPIO_PIN_RESET);
        AD9833_Write(0x2100);
        AD9833_Write(FRQLW);
        AD9833_Write(FRQHW);
        AD9833_Write(PHREG);
        HAL_GPIO_WritePin(AD9833_FSYNC1_PORT, AD9833_FSYNC1_PIN, GPIO_PIN_SET);
    } else {
        HAL_GPIO_WritePin(AD9833_FSYNC2_PORT, AD9833_FSYNC2_PIN, GPIO_PIN_RESET);
        AD9833_Write(0x2100);
        AD9833_Write(FRQLW);
        AD9833_Write(FRQHW);
        AD9833_Write(PHREG);
        HAL_GPIO_WritePin(AD9833_FSYNC2_PORT, AD9833_FSYNC2_PIN, GPIO_PIN_SET);
    }
}

/**
 * @brief 设置频率
 */
void AD9833_SetFrequency(AD9833_CS_TypeDef cs, uint32_t freq_hz)
{
    uint32_t FrequenceH_data, FrequenceL_data;
    long int frequence_data;

    /* 频率字计算 */
    frequence_data = (long int)(((float)freq_hz / FMCLK) * 268435456.0f + 0.5f);
    FrequenceL_data = (uint32_t)frequence_data;
    FrequenceH_data = FrequenceL_data >> 14;
    FrequenceL_data = FrequenceL_data & 0x3fff;

    /* 选择芯片 */
    if (cs == AD9833_CS1) {
        DEBUG_ad9833_cs1_writes++;
        DEBUG_ad9833_last_freq1 = freq_hz;
        AD9833_DebugSnapshot();
        HAL_GPIO_WritePin(AD9833_FSYNC1_PORT, AD9833_FSYNC1_PIN, GPIO_PIN_RESET);
        AD9833_Write(0x2100);  // B28=1, RESET=1
        AD9833_Write((uint16_t)(0x4000 | FrequenceL_data));
        AD9833_Write((uint16_t)(0x4000 | FrequenceH_data));
        AD9833_Write(0x2000);  // B28=1, RESET=0 - 退出复位，开始输出
        HAL_GPIO_WritePin(AD9833_FSYNC1_PORT, AD9833_FSYNC1_PIN, GPIO_PIN_SET);
        AD9833_DebugSnapshot();
    } else {
        DEBUG_ad9833_cs2_writes++;
        DEBUG_ad9833_last_freq2 = freq_hz;
        AD9833_DebugSnapshot();
        HAL_GPIO_WritePin(AD9833_FSYNC2_PORT, AD9833_FSYNC2_PIN, GPIO_PIN_RESET);
        AD9833_Write(0x2100);  // B28=1, RESET=1
        AD9833_Write((uint16_t)(0x4000 | FrequenceL_data));
        AD9833_Write((uint16_t)(0x4000 | FrequenceH_data));
        AD9833_Write(0x2000);  // B28=1, RESET=0 - 退出复位，开始输出
        HAL_GPIO_WritePin(AD9833_FSYNC2_PORT, AD9833_FSYNC2_PIN, GPIO_PIN_SET);
        AD9833_DebugSnapshot();
    }
}

/**
 * @brief 设置波形
 */
void AD9833_SetWaveform(AD9833_CS_TypeDef cs, uint16_t waveform)
{
    uint16_t command = 0x2000;  // B28=1

    if (waveform == AD9833_OUT_SINE) {
        command = 0x2000;  // 正弦波
    } else if (waveform == AD9833_OUT_TRIANGLE) {
        command = 0x2002;  // 三角波
    } else if (waveform == AD9833_OUT_SQUARE) {
        command = 0x2028;  // 方波
    }

    if (cs == AD9833_CS1) {
        DEBUG_ad9833_cs1_writes++;
        AD9833_DebugSnapshot();
        HAL_GPIO_WritePin(AD9833_FSYNC1_PORT, AD9833_FSYNC1_PIN, GPIO_PIN_RESET);
        AD9833_Write(command);
        HAL_GPIO_WritePin(AD9833_FSYNC1_PORT, AD9833_FSYNC1_PIN, GPIO_PIN_SET);
        AD9833_DebugSnapshot();
    } else {
        DEBUG_ad9833_cs2_writes++;
        AD9833_DebugSnapshot();
        HAL_GPIO_WritePin(AD9833_FSYNC2_PORT, AD9833_FSYNC2_PIN, GPIO_PIN_RESET);
        AD9833_Write(command);
        HAL_GPIO_WritePin(AD9833_FSYNC2_PORT, AD9833_FSYNC2_PIN, GPIO_PIN_SET);
        AD9833_DebugSnapshot();
    }
}

/**
 * @brief 完整配置AD9833（频率+相位+波形）
 * @param cs 芯片选择
 * @param freq_hz 频率(Hz)
 * @param phase_deg 相位(度)
 * @param waveform 波形类型
 */
void AD9833_SetComplete(AD9833_CS_TypeDef cs, uint32_t freq_hz, float phase_deg, uint16_t waveform)
{
    uint32_t FrequenceH_data, FrequenceL_data;
    long int frequence_data;
    uint16_t phase_val;
    uint16_t control_word;

    /* 频率字计算 */
    frequence_data = (long int)(((float)freq_hz / FMCLK) * 268435456.0f + 0.5f);
    FrequenceL_data = (uint32_t)frequence_data;
    FrequenceH_data = FrequenceL_data >> 14;
    FrequenceL_data = FrequenceL_data & 0x3fff;

    /* 相位字计算 */
    phase_val = AD9833_PhaseToReg(phase_deg);

    /* 控制字：B28=1, 退出RESET, 设置波形 */
    if (waveform == AD9833_OUT_SINE) {
        control_word = 0x2000;  // 正弦波
    } else if (waveform == AD9833_OUT_TRIANGLE) {
        control_word = 0x2002;  // 三角波
    } else if (waveform == AD9833_OUT_SQUARE) {
        control_word = 0x2028;  // 方波
    } else {
        control_word = 0x2000;  // 默认正弦波
    }

    /* 选择芯片并一次性完整配置 */
    if (cs == AD9833_CS1) {
        DEBUG_ad9833_cs1_writes++;
        DEBUG_ad9833_last_freq1 = freq_hz;
        AD9833_DebugSnapshot();
        HAL_GPIO_WritePin(AD9833_FSYNC1_PORT, AD9833_FSYNC1_PIN, GPIO_PIN_RESET);
        AD9833_Write(0x2100);  // 进入RESET
        AD9833_Write((uint16_t)(0x4000 | FrequenceL_data));  // 频率低14位
        AD9833_Write((uint16_t)(0x4000 | FrequenceH_data));  // 频率高14位
        AD9833_Write(0xC000 | (phase_val & 0x0FFF));         // 相位寄存器
        AD9833_Write(control_word);                          // 退出RESET + 波形设置
        HAL_GPIO_WritePin(AD9833_FSYNC1_PORT, AD9833_FSYNC1_PIN, GPIO_PIN_SET);
        AD9833_DebugSnapshot();
    } else {
        DEBUG_ad9833_cs2_writes++;
        DEBUG_ad9833_last_freq2 = freq_hz;
        AD9833_DebugSnapshot();
        HAL_GPIO_WritePin(AD9833_FSYNC2_PORT, AD9833_FSYNC2_PIN, GPIO_PIN_RESET);
        AD9833_Write(0x2100);  // 进入RESET
        AD9833_Write((uint16_t)(0x4000 | FrequenceL_data));  // 频率低14位
        AD9833_Write((uint16_t)(0x4000 | FrequenceH_data));  // 频率高14位
        AD9833_Write(0xC000 | (phase_val & 0x0FFF));         // 相位寄存器
        AD9833_Write(control_word);                          // 退出RESET + 波形设置
        HAL_GPIO_WritePin(AD9833_FSYNC2_PORT, AD9833_FSYNC2_PIN, GPIO_PIN_SET);
        AD9833_DebugSnapshot();
    }
}

/**
 * @brief 设置相位
 */
void AD9833_SetPhase(AD9833_CS_TypeDef cs, float phase_deg)
{
    uint16_t phase_val = AD9833_PhaseToReg(phase_deg);

    if (cs == AD9833_CS1) {
        DEBUG_ad9833_cs1_writes++;
        AD9833_DebugSnapshot();
        HAL_GPIO_WritePin(AD9833_FSYNC1_PORT, AD9833_FSYNC1_PIN, GPIO_PIN_RESET);
        AD9833_Write(0xC000 | (phase_val & 0x0FFF));
        HAL_GPIO_WritePin(AD9833_FSYNC1_PORT, AD9833_FSYNC1_PIN, GPIO_PIN_SET);
        AD9833_DebugSnapshot();
    } else {
        DEBUG_ad9833_cs2_writes++;
        AD9833_DebugSnapshot();
        HAL_GPIO_WritePin(AD9833_FSYNC2_PORT, AD9833_FSYNC2_PIN, GPIO_PIN_RESET);
        AD9833_Write(0xC000 | (phase_val & 0x0FFF));
        HAL_GPIO_WritePin(AD9833_FSYNC2_PORT, AD9833_FSYNC2_PIN, GPIO_PIN_SET);
        AD9833_DebugSnapshot();
    }
}

/**
 * @brief 无RESET更新频率（用于锁相环跟踪，不会打断输出）
 * @param cs 芯片选择
 * @param freq_hz 新频率(Hz)
 * @param waveform 波形类型（保持原有波形）
 */
void AD9833_UpdateFrequency(AD9833_CS_TypeDef cs, uint32_t freq_hz, uint16_t waveform)
{
    uint32_t FrequenceH_data, FrequenceL_data;
    long int frequence_data;
    uint16_t control_word;

    /* 频率字计算 */
    frequence_data = (long int)(((float)freq_hz / FMCLK) * 268435456.0f + 0.5f);
    FrequenceL_data = (uint32_t)frequence_data;
    FrequenceH_data = FrequenceL_data >> 14;
    FrequenceL_data = FrequenceL_data & 0x3fff;

    /* 控制字：B28=1, RESET=0（不复位！保持连续输出） */
    if (waveform == AD9833_OUT_SINE) {
        control_word = 0x2000;
    } else if (waveform == AD9833_OUT_TRIANGLE) {
        control_word = 0x2002;
    } else if (waveform == AD9833_OUT_SQUARE) {
        control_word = 0x2028;
    } else {
        control_word = 0x2000;
    }

    if (cs == AD9833_CS1) {
        DEBUG_ad9833_cs1_writes++;
        DEBUG_ad9833_last_freq1 = freq_hz;
        AD9833_DebugSnapshot();
        HAL_GPIO_WritePin(AD9833_FSYNC1_PORT, AD9833_FSYNC1_PIN, GPIO_PIN_RESET);
        AD9833_Write(control_word);                           // B28=1, RESET=0, 保持波形
        AD9833_Write((uint16_t)(0x4000 | FrequenceL_data));  // 频率低14位
        AD9833_Write((uint16_t)(0x4000 | FrequenceH_data));  // 频率高14位
        HAL_GPIO_WritePin(AD9833_FSYNC1_PORT, AD9833_FSYNC1_PIN, GPIO_PIN_SET);
        AD9833_DebugSnapshot();
    } else {
        DEBUG_ad9833_cs2_writes++;
        DEBUG_ad9833_last_freq2 = freq_hz;
        AD9833_DebugSnapshot();
        HAL_GPIO_WritePin(AD9833_FSYNC2_PORT, AD9833_FSYNC2_PIN, GPIO_PIN_RESET);
        AD9833_Write(control_word);                           // B28=1, RESET=0, 保持波形
        AD9833_Write((uint16_t)(0x4000 | FrequenceL_data));  // 频率低14位
        AD9833_Write((uint16_t)(0x4000 | FrequenceH_data));  // 频率高14位
        HAL_GPIO_WritePin(AD9833_FSYNC2_PORT, AD9833_FSYNC2_PIN, GPIO_PIN_SET);
        AD9833_DebugSnapshot();
    }
}

/**
 * @brief 初始化
 */
void AD9833_Init(void)
{
    /* 初始化引脚 */
    HAL_GPIO_WritePin(AD9833_SDATA_PORT, AD9833_SDATA_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(AD9833_SCLK_PORT, AD9833_SCLK_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(AD9833_FSYNC1_PORT, AD9833_FSYNC1_PIN, GPIO_PIN_SET);
    HAL_GPIO_WritePin(AD9833_FSYNC2_PORT, AD9833_FSYNC2_PIN, GPIO_PIN_SET);

    HAL_Delay(10);

    /* 与已验证旧驱动一致：初始化后只复位，不进入SLEEP12。 */
    AD9833_Reset(AD9833_CS1);
    AD9833_Reset(AD9833_CS2);
}

/**
 * @brief 复位
 */
void AD9833_Reset(AD9833_CS_TypeDef cs)
{
    if (cs == AD9833_CS1) {
        HAL_GPIO_WritePin(AD9833_FSYNC1_PORT, AD9833_FSYNC1_PIN, GPIO_PIN_RESET);
        AD9833_Write(0x0100);  // RESET=1
        HAL_GPIO_WritePin(AD9833_FSYNC1_PORT, AD9833_FSYNC1_PIN, GPIO_PIN_SET);
    } else {
        HAL_GPIO_WritePin(AD9833_FSYNC2_PORT, AD9833_FSYNC2_PIN, GPIO_PIN_RESET);
        AD9833_Write(0x0100);  // RESET=1
        HAL_GPIO_WritePin(AD9833_FSYNC2_PORT, AD9833_FSYNC2_PIN, GPIO_PIN_SET);
    }
}

/**
 * @brief 休眠
 */
void AD9833_Sleep(AD9833_CS_TypeDef cs)
{
    if (cs == AD9833_CS1) {
        HAL_GPIO_WritePin(AD9833_FSYNC1_PORT, AD9833_FSYNC1_PIN, GPIO_PIN_RESET);
        AD9833_Write(0x2040);  // SLEEP12=1
        HAL_GPIO_WritePin(AD9833_FSYNC1_PORT, AD9833_FSYNC1_PIN, GPIO_PIN_SET);
    } else {
        HAL_GPIO_WritePin(AD9833_FSYNC2_PORT, AD9833_FSYNC2_PIN, GPIO_PIN_RESET);
        AD9833_Write(0x2040);  // SLEEP12=1
        HAL_GPIO_WritePin(AD9833_FSYNC2_PORT, AD9833_FSYNC2_PIN, GPIO_PIN_SET);
    }
}

/**
 * @brief 唤醒
 */
void AD9833_Wakeup(AD9833_CS_TypeDef cs)
{
    if (cs == AD9833_CS1) {
        HAL_GPIO_WritePin(AD9833_FSYNC1_PORT, AD9833_FSYNC1_PIN, GPIO_PIN_RESET);
        AD9833_Write(0x2000);  // B28=1, SLEEP清零
        HAL_GPIO_WritePin(AD9833_FSYNC1_PORT, AD9833_FSYNC1_PIN, GPIO_PIN_SET);
    } else {
        HAL_GPIO_WritePin(AD9833_FSYNC2_PORT, AD9833_FSYNC2_PIN, GPIO_PIN_RESET);
        AD9833_Write(0x2000);  // B28=1, SLEEP清零
        HAL_GPIO_WritePin(AD9833_FSYNC2_PORT, AD9833_FSYNC2_PIN, GPIO_PIN_SET);
    }
}
