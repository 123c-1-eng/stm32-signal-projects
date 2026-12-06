/* Core/Src/ad9833.c */
#include "ad9833.h"
#include <math.h>

/* ----------------------------------------------------------------
 *  Register address prefix (D15:D14)
 * ---------------------------------------------------------------- */
#define FREQ0_REG    0x4000u
#define FREQ1_REG    0x8000u
#define PHASE0_REG   0xC000u
#define PHASE1_REG   0xE000u

/* ----------------------------------------------------------------
 *  Control register bit definitions
 * ---------------------------------------------------------------- */
#define CTRL_B28    (1u << 13)  /* 1 = write full 28-bit freq word (two writes) */
#define CTRL_HLB    (1u << 12)  /* B28=0: 0=write low 14 bits, 1=write high 14 bits */
#define CTRL_FSEL   (1u << 11)  /* 0=FREQ0, 1=FREQ1 */
#define CTRL_PSEL   (1u << 10)  /* 0=PHASE0, 1=PHASE1 */
#define CTRL_RESET  (1u << 8)   /* 1=reset (output zeroed) */
#define CTRL_SLP1   (1u << 7)   /* 1=stop MCLK */
#define CTRL_SLP12  (1u << 6)   /* 1=stop DAC */
#define CTRL_OPBTN  (1u << 5)   /* 1=MSB output (square wave) */
#define CTRL_DIV2   (1u << 3)   /* 1=divide by 2 (square wave full rate) */
#define CTRL_MODE   (1u << 1)   /* 0=sine, 1=triangle */

/* ================================================================
 *  Internal: write one 16-bit word to AD9833
 *
 *  STM32 is little-endian. In 16-bit SPI mode HAL_SPI_Transmit
 *  writes the uint16_t value directly into SPI->DR, and the SPI
 *  hardware shifts it out MSB-first automatically.
 *  No manual byte swap is needed.
 * ================================================================ */
static void AD9833_Write(AD9833_t *dev, uint16_t data)
{
    HAL_GPIO_WritePin(dev->fsync_port, dev->fsync_pin, GPIO_PIN_RESET); /* ? */
    HAL_SPI_Transmit(dev->hspi, (uint8_t *)&data, 1U, HAL_MAX_DELAY);
    HAL_GPIO_WritePin(dev->fsync_port, dev->fsync_pin, GPIO_PIN_SET);   /* ? */
}

/* Internal: push current control register to chip */
static void AD9833_WriteCtrl(AD9833_t *dev)
{
    AD9833_Write(dev, dev->ctrlReg);
}

/* ================================================================
 *  AD9833_Init
 * ================================================================ */
void AD9833_Init(AD9833_t *dev,
                 SPI_HandleTypeDef *hspi,
                 GPIO_TypeDef *fsync_port,
                 uint16_t fsync_pin)
{
    dev->hspi       = hspi;
    dev->fsync_port = fsync_port;   /* ? */
    dev->fsync_pin  = fsync_pin;    /* ? */
    dev->ctrlReg    = 0x0000u;

    HAL_GPIO_WritePin(fsync_port, fsync_pin, GPIO_PIN_SET);
    HAL_Delay(10U);

    dev->ctrlReg = CTRL_RESET | CTRL_B28;
    AD9833_WriteCtrl(dev);
    HAL_Delay(1U);

    dev->ctrlReg = CTRL_B28;
    AD9833_WriteCtrl(dev);

    AD9833_SetFrequency(dev, 0U, 1000.0);
    AD9833_SetPhase(dev, 0U, 0.0f);
}

    /* Output is still held in reset; call AD9833_EnableOutput() to activate */

/* ================================================================
 *  AD9833_SetFrequency
 *
 *  FreqWord = round(freqHz * 2^28 / MCLK)
 *  Write order (B28=1): low 14 bits first, then high 14 bits.
 *  Each word gets its own FSYNC pulse.
 * ================================================================ */
void AD9833_SetFrequency(AD9833_t *dev, uint8_t freqReg, double freqHz)
{
    uint32_t freqWord;
    uint16_t lsw, msw;
    uint16_t regBase;

    if (freqHz < 0.0)
        freqHz = 0.0;

    freqWord  = (uint32_t)((freqHz * 268435456.0) / (double)AD9833_MCLK_HZ + 0.5);
    freqWord &= 0x0FFFFFFFu;

    lsw     = (uint16_t)(freqWord & 0x3FFFu);
    msw     = (uint16_t)((freqWord >> 14U) & 0x3FFFu);
    regBase = (freqReg == 0U) ? FREQ0_REG : FREQ1_REG;

    /* Ensure B28=1 before writing frequency words */
    dev->ctrlReg |= CTRL_B28;
    AD9833_WriteCtrl(dev);

    AD9833_Write(dev, regBase | lsw);
    AD9833_Write(dev, regBase | msw);
}

/* ================================================================
 *  AD9833_SetPhase
 *
 *  12-bit phase word: 0x000 = 0 deg, 0xFFF ~ 360 deg
 * ================================================================ */
void AD9833_SetPhase(AD9833_t *dev, uint8_t phaseReg, float phaseDeg)
{
    uint16_t phaseWord;
    uint16_t regBase;

    phaseDeg = fmodf(phaseDeg, 360.0f);
    if (phaseDeg < 0.0f)
        phaseDeg += 360.0f;

    phaseWord = (uint16_t)((phaseDeg / 360.0f) * 4096.0f + 0.5f) & 0x0FFFu;
    regBase   = (phaseReg == 0U) ? PHASE0_REG : PHASE1_REG;

    AD9833_Write(dev, regBase | phaseWord);
}

/* ================================================================
 *  AD9833_SetWaveform
 * ================================================================ */
void AD9833_SetWaveform(AD9833_t *dev, AD9833_Waveform wave)
{
    dev->ctrlReg &= ~(CTRL_OPBTN | CTRL_DIV2 | CTRL_MODE);

    switch (wave) {
        case AD9833_SINE:
            /* OPBITEN=0, MODE=0 -> sine (default) */
            break;

        case AD9833_TRIANGLE:
            /* OPBITEN=0, MODE=1 -> triangle */
            dev->ctrlReg |= CTRL_MODE;
            break;

        case AD9833_SQUARE:
            /* OPBITEN=1, DIV2=1 -> square full rate */
            dev->ctrlReg |= (CTRL_OPBTN | CTRL_DIV2);
            break;

        case AD9833_SQUARE_D2:
            /* OPBITEN=1, DIV2=0 -> square divided by 2 */
            dev->ctrlReg |= CTRL_OPBTN;
            break;

        default:
            break;
    }

    AD9833_WriteCtrl(dev);
}

/* ================================================================
 *  AD9833_SelectFreqReg
 * ================================================================ */
void AD9833_SelectFreqReg(AD9833_t *dev, uint8_t reg)
{
    if (reg == 0U)
        dev->ctrlReg &= ~CTRL_FSEL;
    else
        dev->ctrlReg |= CTRL_FSEL;

    AD9833_WriteCtrl(dev);
}

/* ================================================================
 *  AD9833_SelectPhaseReg
 * ================================================================ */
void AD9833_SelectPhaseReg(AD9833_t *dev, uint8_t reg)
{
    if (reg == 0U)
        dev->ctrlReg &= ~CTRL_PSEL;
    else
        dev->ctrlReg |= CTRL_PSEL;

    AD9833_WriteCtrl(dev);
}

/* ================================================================
 *  AD9833_EnableOutput
 * ================================================================ */
void AD9833_EnableOutput(AD9833_t *dev)
{
    dev->ctrlReg &= ~(CTRL_RESET | CTRL_SLP1 | CTRL_SLP12);
    AD9833_WriteCtrl(dev);
}

/* ================================================================
 *  AD9833_Reset
 * ================================================================ */
void AD9833_Reset(AD9833_t *dev)
{
    dev->ctrlReg |= CTRL_RESET;
    AD9833_WriteCtrl(dev);
    HAL_Delay(1U);
    dev->ctrlReg &= ~CTRL_RESET;
    AD9833_WriteCtrl(dev);
}

/* ================================================================
 *  AD9833_Sleep
 * ================================================================ */
void AD9833_Sleep(AD9833_t *dev)
{
    dev->ctrlReg |= (CTRL_SLP1 | CTRL_SLP12);
    AD9833_WriteCtrl(dev);
}