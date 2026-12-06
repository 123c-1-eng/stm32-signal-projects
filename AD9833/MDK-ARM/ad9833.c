/*
 * ad9833.c
 */

#include "ad9833.h"

// ??????? 25MHz,???????????,?????
#define AD9833_MCLK_FREQ  25000000

static SPI_HandleTypeDef *_ad9833_hspi;

/**
 * @brief  ? AD9833 ?? 16? ??
 * @param  data: ???? 16? ???
 */
static void AD9833_Write(uint16_t data)
{
    // ???? (CS Low)
    HAL_GPIO_WritePin(AD9833_CS_GPIO_Port, AD9833_CS_Pin, GPIO_PIN_RESET);

    // ???? (SPI???16???)
    HAL_SPI_Transmit(_ad9833_hspi, (uint8_t*)&data, 1, 100);

    // ???? (CS High)
    HAL_GPIO_WritePin(AD9833_CS_GPIO_Port, AD9833_CS_Pin, GPIO_PIN_SET);
}

/**
 * @brief  AD9833 ???
 * @param  hspi: SPI????
 */
void AD9833_Init(SPI_HandleTypeDef *hspi)
{
    _ad9833_hspi = hspi;

    // ?????????????
    HAL_GPIO_WritePin(AD9833_CS_GPIO_Port, AD9833_CS_Pin, GPIO_PIN_SET);

    // ?? AD9833
    AD9833_Write(AD9833_REG_CMD | AD9833_RESET);
}

/**
 * @brief  ??????
 * @param  freq_hz: ??? (Hz)
 */
void AD9833_SetFrequency(uint32_t freq_hz)
{
    uint32_t freq_reg_val;
    uint16_t lsb_14bit, msb_14bit;

    // ?????? (??? MCLK/2,???? MCLK/4 ??)
    if (freq_hz > (AD9833_MCLK_FREQ / 2)) freq_hz = AD9833_MCLK_FREQ / 2;

    // ????????: FreqReg = (f_out * 2^28) / f_mclk
    // ?? long long ????
    freq_reg_val = (uint32_t)(((uint64_t)freq_hz << 28) / AD9833_MCLK_FREQ);

    lsb_14bit = freq_reg_val & 0x3FFF;
    msb_14bit = (freq_reg_val >> 14) & 0x3FFF;

    // ?? B28 ?? (??????14?????????)
    // ???????: B28=1, RESET=1 (??????????)
    AD9833_Write(AD9833_REG_CMD | AD9833_B28 | AD9833_RESET);

    // ?? LSB ? FREQ0
    AD9833_Write(AD9833_REG_FREQ0 | lsb_14bit);

    // ?? MSB ? FREQ0
    AD9833_Write(AD9833_REG_FREQ0 | msb_14bit);

    // ??????? 0
    AD9833_Write(AD9833_REG_PHASE0 | 0);

    // ????,????
    // ??:???????????,??? RESET ?
    // ???????
    AD9833_Write(AD9833_REG_CMD | AD9833_B28);
}

/**
 * @brief  ????
 * @param  wave: ???? (SINE, TRIANGLE, SQUARE)
 */
void AD9833_SetWaveform(AD9833_Waveform_t wave)
{
    uint16_t cmd_reg = AD9833_REG_CMD | AD9833_B28; // ????

    switch(wave)
    {
        case AD9833_WAVE_SINE:
            // Mode=0, OPBITEN=0
            break;

        case AD9833_WAVE_TRIANGLE:
            // Mode=1, OPBITEN=0 (Datasheet?????? Mode=0, OPBITEN=0 ???,Mode=1 OPBITEN=0???)
            // ??:AD9833 ??? Mode=0, OPBITEN=0
            // ???? Mode=1, OPBITEN=0
            cmd_reg |= AD9833_MODE;
            break;

        case AD9833_WAVE_SQUARE:
            // Mode=0, OPBITEN=1, DIV2=1
            cmd_reg |= AD9833_OPBITEN | AD9833_DIV2;
            break;

        case AD9833_WAVE_SQUARE_DIV2:
            // Mode=0, OPBITEN=1, DIV2=0
            cmd_reg |= AD9833_OPBITEN;
            break;
    }

    AD9833_Write(cmd_reg);
}
