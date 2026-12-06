#ifndef __SIGNAL_PROCESSOR_H
#define __SIGNAL_PROCESSOR_H

#include <stdint.h>
#include "config.h"

typedef enum {
    STATE_IDLE = 0,
    STATE_SAMPLING,
    STATE_DETECTING,
    STATE_RUNNING,
    STATE_ERROR
} System_State_t;

typedef struct {
    uint32_t freq_a;
    uint32_t freq_b;
    float phase_a;
    float phase_b;
    float phase_offset;
    uint8_t waveform_a;
    uint8_t waveform_b;
} Signal_Info_t;

extern volatile uint32_t DEBUG_freq_a;
extern volatile uint32_t DEBUG_freq_b;
extern volatile float DEBUG_phase_a;
extern volatile float DEBUG_phase_b;
extern volatile uint8_t DEBUG_state;
extern volatile uint8_t DEBUG_key_pressed;
extern volatile uint8_t DEBUG_waveform;
extern volatile uint8_t DEBUG_waveform_a;
extern volatile uint8_t DEBUG_waveform_b;
extern volatile float DEBUG_phase_offset;
extern volatile float DEBUG_phase_error_a;
extern volatile float DEBUG_phase_error_b;
extern volatile float DEBUG_phase_correction_a;
extern volatile float DEBUG_phase_correction_b;
extern volatile uint32_t DEBUG_phase_update_count;
extern volatile uint8_t DEBUG_phase_locked;
extern volatile uint32_t DEBUG_track_freq_a;
extern volatile uint32_t DEBUG_track_freq_b;
extern volatile uint8_t DEBUG_feedback_stage;
extern volatile float DEBUG_feedback_phase_a;
extern volatile float DEBUG_feedback_phase_b;
extern volatile uint32_t DEBUG_feedback_dt_a_us;
extern volatile uint32_t DEBUG_feedback_dt_b_us;

void SignalProcessor_Init(void);
void SignalProcessor_Start(void);
void SignalProcessor_Process(void);
void SignalProcessor_UpdatePhase(void);
void SignalProcessor_SetPhaseOffset(float phase_offset);
float SignalProcessor_GetPhaseOffset(void);
System_State_t SignalProcessor_GetState(void);
Signal_Info_t* SignalProcessor_GetInfo(void);

#endif
