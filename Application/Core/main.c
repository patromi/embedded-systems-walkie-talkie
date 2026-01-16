/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Walkie Talkie ULTIMATE (8kHz, Watchdog, Anti-Pop, Gain)
  ******************************************************************************
  */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "app_subghz_phy.h"
#include <string.h>

// [WAŻNE] Nagłówek radia potrzebny do resetowania odbiornika (Watchdog)
#include "radio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
/* USER CODE END Includes */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
// Limit sprzętowy układu radiowego SX1276
#define PAYLOAD_LEN       64

// [FUNKCJONALNOŚĆ 1: BUFOR KOŁOWY]
// Musi być duży (2048 bajtów = ok. 250ms), żeby skompensować opóźnienia radia.
// Poprzednia wartość 128 była zdecydowanie za mała!
#define RX_BUFFER_SIZE    2048

// [FUNKCJONALNOŚĆ 2: JITTER BUFFER (Anti-Czkawka)]
// Czekamy na uzbieranie 400 próbek (50ms) zanim zaczniemy odtwarzać.
// To eliminuje przerywanie dźwięku, gdy pakiety przychodzą nierówno.
#define BUFFER_THRESHOLD  400
/* USER CODE END PD */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc;
DAC_HandleTypeDef hdac;
TIM_HandleTypeDef htim6;

/* USER CODE BEGIN PV */

// --- NADAWANIE (TX) ---
uint8_t tx_buffer[2][PAYLOAD_LEN];
volatile uint8_t  tx_buf_idx = 0;
volatile uint16_t tx_pos     = 0;
volatile uint8_t  packet_ready = 0;
volatile uint8_t  ready_buf_idx = 0;

// --- ODBIÓR (RX) ---
uint8_t rx_audio_buffer[RX_BUFFER_SIZE];
volatile uint16_t rx_write_head = 0;
volatile uint16_t rx_read_tail = 0;

// --- STEROWANIE ---
volatile uint8_t is_transmitting = 0;
uint32_t last_blink_time = 0;

// --- ZMIENNE POMOCNICZE ---
uint32_t last_rx_timestamp = 0;       // Do RX Watchdoga
volatile uint8_t is_buffering = 1;    // Flaga stanu odtwarzania
uint8_t last_valid_sample = 128;      // Do Anti-Pop (pamięć ostatniej próbki)

// Funkcja zewnętrzna
extern void SubghzApp_SendPacket(uint8_t *pData, uint16_t size);

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_ADC_Init(void);
static void MX_DAC_Init(void);
static void MX_TIM6_Init(void);

/* USER CODE BEGIN 0 */

// === CALLBACK ODBIORU DANYCH Z RADIA ===
void App_Audio_RxCallback(uint8_t *data, uint16_t size, int8_t rssi)
{
    // [FUNKCJONALNOŚĆ 3: RX WATCHDOG - RESET TIMERA]
    last_rx_timestamp = HAL_GetTick();

    if(is_transmitting) return; // Ignoruj własne echo

    // Wpisz dane do bufora kołowego
    for(int i=0; i<size; i++)
    {
        rx_audio_buffer[rx_write_head] = data[i];
        rx_write_head = (rx_write_head + 1) % RX_BUFFER_SIZE;
    }
}
/* USER CODE END 0 */

int main(void)
{
  /* MCU Configuration--------------------------------------------------------*/
  HAL_Init();
  SystemClock_Config();

  /* Initialize all configured peripherals */
  MX_SubGHz_Phy_Init();
  MX_GPIO_Init();
  MX_ADC_Init();
  MX_DAC_Init();
  MX_TIM6_Init();

  /* USER CODE BEGIN 2 */
  HAL_TIM_Base_Start_IT(&htim6);       // Start Timera Audio (8kHz)
  HAL_DAC_Start(&hdac, DAC_CHANNEL_1); // Start DAC

  // Inicjalizacja czasu na starcie
  last_rx_timestamp = HAL_GetTick();
  /* USER CODE END 2 */

  /* Infinite loop */
  while (1)
  {
    // 1. Obsługa Stosu Radiowego (musi być w pętli)
    MX_SubGHz_Phy_Process();

    // 2. Heartbeat (Miganie diodą co 500ms - wiesz, że procesor nie wisi)
    if (HAL_GetTick() - last_blink_time > 500)
    {
        HAL_GPIO_TogglePin(GPIOB, GPIO_PIN_5);
        last_blink_time = HAL_GetTick();
    }

    // ==========================================================
    // [FUNKCJONALNOŚĆ 3: RX WATCHDOG - DETEKCJA ZAWIESZENIA]
    // ==========================================================
    if (is_transmitting == 0) // Tylko w trybie odbioru
    {
        // Jeśli minęły 2 sekundy ciszy (brak callbacka)...
        if (HAL_GetTick() - last_rx_timestamp > 2000)
        {
            // ...uznajemy, że radio mogło się zawiesić. Resetujemy nasłuch.
            Radio.Rx(0);
            last_rx_timestamp = HAL_GetTick(); // Reset licznika
        }
    }

    // 3. Obsługa wysyłania pakietu (gdy timer uzbierał bufor)
    if (packet_ready == 1)
    {
        SubghzApp_SendPacket(tx_buffer[ready_buf_idx], PAYLOAD_LEN);
        packet_ready = 0; // Odblokuj bufor dopiero po zleceniu wysyłki
    }
  }
}

/**
  * @brief System Clock Configuration
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSEState = RCC_HSE_OFF;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLLMUL_6;
  RCC_OscInitStruct.PLL.PLLDIV = RCC_PLLDIV_3;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) Error_Handler();

  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);
  while (__HAL_PWR_GET_FLAG(PWR_FLAG_VOS) != RESET) {};

  RCC_ClkInitStruct.ClockType = (RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2);
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_1) != HAL_OK) Error_Handler();
}

/* --- INIT FUNCTIONS --- */
static void MX_ADC_Init(void)
{
  ADC_ChannelConfTypeDef sConfig = {0};
  hadc.Instance = ADC1;
  hadc.Init.OversamplingMode = DISABLE;
  hadc.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV2;
  hadc.Init.Resolution = ADC_RESOLUTION_12B;
  hadc.Init.SamplingTime = ADC_SAMPLETIME_12CYCLES_5; // Szybkie próbkowanie
  hadc.Init.ScanConvMode = ADC_SCAN_DIRECTION_FORWARD;
  hadc.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  HAL_ADC_Init(&hadc);
  sConfig.Channel = ADC_CHANNEL_0;
  sConfig.Rank = ADC_RANK_CHANNEL_NUMBER;
  HAL_ADC_ConfigChannel(&hadc, &sConfig);
}

static void MX_DAC_Init(void)
{
  DAC_ChannelConfTypeDef sConfig = {0};
  hdac.Instance = DAC;
  HAL_DAC_Init(&hdac);
  sConfig.DAC_Trigger = DAC_TRIGGER_NONE;
  sConfig.DAC_OutputBuffer = DAC_OUTPUTBUFFER_ENABLE;
  HAL_DAC_ConfigChannel(&hdac, &sConfig, DAC_CHANNEL_1);
}

static void MX_TIM6_Init(void)
{
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  __HAL_RCC_TIM6_CLK_ENABLE();
  HAL_NVIC_SetPriority(TIM6_DAC_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(TIM6_DAC_IRQn);

  htim6.Instance = TIM6;
  htim6.Init.Prescaler = 31;
  htim6.Init.CounterMode = TIM_COUNTERMODE_UP;
  // Timer 124 daje idealne 8.0 kHz przy zegarze 32MHz
  htim6.Init.Period = 124;
  htim6.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  HAL_TIM_Base_Init(&htim6);
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  HAL_TIMEx_MasterConfigSynchronization(&htim6, &sMasterConfig);
}

static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_5|GPIO_PIN_6, GPIO_PIN_RESET);

  GPIO_InitStruct.Pin = GPIO_PIN_2;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_5|GPIO_PIN_6;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
}

/* USER CODE BEGIN 4 */
void TIM6_DAC_IRQHandler(void)
{
  HAL_TIM_IRQHandler(&htim6);
}

// === GŁÓWNA PĘTLA AUDIO (PRZERWANIE TIMERA 8kHz) ===
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM6)
    {
        uint8_t btn = HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_2);

        // --- TX (NADAWANIE) ---
        if (btn == GPIO_PIN_RESET)
        {
            is_transmitting = 1;
            is_buffering = 1; // Gdy skończymy mówić, odbiornik będzie musiał zbuforować
            rx_read_tail = rx_write_head;
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_SET);

            HAL_ADC_Start(&hadc);
            if (HAL_ADC_PollForConversion(&hadc, 0) == HAL_OK)
            {
                // Odczyt surowy 12-bit
                int32_t val = HAL_ADC_GetValue(&hadc);

                // [FUNKCJONALNOŚĆ 4: SOFT GAIN & LIMITER]
                // Poprawa jakości dźwięku i zapobieganie przesterowaniu
                val = val - 2048;     // Usuń DC offset
                val = (val * 9) / 10; // Lekkie tłumienie (90%), redukuje szum i charczenie
                val = val + 2048;     // Dodaj DC offset

                if (val > 4095) val = 4095;
                if (val < 0) val = 0;

                uint8_t sample = (uint8_t)(val >> 4);

                tx_buffer[tx_buf_idx][tx_pos++] = sample;

                // Sprawdzamy, czy bufor pełny
                if (tx_pos >= PAYLOAD_LEN)
                {
                    // [FUNKCJONALNOŚĆ 5: DROP PACKET LOGIC]
                    // Jeśli radio jest zajęte (poprzedni pakiet nie wyszedł),
                    // ignorujemy ten bufor zamiast blokować system.
                    if (packet_ready == 0)
                    {
                        ready_buf_idx = tx_buf_idx;
                        packet_ready = 1;
                        tx_buf_idx = !tx_buf_idx;
                    }
                    // else: DROP PACKET (trudno, lepiej stracić 8ms dźwięku niż zwiesić radio)

                    tx_pos = 0;
                }
            }
        }
        // --- RX (ODBIÓR) ---
        else
        {
            is_transmitting = 0;
            tx_pos = 0;
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_RESET);

            int16_t data_count = rx_write_head - rx_read_tail;
            if (data_count < 0) data_count += RX_BUFFER_SIZE;

            // [FUNKCJONALNOŚĆ 2: JITTER BUFFER]
            if (is_buffering)
            {
                // [FUNKCJONALNOŚĆ 6: ANTI-POP (CISZA BEZ STRZAŁÓW)]
                // Trzymamy ostatni poziom napięcia zamiast zerować DAC.
                HAL_DAC_SetValue(&hdac, DAC_CHANNEL_1, DAC_ALIGN_8B_R, last_valid_sample);

                // Czekamy na uzbieranie zapasu danych (BUFFER_THRESHOLD)
                if (data_count >= BUFFER_THRESHOLD)
                {
                    is_buffering = 0; // Start odtwarzania
                }
            }
            else
            {
                // Odtwarzanie normalne
                if (data_count > 0)
                {
                    uint8_t sample = rx_audio_buffer[rx_read_tail];
                    last_valid_sample = sample; // Zapamiętaj na wypadek ciszy

                    HAL_DAC_SetValue(&hdac, DAC_CHANNEL_1, DAC_ALIGN_8B_R, sample);
                    rx_read_tail = (rx_read_tail + 1) % RX_BUFFER_SIZE;
                }
                else
                {
                    // Bufor pusty -> Wracamy do buforowania
                    is_buffering = 1;
                    HAL_DAC_SetValue(&hdac, DAC_CHANNEL_1, DAC_ALIGN_8B_R, last_valid_sample);
                }
            }
        }
    }
}
/* USER CODE END 4 */

void Error_Handler(void) { __disable_irq(); while (1){} }
