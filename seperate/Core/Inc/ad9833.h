#ifndef __AD9833_H
#define __AD9833_H

#include "stm32f4xx_hal.h"
#include <stdint.h>

// ==================== 软件SPI引脚配置 ====================
// 如果你的引脚不同，修改这里
#define AD9833_SPI_SCK_PORT     GPIOA
#define AD9833_SPI_SCK_PIN      GPIO_PIN_5

#define AD9833_SPI_MOSI_PORT    GPIOA
#define AD9833_SPI_MOSI_PIN     GPIO_PIN_7

// 软件SPI速度调节（数字越大越慢越稳定）
#define AD9833_SPI_DELAY_CYCLES 200  // 大幅增大延时，确保每个位都稳定

// ==================== AD9833寄存器定义 ====================

// AD9833 控制寄存器位定义
#define AD9833_REG_CMD      0x0000
#define AD9833_REG_FREQ0    0x4000
#define AD9833_REG_FREQ1    0x8000
#define AD9833_REG_PHASE0   0xC000
#define AD9833_REG_PHASE1   0xE000

// 控制位
#define AD9833_B28          0x2000
#define AD9833_HLB          0x1000
#define AD9833_FSELECT      0x0800
#define AD9833_PSELECT      0x0400
#define AD9833_RESET        0x0100
#define AD9833_SLEEP1       0x0080
#define AD9833_SLEEP12      0x0040
#define AD9833_OPBITEN      0x0020
#define AD9833_DIV2         0x0008
#define AD9833_MODE         0x0002

// 波形类型
#define AD9833_OUT_SINE     0x0000
#define AD9833_OUT_TRIANGLE 0x0002
#define AD9833_OUT_SQUARE   0x0028

// AD9833晶振频率（已移到config.h）
#include "config.h"

// 芯片选择
typedef enum {
    AD9833_CS1 = 0,
    AD9833_CS2 = 1
} AD9833_CS_TypeDef;

extern volatile uint32_t DEBUG_ad9833_write_count;
extern volatile uint32_t DEBUG_ad9833_cs1_writes;
extern volatile uint32_t DEBUG_ad9833_cs2_writes;
extern volatile uint32_t DEBUG_ad9833_last_freq1;
extern volatile uint32_t DEBUG_ad9833_last_freq2;
extern volatile uint16_t DEBUG_ad9833_last_word;
extern volatile uint32_t DEBUG_gpioa_moder;
extern volatile uint32_t DEBUG_gpioa_odr;
extern volatile uint32_t DEBUG_gpioa_idr;
extern volatile uint32_t DEBUG_gpioc_moder;
extern volatile uint32_t DEBUG_gpioc_odr;
extern volatile uint32_t DEBUG_gpioc_idr;

// 函数声明
void AD9833_Init(void);
void AD9833_Reset(AD9833_CS_TypeDef cs);
void AD9833_SetFrequency(AD9833_CS_TypeDef cs, uint32_t freq_hz);
void AD9833_UpdateFrequency(AD9833_CS_TypeDef cs, uint32_t freq_hz, uint16_t waveform);  // 无RESET的频率更新（用于锁相跟踪）
void AD9833_SetPhase(AD9833_CS_TypeDef cs, float phase_deg);
void AD9833_SetWaveform(AD9833_CS_TypeDef cs, uint16_t waveform);
void AD9833_SetComplete(AD9833_CS_TypeDef cs, uint32_t freq_hz, float phase_deg, uint16_t waveform);
void AD9833_Sleep(AD9833_CS_TypeDef cs);
void AD9833_Wakeup(AD9833_CS_TypeDef cs);

#endif
