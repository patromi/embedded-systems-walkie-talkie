/*!
 * \file      subghz_phy_app.c
 *
 * \brief     Walkie-Talkie Logic implementation (Transparent Mode)
 *
 * \copyright Revised BSD License, see section \ref LICENSE.
 */
/* Includes ------------------------------------------------------------------*/
#include "platform.h"
#include "sys_app.h"
#include "subghz_phy_app.h"
#include "radio.h"
#include "app_version.h"

/* USER CODE BEGIN Includes */
#include "stm32_timer.h"
#include "stm32_seq.h"
#include "utilities_def.h"

// Deklaracja funkcji zewnętrznej - musi być zaimplementowana w main.c!
// Służy do przekazania odebranego audio do DAC.
extern void App_Audio_RxCallback(uint8_t *data, uint16_t size, int8_t rssi);
/* USER CODE END Includes */

/* External variables ---------------------------------------------------------*/
/* USER CODE BEGIN EV */
/* USER CODE END EV */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef enum
{
  RX_STATE,
  RX_TIMEOUT_STATE,
  RX_ERROR_STATE,
  TX_STATE,
  TX_TIMEOUT_STATE,
} States_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* Configurations */

// WAŻNE: 0 oznacza ciągły nasłuch (Continuous RX) - kluczowe dla Walkie Talkie
#define RX_TIMEOUT_VALUE              0
#define TX_TIMEOUT_VALUE              3000

/* Rozmiar bufora (taki sam jak w main.c) */
#define MAX_APP_BUFFER_SIZE          255

/* Konfiguracja FSK pod Audio (Szerokie pasmo, szybka transmisja) */

#define FSK_PREAMBLE_LENGTH           5         // Krótka preambuła
#define FSK_FIX_LENGTH_PAYLOAD_ON     false

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */
/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* Radio events function pointer */
static RadioEvents_t RadioEvents;

/* USER CODE BEGIN PV */
static States_t State = RX_STATE;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
static void OnTxDone(void);
static void OnRxDone(uint8_t *payload, uint16_t size, int16_t rssi, int8_t LoraSnr_FskCfo);
static void OnTxTimeout(void);
static void OnRxTimeout(void);
static void OnRxError(void);
static void WalkieTalkie_Process(void); // Zmieniona nazwa z PingPong

/* Exported functions ---------------------------------------------------------*/

// --- NOWA FUNKCJA DO WYSYŁANIA DANYCH Z MAIN.C ---
void SubghzApp_SendPacket(uint8_t *pData, uint16_t size)
{
    // Jeśli radio jest w trybie RX, przerywamy go i wysyłamy
    Radio.Send(pData, size);
}
// -------------------------------------------------

void SubghzApp_Init(void)
{
  /* USER CODE BEGIN SubghzApp_Init_1 */
  APP_LOG(TS_OFF, VLEVEL_M, "\n\rWALKIE TALKIE APP STARTED\n\r");
  /* USER CODE END SubghzApp_Init_1 */

  /* Radio initialization */
  RadioEvents.TxDone = OnTxDone;
  RadioEvents.RxDone = OnRxDone;
  RadioEvents.TxTimeout = OnTxTimeout;
  RadioEvents.RxTimeout = OnRxTimeout;
  RadioEvents.RxError = OnRxError;

  Radio.Init(&RadioEvents);

  /* USER CODE BEGIN SubghzApp_Init_2 */
  /* Radio Set frequency */
  Radio.SetChannel(RF_FREQUENCY);

  /* Radio configuration - WYMUSZAMY FSK (Lepsze do audio niż LoRa) */
  APP_LOG(TS_OFF, VLEVEL_M, "Mode: FSK Audio Streaming\n\r");

  Radio.SetTxConfig( MODEM_FSK,
                     14,             // Power 14 dBm
                     FSK_FDEV,
                     0,
                     FSK_DATARATE,
                     0,
                     FSK_PREAMBLE_LENGTH,
                     FSK_FIX_LENGTH_PAYLOAD_ON,
                     true,           // CRC On
                     0, 0, 0,
                     TX_TIMEOUT_VALUE );

  Radio.SetRxConfig( MODEM_FSK,
                     FSK_BANDWIDTH,
                     FSK_DATARATE,
                     0,
                     FSK_AFC_BANDWIDTH,
                     FSK_PREAMBLE_LENGTH,
                     0,
                     FSK_FIX_LENGTH_PAYLOAD_ON,
                     0,
                     true,           // CRC On
                     0, 0,
                     false,
                     true );         // RxContinuous = true

  Radio.SetMaxPayloadLength(MODEM_FSK, MAX_APP_BUFFER_SIZE);

  /* Start Reception immediately (Continuous Mode) */
  Radio.Rx(RX_TIMEOUT_VALUE);

  /* Register task */
  UTIL_SEQ_RegTask((1 << CFG_SEQ_Task_SubGHz_Phy_App_Process), UTIL_SEQ_RFU, WalkieTalkie_Process);
  /* USER CODE END SubghzApp_Init_2 */
}

/* Private functions ---------------------------------------------------------*/

static void OnTxDone(void)
{
//  APP_LOG(TS_ON, VLEVEL_L, "OnTxDone (Audio Sent)\n\r");
  State = TX_STATE;
  UTIL_SEQ_SetTask((1 << CFG_SEQ_Task_SubGHz_Phy_App_Process), CFG_SEQ_Prio_0);
}

static void OnRxDone(uint8_t *payload, uint16_t size, int16_t rssi, int8_t LoraSnr_FskCfo)
{
	APP_LOG(TS_ON, VLEVEL_L, "OnRxDone Size=%d Rssi=%d\n\r", size, rssi);

  // === PRZEKAZANIE DANYCH DO MAIN.C ===
  App_Audio_RxCallback(payload, size, (int8_t)rssi);
  // ====================================

  State = RX_STATE;
  UTIL_SEQ_SetTask((1 << CFG_SEQ_Task_SubGHz_Phy_App_Process), CFG_SEQ_Prio_0);
}

static void OnTxTimeout(void)
{
//  APP_LOG(TS_ON, VLEVEL_L, "OnTxTimeout\n\r");
  State = TX_TIMEOUT_STATE;
  UTIL_SEQ_SetTask((1 << CFG_SEQ_Task_SubGHz_Phy_App_Process), CFG_SEQ_Prio_0);
}

static void OnRxTimeout(void)
{
  // W trybie ciągłym rzadko występuje, ale obsługujemy
//  APP_LOG(TS_ON, VLEVEL_L, "OnRxTimeout\n\r");
  State = RX_TIMEOUT_STATE;
  UTIL_SEQ_SetTask((1 << CFG_SEQ_Task_SubGHz_Phy_App_Process), CFG_SEQ_Prio_0);
}

static void OnRxError(void)
{
//  APP_LOG(TS_ON, VLEVEL_L, "OnRxError\n\r");
  State = RX_ERROR_STATE;
  UTIL_SEQ_SetTask((1 << CFG_SEQ_Task_SubGHz_Phy_App_Process), CFG_SEQ_Prio_0);
}

/* USER CODE BEGIN PrFD */
static void WalkieTalkie_Process(void)
{
  // Prosta maszyna stanów: Zawsze wracaj do nasłuchu (RX)
  // chyba że aktualnie nadajemy (to obsłuży main.c wywołując Send)

  switch (State)
  {
    case TX_STATE:
      // Po zakończeniu nadawania, natychmiast wracamy do nasłuchu
      // żeby usłyszeć odpowiedź drugiej strony
      //APP_LOG(TS_ON, VLEVEL_L, "TX Done -> Back to RX\n\r");
      Radio.Rx(RX_TIMEOUT_VALUE);
      break;

    case RX_STATE:
      // Po odebraniu pakietu (i obsłużeniu w Callbacku), wznawiamy nasłuch
      Radio.Rx(RX_TIMEOUT_VALUE);
      break;

    case TX_TIMEOUT_STATE:
    case RX_TIMEOUT_STATE:
    case RX_ERROR_STATE:
      // W razie błędu - reset do RX
      //APP_LOG(TS_ON, VLEVEL_L, "Error/Timeout -> Reset to RX\n\r");
      Radio.Rx(RX_TIMEOUT_VALUE);
      break;

    default:
      break;
  }
}

static void OnledEvent(void *context)
{
  // Opcjonalne miganie, jeśli używasz timera LED
  // LED_Toggle(LED_RED2);
  // UTIL_TIMER_Start(&timerLed);
}
/* USER CODE END PrFD */
