#include "ad9959.h"

extern SPI_HandleTypeDef hspi1;

#define AD9959_SYSTEM_CLOCK  500000000UL

void AD9959_Reset(void)
{
    AD9959_PDC_LOW();
    HAL_Delay(10);
    AD9959_PDC_HIGH();
    HAL_Delay(10);
    AD9959_UP_LOW();
    AD9959_CS_HIGH();
}

void AD9959_WriteReg(uint8_t addr, uint8_t *data, uint8_t len)
{
    uint8_t buf[5];
    buf[0] = addr;

    for(uint8_t i=0; i<len; i++)
    {
        buf[i+1] = data[i];
    }

    AD9959_CS_LOW();
    HAL_SPI_Transmit(&hspi1, buf, len+1, 100);
    AD9959_CS_HIGH();
}

void AD9959_Update(void)
{
    AD9959_UP_HIGH();
    HAL_Delay(1);
    AD9959_UP_LOW();
}

void AD9959_Init(void)
{
    uint8_t data;
    AD9959_Reset();

    data = 0x0F;
    AD9959_WriteReg(CSR_ADDR, &data, 1);

    data = 0xD0;
    AD9959_WriteReg(FR1_ADDR, &data, 1);

    data = 0x00;
    AD9959_WriteReg(FR2_ADDR, &data, 1);

    data = 0x00;
    AD9959_WriteReg(CFR_ADDR, &data, 1);

    AD9959_Update();
}

void AD9959_SetFreq(uint8_t ch, uint32_t freq)
{
    uint8_t data[4];
    uint32_t ftw;

    ftw = (uint64_t)freq * 4294967296UL / AD9959_SYSTEM_CLOCK;

    data[0] = (ftw >> 24) & 0xFF;
    data[1] = (ftw >> 16) & 0xFF;
    data[2] = (ftw >> 8) & 0xFF;
    data[3] = ftw & 0xFF;

    uint8_t csr = 1 << ch;
    AD9959_WriteReg(CSR_ADDR, &csr, 1);

    AD9959_WriteReg(CFTW0_ADDR, data, 4);
    AD9959_Update();
}