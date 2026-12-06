/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "tjc_screen.h"
#include "wave_detect.h"
#include "freq_measure.h"
#include "ad603.h"
#include <stdio.h>
#include <string.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;
DMA_HandleTypeDef hdma_adc1;

TIM_HandleTypeDef htim2;

UART_HandleTypeDef huart1;
UART_HandleTypeDef huart2;
DAC_HandleTypeDef hdac;

/* USER CODE BEGIN PV */
#define ANALYZE_SIZE    4096
#define ADC_BUF_SIZE    (ANALYZE_SIZE * 2)
#define ADC_SAMPLE_RATE_HZ 500000U
#define LOW_RATE_HZ 500U
#define LOW_DECIMATION (ADC_SAMPLE_RATE_HZ / LOW_RATE_HZ)
#define LOW_RATE_BUF_SIZE 1024U
#define LOW_FREQ_MAX_HZ 10.0f
#define LOW_RATE_PATH_GAIN_CORRECTION 1.10f
#define MID_RATE_HZ 10000U
#define MID_DECIMATION (ADC_SAMPLE_RATE_HZ / MID_RATE_HZ)
#define MID_RATE_BUF_SIZE 2048U
#define MID_FREQ_MAX_HZ 250.0f
static uint16_t adc_dma_buf[ADC_BUF_SIZE] __attribute__((aligned(4)));
static uint16_t adc_stable[ANALYZE_SIZE];
static volatile uint16_t low_rate_ring[LOW_RATE_BUF_SIZE];
static uint16_t low_rate_stable[LOW_RATE_BUF_SIZE];
static volatile uint16_t low_rate_write = 0U;
static volatile uint16_t low_rate_count = 0U;
static volatile uint16_t low_decimation_count = 0U;
static volatile uint32_t low_decimation_sum = 0U;
static volatile uint16_t mid_rate_ring[MID_RATE_BUF_SIZE];
static uint16_t mid_rate_stable[MID_RATE_BUF_SIZE];
static volatile uint16_t mid_rate_write = 0U;
static volatile uint16_t mid_rate_count = 0U;
static volatile uint16_t mid_decimation_count = 0U;
static volatile uint32_t mid_decimation_sum = 0U;
static volatile uint8_t adc_data_ready = 0;
static uint32_t last_display_ms = 0;

/* 调试用全局变量 (Keil Watch 窗口直接看) */
volatile float debug_freq_hz  = 0;   /* 测到的频率 */
volatile float debug_vpp_mv   = 0;   /* 测到的 Vpp */
volatile int   debug_wave_type = 0;  /* 波形类型 0=SIN 1=TRI 2=RECT */
volatile uint16_t debug_adc_max = 0; /* ADC 最大值 */
volatile uint16_t debug_adc_min = 4095; /* ADC 最小值 */
volatile float debug_ad603_gain_db = 0.0f;
volatile float debug_ad603_control_mv = 0.0f;
volatile uint16_t debug_ad603_dac_code = 0U;
volatile uint8_t debug_ad603_range = 0U;
volatile uint8_t debug_low_mode = 0U;
volatile uint16_t debug_low_points = 0U;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_ADC1_Init(void);
static void MX_TIM2_Init(void);
static void MX_USART1_UART_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_DAC_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

static void RateBuffers_Reset(void)
{
    __disable_irq();
    low_rate_write = 0U;
    low_rate_count = 0U;
    low_decimation_count = 0U;
    low_decimation_sum = 0U;
    mid_rate_write = 0U;
    mid_rate_count = 0U;
    mid_decimation_count = 0U;
    mid_decimation_sum = 0U;
    __enable_irq();
    debug_low_points = 0U;
}

static void RateBuffers_ProcessBlock(const uint16_t *samples, uint16_t len)
{
    uint16_t index;

    for (index = 0U; index < len; index++) {
        low_decimation_sum += samples[index];
        low_decimation_count++;
        if (low_decimation_count >= LOW_DECIMATION) {
            low_rate_ring[low_rate_write] =
                (uint16_t)((low_decimation_sum + LOW_DECIMATION / 2U) /
                           LOW_DECIMATION);
            low_rate_write = (uint16_t)((low_rate_write + 1U) %
                                        LOW_RATE_BUF_SIZE);
            if (low_rate_count < LOW_RATE_BUF_SIZE) low_rate_count++;
            low_decimation_count = 0U;
            low_decimation_sum = 0U;
        }

        mid_decimation_sum += samples[index];
        mid_decimation_count++;
        if (mid_decimation_count >= MID_DECIMATION) {
            mid_rate_ring[mid_rate_write] =
                (uint16_t)((mid_decimation_sum + MID_DECIMATION / 2U) /
                           MID_DECIMATION);
            mid_rate_write = (uint16_t)((mid_rate_write + 1U) %
                                        MID_RATE_BUF_SIZE);
            if (mid_rate_count < MID_RATE_BUF_SIZE) mid_rate_count++;
            mid_decimation_count = 0U;
            mid_decimation_sum = 0U;
        }
    }
}

static uint16_t LowRate_CopyWindow(float freq_hz)
{
    uint32_t requested;
    uint16_t available;
    uint16_t write;
    uint16_t start;
    uint16_t index;

    if (freq_hz < 0.5f) return 0U;
    requested = (uint32_t)(2.0f * (float)LOW_RATE_HZ / freq_hz + 0.5f) + 1U;
    if (requested < 128U) requested = 128U;
    if (requested > LOW_RATE_BUF_SIZE) return 0U;

    __disable_irq();
    available = low_rate_count;
    write = low_rate_write;
    if (available < requested) {
        __enable_irq();
        return 0U;
    }
    start = (uint16_t)((write + LOW_RATE_BUF_SIZE - requested) %
                       LOW_RATE_BUF_SIZE);
    for (index = 0U; index < requested; index++) {
        low_rate_stable[index] =
            low_rate_ring[(start + index) % LOW_RATE_BUF_SIZE];
    }
    __enable_irq();

    debug_low_points = (uint16_t)requested;
    return (uint16_t)requested;
}

static uint16_t MidRate_CopyWindow(float freq_hz)
{
    uint32_t requested;
    uint16_t available;
    uint16_t write;
    uint16_t start;
    uint16_t index;

    if (freq_hz < 0.5f) return 0U;
    requested = (uint32_t)(2.0f * (float)MID_RATE_HZ / freq_hz + 0.5f) + 1U;
    if (requested < 128U) requested = 128U;
    if (requested > MID_RATE_BUF_SIZE) return 0U;

    __disable_irq();
    available = mid_rate_count;
    write = mid_rate_write;
    if (available < requested) {
        __enable_irq();
        return 0U;
    }
    start = (uint16_t)((write + MID_RATE_BUF_SIZE - requested) %
                       MID_RATE_BUF_SIZE);
    for (index = 0U; index < requested; index++) {
        mid_rate_stable[index] =
            mid_rate_ring[(start + index) % MID_RATE_BUF_SIZE];
    }
    __enable_irq();

    debug_low_points = (uint16_t)requested;
    return (uint16_t)requested;
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_ADC1_Init();
  MX_TIM2_Init();
  MX_USART1_UART_Init();
  MX_USART2_UART_Init();
  MX_DAC_Init();
  /* USER CODE BEGIN 2 */
  TJC_Init();
  WaveDetect_Init(3300);
  FreqMeasure_Init(&htim2);
  if (AD603_Init(&hdac) != HAL_OK) Error_Handler();
#if !AD603_AUTO_RANGE_ENABLE
  if (AD603_SetGainDb(AD603_MANUAL_GAIN_DB) != HAL_OK) Error_Handler();
#endif
  WaveDetect_SetGain(AD603_GetPathGain());
  debug_ad603_gain_db = AD603_GetGainDb();
  debug_ad603_control_mv = AD603_GetControlMv();
  debug_ad603_dac_code = AD603_GetDacCode();
  debug_ad603_range = (uint8_t)AD603_GetRange();
  HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adc_dma_buf, ADC_BUF_SIZE);
  printf("[SYSTEM] Init OK\r\n");

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    if (adc_data_ready) {
        MeasureResult result;
        const uint16_t *analysis_buf = adc_stable;
        uint16_t analysis_len = ANALYZE_SIZE;
        uint32_t analysis_rate_hz = ADC_SAMPLE_RATE_HZ;
        float hw_freq;
        uint8_t low_mode = 0U;
        uint16_t index;
        memset(&result, 0, sizeof(result));
        debug_low_mode = 0U;

        debug_adc_max = 0U;
        debug_adc_min = 4095U;
        for (index = 0U; index < ANALYZE_SIZE; index++) {
            if (adc_stable[index] > debug_adc_max)
                debug_adc_max = adc_stable[index];
            if (adc_stable[index] < debug_adc_min)
                debug_adc_min = adc_stable[index];
        }

        if (AD603_BeginFrame() == AD603_FRAME_SETTLING) {
            RateBuffers_Reset();
            adc_data_ready = 0;
            continue;
        }

        hw_freq = FreqMeasure_GetHz();
        if (hw_freq >= 0.5f && hw_freq <= MID_FREQ_MAX_HZ) {
            if (hw_freq <= LOW_FREQ_MAX_HZ) {
                analysis_len = LowRate_CopyWindow(hw_freq);
                analysis_buf = low_rate_stable;
                analysis_rate_hz = LOW_RATE_HZ;
                low_mode = 1U;
            } else {
                analysis_len = MidRate_CopyWindow(hw_freq);
                analysis_buf = mid_rate_stable;
                analysis_rate_hz = MID_RATE_HZ;
                low_mode = 2U;
            }
            if (analysis_len == 0U) {
#if AD603_AUTO_RANGE_ENABLE
                if (debug_adc_min <= 95U || debug_adc_max >= 4000U) {
                    if (AD603_UpdateRange(debug_adc_min, debug_adc_max,
                                         debug_adc_min, debug_adc_max)) {
                        WaveDetect_SetGain(AD603_GetPathGain());
                        debug_ad603_gain_db = AD603_GetGainDb();
                        debug_ad603_control_mv = AD603_GetControlMv();
                        debug_ad603_dac_code = AD603_GetDacCode();
                        debug_ad603_range = (uint8_t)AD603_GetRange();
                        RateBuffers_Reset();
                    }
                }
#endif
                adc_data_ready = 0;
                continue;
            }
            debug_adc_max = 0U;
            debug_adc_min = 4095U;
            for (index = 0U; index < analysis_len; index++) {
                if (analysis_buf[index] > debug_adc_max)
                    debug_adc_max = analysis_buf[index];
                if (analysis_buf[index] < debug_adc_min)
                    debug_adc_min = analysis_buf[index];
            }
        }
        debug_low_mode = low_mode;

        WaveDetect_SetGain(AD603_GetPathGain() *
                           (low_mode == 1U ?
                            LOW_RATE_PATH_GAIN_CORRECTION : 1.0f));
        WaveDetect_Analyze(analysis_buf, analysis_len,
                           analysis_rate_hz, &result);
        debug_freq_hz   = result.freq_hz;
        debug_vpp_mv    = result.vpp_mv;
        debug_wave_type = result.type;

        /* ---- 四档固定增益自动量程 ---- */
#if AD603_AUTO_RANGE_ENABLE
        if (AD603_UpdateRange(g_dbg_adc_trim_low, g_dbg_adc_trim_high,
                              debug_adc_min, debug_adc_max)) {
            WaveDetect_SetGain(AD603_GetPathGain());
            debug_ad603_gain_db = AD603_GetGainDb();
            debug_ad603_control_mv = AD603_GetControlMv();
            debug_ad603_dac_code = AD603_GetDacCode();
            debug_ad603_range = (uint8_t)AD603_GetRange();
            RateBuffers_Reset();
            adc_data_ready = 0;
            continue;
        }
#endif

        if (hw_freq > 0.5f) result.freq_hz = hw_freq;

        uint32_t now = HAL_GetTick();
        if (now - last_display_ms > 500) {
            last_display_ms = now;
            if (result.type == WAVE_UNKNOWN) {
                TJC_ShowNoSignal();
            } else {
                TJC_DisplayAll(result.type_str, result.freq_hz,
                               result.vpp_mv, result.duty_pct,
                               result.vrms_mv, result.thd_pct);
                TJC_SendWave(analysis_buf, analysis_len,
                             result.freq_hz, analysis_rate_hz);
            }
        }

        printf("%s f=%.1fHz Vpp=%.1fmV D=%.1f%% Vrms=%.1fmV THD=%.1f%% Vdc=%.0fmV CF=%.2f [R=%u G=%.1fdB ADCspan=%d]\r\n",
               result.type_str, result.freq_hz,
               result.vpp_mv, result.duty_pct,
               result.vrms_mv, result.thd_pct,
               result.vdc_mv, result.crest_factor,
               (unsigned int)debug_ad603_range,
               debug_ad603_gain_db,
               (int)(debug_adc_max - debug_adc_min));

        /* VOFA+ 波形输出: 每16点发1个, 128点 */
        static int vofa_tick = 0;
        if (++vofa_tick >= 4) {  /* 每4次发一回, 不堵串口 */
            vofa_tick = 0;
            for (int i = 0; i < ANALYZE_SIZE; i += 32)
                printf("%d,", (int)adc_stable[i]);
            printf("\r\n");
        }
        adc_data_ready = 0;
    }
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  /* 强制 HSI 16MHz, 不试 HSE (避免晶振问题) */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 168;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Configure the global features of the ADC (Clock, Resolution, Data Alignment and number of conversion)
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.ScanConvMode = DISABLE;
  hadc1.Init.ContinuousConvMode = ENABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
  hadc1.Init.DMAContinuousRequests = ENABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_1;
  sConfig.Rank = 1;
  sConfig.SamplingTime = ADC_SAMPLETIME_28CYCLES;  /* 21M/(28+12)=525kHz, 支持50kHz波形 */
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief DAC Initialization Function
  * @param None
  * @retval None
  */
static void MX_DAC_Init(void)
{
  DAC_ChannelConfTypeDef sConfig = {0};

  hdac.Instance = DAC;
  if (HAL_DAC_Init(&hdac) != HAL_OK)
  {
    Error_Handler();
  }

  sConfig.DAC_Trigger = DAC_TRIGGER_NONE;
  sConfig.DAC_OutputBuffer = DAC_OUTPUTBUFFER_ENABLE;
  if (HAL_DAC_ConfigChannel(&hdac, &sConfig, DAC_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_IC_InitTypeDef sConfigIC = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 0;   /* 84MHz 直接计数, 50kHz→1680 ticks, 分辨率0.06% */
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 0xFFFFFFFFU;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_IC_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigIC.ICPolarity = TIM_INPUTCHANNELPOLARITY_RISING;
  sConfigIC.ICSelection = TIM_ICSELECTION_DIRECTTI;
  sConfigIC.ICPrescaler = TIM_ICPSC_DIV1;
  sConfigIC.ICFilter = 15;  /* 最大滤波, 滤毛刺 */
  if (HAL_TIM_IC_ConfigChannel(&htim2, &sConfigIC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */

}

/**
  * @brief USART1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART1_UART_Init(void)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  huart1.Instance = USART1;
  huart1.Init.BaudRate = 115200;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 9600;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA2_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA2_Stream0_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA2_Stream0_IRQn, 1, 0);
  HAL_NVIC_EnableIRQ(DMA2_Stream0_IRQn);

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
/* USER CODE BEGIN MX_GPIO_Init_1 */
/* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();

/* USER CODE BEGIN MX_GPIO_Init_2 */
/* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
void HAL_ADC_ConvHalfCpltCallback(ADC_HandleTypeDef *hadc)
{
    /* 前半段(0-1023)刚完成, DMA正在填后半段 → 前半段稳定 */
    if (hadc->Instance == ADC1) {
        RateBuffers_ProcessBlock(adc_dma_buf, ANALYZE_SIZE);
        if (!adc_data_ready) {
            memcpy(adc_stable, adc_dma_buf, sizeof(adc_stable));
            adc_data_ready = 1;
        }
    }
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
    /* 后半段(1024-2047)刚完成, DMA绕回填前半段 → 后半段稳定 */
    if (hadc->Instance == ADC1) {
        RateBuffers_ProcessBlock(&adc_dma_buf[ANALYZE_SIZE], ANALYZE_SIZE);
        if (!adc_data_ready) {
            memcpy(adc_stable, &adc_dma_buf[ANALYZE_SIZE], sizeof(adc_stable));
            adc_data_ready = 1;
        }
    }
}

void HAL_ADC_ErrorCallback(ADC_HandleTypeDef *hadc)
{
    if (hadc->Instance == ADC1) {
        __HAL_ADC_CLEAR_FLAG(hadc, ADC_FLAG_OVR);
        HAL_ADC_Stop_DMA(hadc);
        hadc->State = HAL_ADC_STATE_READY;
        hadc->Lock  = HAL_UNLOCKED;
        HAL_ADC_Start_DMA(hadc, (uint32_t *)adc_dma_buf, ADC_BUF_SIZE);
    }
}

void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim)
{
    FreqMeasure_IC_Callback(htim);
}

int fputc(int ch, FILE *f)
{
    HAL_UART_Transmit(&huart1, (uint8_t *)&ch, 1, 10);
    return ch;
}

/* USER CODE END 4 */

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM5 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM5) {
    HAL_IncTick();
  }
  /* TIM2 overflow for freq measurement */
  FreqMeasure_Overflow_Callback(htim);
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
