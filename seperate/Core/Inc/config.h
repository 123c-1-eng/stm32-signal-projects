#ifndef __CONFIG_H
#define __CONFIG_H

/* Hardware configuration */

#define ADC_BUFFER_SIZE         2000
#define SAMPLING_RATE           500000
#define ADC_REFERENCE_VOLTAGE   3.3f
#define ADC_RESOLUTION          4096
#define ADC_OFFSET              2048

#define AD9833_MCLK             25000000UL
#define AD9833_MAX_FREQ         100000
#define AD9833_MIN_FREQ         20000

/* Signal detection */

#define FREQ_SCAN_START         20000
#define FREQ_SCAN_END           100000
#define FREQ_SCAN_STEP_COARSE   5000
#define FREQ_SCAN_STEP_FINE     5000
#define FREQ_FINE_RANGE         0

#define SIGNAL_MAG_THRESHOLD    10.0f
#define MIN_FREQ_SEPARATION     5000
#define HARMONIC_REJECT_RATIO   0.45f
#define TRIANGLE_3RD_RATIO_MIN  0.025f
#define TRIANGLE_3RD_RATIO_MAX  0.35f
#define TRIANGLE_5TH_RATIO_MIN  0.008f
#define TRIANGLE_5TH_RATIO_MAX  1.20f
#define SINE_3RD_RATIO_MAX      0.04f

/* Phase/frequency tracking */

#define PHASE_UPDATE_MS         50
#define PHASE_UPDATE_ENABLE     1
#define PHASE_TRACK_GAIN        0.35f
#define PHASE_LOCK_TOLERANCE    8.0f
#define PHASE_FREQ_CORR_LIMIT   20.0f

#define DEFAULT_PHASE_OFFSET    0.0f
#define PHASE_OFFSET_STEP       5.0f
#define PHASE_OFFSET_MIN        0.0f
#define PHASE_OFFSET_MAX        180.0f

/* Waveform */

#define DEFAULT_WAVEFORM        0
#define FORCE_TRIANGLE_OUTPUT   0

/* System */

#define LED_BLINK_READY_COUNT   5
#define LED_BLINK_SUCCESS_COUNT 3
#define LED_BLINK_DELAY_MS      100

#define KEY_DEBOUNCE_MS         20
#define KEY_LONG_PRESS_MS       800
#define MAIN_LOOP_DELAY_MS      10

/* Debug */

#define DEBUG_ENABLE            0
#define DEBUG_USE_UART          0
#define DEBUG_AD9833_TEST_MODE  0

/* Optimization */

#define GOERTZEL_USE_FAST_MATH  1
#define GOERTZEL_SKIP_LOW_MAG   1
#define DMA_USE_DOUBLE_BUFFER   0

/* Features */

#define FEATURE_TRIANGLE_WAVE   1
#define FEATURE_PHASE_CONTROL   1
#define FEATURE_AUTO_DETECT     1

#endif /* __CONFIG_H */
