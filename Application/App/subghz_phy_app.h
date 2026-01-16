/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    subghz_phy_app.h
  * @author  MCD Application Team
  * @brief   Header of application of the SubGHz_Phy Middleware
  ******************************************************************************
  */
/* USER CODE END Header */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __SUBGHZ_PHY_APP_H__
#define __SUBGHZ_PHY_APP_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdint.h>  // <--- TO JEST NAPRAWA BŁĘDU (Definicja uint8_t/uint16_t)
#include <stdbool.h> // Dodajemy też to dla typu 'bool' i 'false'
/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* MODEM type: one shall be 1 the other shall be 0 */
#define USE_MODEM_LORA  0
#define USE_MODEM_FSK   1

#define REGION_EU868

#if defined( REGION_AS923 )
#define RF_FREQUENCY                                923000000 /* Hz */
#elif defined( REGION_AU915 )
#define RF_FREQUENCY                                915000000 /* Hz */
#elif defined( REGION_CN470 )
#define RF_FREQUENCY                                470000000 /* Hz */
#elif defined( REGION_CN779 )
#define RF_FREQUENCY                                779000000 /* Hz */
#elif defined( REGION_EU433 )
#define RF_FREQUENCY                                433000000 /* Hz */
#elif defined( REGION_EU868 )
#define RF_FREQUENCY                                868000000 /* Hz */
#elif defined( REGION_KR920 )
#define RF_FREQUENCY                                920000000 /* Hz */
#elif defined( REGION_IN865 )
#define RF_FREQUENCY                                865000000 /* Hz */
#elif defined( REGION_US915 )
#define RF_FREQUENCY                                915000000 /* Hz */
#elif defined( REGION_RU864 )
#define RF_FREQUENCY                                864000000 /* Hz */
#else
#error "Please define a frequency band in the compiler options."
#endif /* REGION_XXxxx */

#define TX_OUTPUT_POWER                             14        /* dBm */

#if (( USE_MODEM_LORA == 1 ) && ( USE_MODEM_FSK == 0 ))
#define LORA_BANDWIDTH                              0         /* [0: 125 kHz, 1: 250 kHz, 2: 500 kHz, 3: Reserved] */
#define LORA_SPREADING_FACTOR                       7         /* [SF7..SF12] */
#define LORA_CODINGRATE                             1         /* [1: 4/5, 2: 4/6, 3: 4/7, 4: 4/8] */
#define LORA_PREAMBLE_LENGTH                        8         /* Same for Tx and Rx */
#define LORA_SYMBOL_TIMEOUT                         5         /* Symbols */
#define LORA_FIX_LENGTH_PAYLOAD_ON                  false
#define LORA_IQ_INVERSION_ON                        false

#elif (( USE_MODEM_LORA == 0 ) && ( USE_MODEM_FSK == 1 ))

// --- USTAWIENIA DLA AUDIO STREAMING (WALKIE TALKIE) ---
#define FSK_FDEV                                    50000     /* Hz */

// 100kbps to wystarczający zapas dla audio 64kbps + nagłówków
#define FSK_DATARATE                                125000    /* bps */

// Szerokość pasma 250kHz pokrywa sygnał (200kHz) + błędy kwarcu
#define FSK_BANDWIDTH                               250000    /* Hz */

// AFC (Auto Frequency Correction) również na 250k dla szybkiego dostrojenia
#define FSK_AFC_BANDWIDTH                           250000    /* Hz */

// Preambuła 15 bajtów daje radiu ok. 1.2ms na wybudzenie i synchronizację
#define FSK_PREAMBLE_LENGTH                         10        /* Bajty */

// Stała długość pakietu wyłączona (korzystamy z dynamicznej w bibliotece)
#define FSK_FIX_LENGTH_PAYLOAD_ON                   false

#else
#error "Please define a modem in the compiler subghz_phy_app.h."
#endif /* USE_MODEM_LORA | USE_MODEM_FSK */

// --- WAŻNE: Musi być 250, żeby pasowało do bufora w main.c ---
#define PAYLOAD_LEN                                 64

/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* External variables --------------------------------------------------------*/
/* USER CODE BEGIN EV */

/* USER CODE END EV */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
/**
  * @brief  Init Subghz Application
  */
void SubghzApp_Init(void);

// Deklaracja funkcji wysyłającej (widoczna dla main.c)
void SubghzApp_SendPacket(uint8_t *pData, uint16_t size);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

#ifdef __cplusplus
}
#endif

#endif /*__SUBGHZ_PHY_APP_H__*/

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
