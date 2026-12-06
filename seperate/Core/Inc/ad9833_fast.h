#ifndef __AD9833_FAST_H
#define __AD9833_FAST_H

/*
 * AD9833快速软件SPI驱动（可选）
 *
 * 如果标准软件SPI速度不够快，可以使用这个版本
 * 直接操作GPIO寄存器，比HAL库快5-10倍
 *
 * 使用方法：
 * 1. 将ad9833.c中的相关函数替换为这里的宏定义
 * 2. 或者在ad9833.h中 #define USE_FAST_SPI 1
 */

#include "stm32f4xx_hal.h"

// ==================== 快速GPIO操作宏 ====================

// SCK引脚操作（PA5）
#define AD9833_SCK_LOW()    (GPIOA->BSRR = GPIO_PIN_5 << 16U)
#define AD9833_SCK_HIGH()   (GPIOA->BSRR = GPIO_PIN_5)

// MOSI引脚操作（PA7）
#define AD9833_MOSI_LOW()   (GPIOA->BSRR = GPIO_PIN_7 << 16U)
#define AD9833_MOSI_HIGH()  (GPIOA->BSRR = GPIO_PIN_7)

// CS1引脚操作（PA4）
#define AD9833_CS1_LOW()    (GPIOA->BSRR = GPIO_PIN_4 << 16U)
#define AD9833_CS1_HIGH()   (GPIOA->BSRR = GPIO_PIN_4)

// CS2引脚操作（PC4）
#define AD9833_CS2_LOW()    (GPIOC->BSRR = GPIO_PIN_4 << 16U)
#define AD9833_CS2_HIGH()   (GPIOC->BSRR = GPIO_PIN_4)

// ==================== 快速延时 ====================

#define AD9833_FAST_DELAY() \
    do { \
        __NOP(); __NOP(); __NOP(); __NOP(); __NOP(); \
        __NOP(); __NOP(); __NOP(); __NOP(); __NOP(); \
    } while(0)

// ==================== 快速SPI写字节 ====================

static inline void AD9833_FastWriteByte(uint8_t data)
{
    // 展开循环，提高速度

    // Bit 7
    AD9833_SCK_LOW();
    if (data & 0x80) AD9833_MOSI_HIGH(); else AD9833_MOSI_LOW();
    AD9833_FAST_DELAY();
    AD9833_SCK_HIGH();
    AD9833_FAST_DELAY();

    // Bit 6
    AD9833_SCK_LOW();
    if (data & 0x40) AD9833_MOSI_HIGH(); else AD9833_MOSI_LOW();
    AD9833_FAST_DELAY();
    AD9833_SCK_HIGH();
    AD9833_FAST_DELAY();

    // Bit 5
    AD9833_SCK_LOW();
    if (data & 0x20) AD9833_MOSI_HIGH(); else AD9833_MOSI_LOW();
    AD9833_FAST_DELAY();
    AD9833_SCK_HIGH();
    AD9833_FAST_DELAY();

    // Bit 4
    AD9833_SCK_LOW();
    if (data & 0x10) AD9833_MOSI_HIGH(); else AD9833_MOSI_LOW();
    AD9833_FAST_DELAY();
    AD9833_SCK_HIGH();
    AD9833_FAST_DELAY();

    // Bit 3
    AD9833_SCK_LOW();
    if (data & 0x08) AD9833_MOSI_HIGH(); else AD9833_MOSI_LOW();
    AD9833_FAST_DELAY();
    AD9833_SCK_HIGH();
    AD9833_FAST_DELAY();

    // Bit 2
    AD9833_SCK_LOW();
    if (data & 0x04) AD9833_MOSI_HIGH(); else AD9833_MOSI_LOW();
    AD9833_FAST_DELAY();
    AD9833_SCK_HIGH();
    AD9833_FAST_DELAY();

    // Bit 1
    AD9833_SCK_LOW();
    if (data & 0x02) AD9833_MOSI_HIGH(); else AD9833_MOSI_LOW();
    AD9833_FAST_DELAY();
    AD9833_SCK_HIGH();
    AD9833_FAST_DELAY();

    // Bit 0
    AD9833_SCK_LOW();
    if (data & 0x01) AD9833_MOSI_HIGH(); else AD9833_MOSI_LOW();
    AD9833_FAST_DELAY();
    AD9833_SCK_HIGH();
    AD9833_FAST_DELAY();

    // 恢复时钟为低
    AD9833_SCK_LOW();
}

// ==================== 快速SPI写16位 ====================

static inline void AD9833_FastWrite16(uint16_t data)
{
    AD9833_FastWriteByte((uint8_t)(data >> 8));   // 高字节
    AD9833_FastWriteByte((uint8_t)(data & 0xFF)); // 低字节
}

// ==================== 使用示例 ====================

/*
在ad9833.c中替换AD9833_WriteData函数：

static void AD9833_WriteData(AD9833_CS_TypeDef cs, uint16_t data)
{
    // 选择芯片
    if (cs == AD9833_CS1) {
        AD9833_CS1_LOW();
    } else {
        AD9833_CS2_LOW();
    }

    // 快速发送数据
    AD9833_FastWrite16(data);

    // 取消选择
    if (cs == AD9833_CS1) {
        AD9833_CS1_HIGH();
    } else {
        AD9833_CS2_HIGH();
    }
}
*/

#endif /* __AD9833_FAST_H */
