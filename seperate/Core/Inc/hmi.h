#ifndef __HMI_H
#define __HMI_H

#include "main.h"
#include <stdint.h>

extern volatile uint32_t DEBUG_hmi_rx_bytes;
extern volatile uint32_t DEBUG_hmi_rx_packets;
extern volatile uint32_t DEBUG_hmi_tx_commands;
extern volatile uint8_t DEBUG_hmi_last_rx;
extern volatile uint8_t DEBUG_hmi_last_phase_code;
extern volatile uint8_t DEBUG_hmi_last_command;

void HMI_Init(void);
void HMI_Task(void);
void HMI_SendCommand(const char *command);
void HMI_SetText(const char *component, const char *text);
void HMI_SetValue(const char *component, int32_t value);
void HMI_SetFrequency(const char *component, uint32_t frequency_hz);

#endif
