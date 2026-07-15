/* USER CODE BEGIN Header */
/**
 ******************************************************************************
* @file		: main.c
* @project	: EECE8041 Engineering Capstone - Low-Level Code Demo
* @authors	: Group 1 - Monica (Thi Kim Thu) Tong, Rojan Joy, Kiruthika Arumugam, Akash Malaviya
* @date 	: 2026-03-31 [yyyy-mm-dd]
* @board	: Nucleo STMF441RE
* @brief	:
* This file demonstrates the integration of Group 1's physical security system.
* 	It orchestrates the OLED, RFID reader, mmWave motion sensor, and ESP8266 modules
* 	to execute the following operational scenarios during the demo:
*
* [ DEMO SCENARIOS (more details & diagram in are system_states.h) ]
* - Scenario 0: System Boot
* 	System powers on with the room presumed empty. The motion sensor is
* 	immediately activated (System Armed).
*
* - Scenario 1: Authorized Entry & Exit (No Intruder)
* 	System Armed -> Authorized card tapped -> System Disarmed (motion ignored).
* 	System remains disarmed until the last user in the room taps out to leave -> System Armed.
*
* - Scenario 2: Unauthorized Access Attempt (Empty Room)
* 	System Armed -> Unauthorized card tapped -> Access Denied. System remains Armed.
*
* - Scenario 3: Unauthorized Tap (Occupied Room)
* 	System Disarmed -> Unauthorized card is tapped -> System partially arms itself
* 	(CAUTIONED state) -> system times out after some time.
*
* - Scenario 4: Pre-existing Intruder (Hiding in the room before boot)
* 	Because the system defaults to an Armed state upon power-on (Scenario 0),
* 	any erratic movement by an intruder who sneaked in while the system was
* 	powered off will immediately trigger an alert.
*
* - Scenario 5: Error during boot or periodic health check
* 	A critical peripheral fails (motion sensor, RFID reader or the ESP) -> transition
* 	into ERROR state. Raspberry Pi is an independent/optional module so the STM doesn't
* 	need to receive any error (for this demo's purpose).
*
* [ SUBSYSTEM NOTES & DATA HANDLING ]
* - Motion Data Filtering: Incoming UART strings from the mmWave sensor are strictly
* parsed before being added to a circular buffer. Garbage strings are silently dropped,
* and consecutive duplicate distances are ignored to prevent unnecessary buffer flooding.
* Valid changes are pushed to a sliding circular buffer.
*
* - Camera Triggering: The ESP8266 commands the Raspberry Pi camera to record
* 	ONLY when the (max - min) distance within the circular buffer exceeds
* 	a predefined threshold. This guarantees that recordings are only triggered by
* 	rapid, erratic movement, filtering out ambient noise (e.g. ceiling fan turning).
*
* - Periodic health checks: done using a timer interrupt.
*
*	Inputs:
*		(NOT in use except for quick debugging) Push button: B0 (onboard) (PC13)
*			* Button is Active Low (so '0' = pressed)
*
*		SPI2: RFID reader (VCC: 3.3V)
*			SDA: PB13 (10_30)		SCK: PB10 (D6)			MOSI: PC3 (07_37)	(SDA is CS)
*			MISO: PC2 (07_35)		IRQ: PB6 (D10)			RST: PB7 (07_21)
*
*		UART1: HMMD mmWave Sensor: (VCC: 3.3V)
*			STM UART RX: PA10 (D2)	(to sensor's TX)
*
*		UART6: ESP8266
*			STM UART RX: PC7 (D9)	(to ESP TX)
*
*		VCP_RX (Terminal input -> onboard/Nucleo)
*
*		TIM4 (just internal clock, no channel): for non-blocking delay functions
*		TIM3 (follows internal clock, uses interrupt for periodic health checks)
*
*	Outputs:
*		SPI3: OLED: (VCC: 3.3V)
*			NC: N/A				DIN: PC12 (07_3)		CLK: PB12 (10_16)			(DIN is MOSI)
*			CS: PB2	(10_22)		DC: PB1 (10_24)			RES: PB0 (A3)
*				NOTE: Make sure correct SPI bus is used in ssd1331.c
*
*		UART1: HMMD mmWave Sensor: (VCC: 3.3V)
*			STM UART TX: PA9 (D8)	(to sensor's RX)
*				NOTE: this pin's still shown as active in CubeMX after configuring the UART mode to Receive Only,
*				but the STM only receives data from the sensor, and doesn't send anything to it.
*
*		UART6: ESP8266
*			STM UART TX: PC6 (10_4)	(to ESP RX)
*
*		VCP_TX (Nucleo -> Terminal)
*
* TIMER ASSUMPTION WARNING:
* 	The finite state machine module (system_states.c) relies on HAL_GetTick()
* 	for non-blocking delays (e.g., the timed CAUTIONED state cooldown).
* 	This software architecture assumes that 1 Hardware Tick = 1 Millisecond.
* 	If future developers migrate to an RTOS or modify the base timer,
* 	they MUST ensure the system tick frequency remains at 1000 Hz (1ms per tick).
*
* NOTES ON CODEBASE STRUCTURE:
* - As much as possible, I've tried to place defines & vars that directly affect
* 	other modules in their .h file, and params meant to be used only within the
* 	module in the .c file.
* - Most vars in the .c file were previously set to 'static' (check my comments
* 	in the .c to see which ones) in case they're accidentally used elsewhere.
* - However, I had to remove 'static' for unit testing, so it's now possible to
* 	accidentally call them in other modules. Please try not to, or come up with
* 	a better structure for future implementations!
*
 ******************************************************************************
 **/
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "spi.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <string.h>
#include <stdio.h>

#include "userInput.h" // to get user's character input from terminal

// OLED libraries:
#include "ssd1331.h"
#include "fonts.h"

// RFID library:
#include "rc522.h"

// Modules:
#include "system_states.h" // Finite State Machine (FSM)
#include "oled_module.h"
#include "rfid_module.h"
#include "motion_module.h"
#include "esp_module.h"
#include "health_monitor.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
// To overwrite extern vars in syscalls.c:
#define PUTCHAR_PROTOTYPE int __io_putchar(int ch)
#define GETCHAR_PROTOTYPE int __io_getchar (void)

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
/*
 * FUNCTION : HAL_GPIO_EXTI_Callback
 * DESCRIPTION : Central switchboard for all GPIOs receive interrupts.
 * PARAMETERS :
 * uint16_t GPIO_Pin : GPIO pin number
 * RETURNS : void
 */
void HAL_GPIO_EXTI_Callback (uint16_t GPIO_Pin) {
    if (GPIO_Pin == RC522_IRQ_Pin) {
        rfidExtiHandler(GPIO_Pin); // Route the interrupt to RFID module

    } // end of ISR if

    return;
} // end of func

/*
 * FUNCTION : HAL_UART_RxCpltCallback
 * DESCRIPTION : Central switchboard for all UART receive interrupts.
 * PARAMETERS :
 * UART_HandleTypeDef *huart : Pointer to the UART instance that received data
 * RETURNS : void
 */
void HAL_UART_RxCpltCallback (UART_HandleTypeDef *huart) {

    // Route USART1 interrupts to the Motion Module
    if (huart->Instance == USART1) {
        motionUartRxHandler(huart);
    }

    // Route USART6 interrupts to the ESP Module:
    else if (huart->Instance == USART6) {
    	espUartRxHandler(huart);
    }

    return;
} //end of func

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
  MX_USART2_UART_Init();
  MX_SPI2_Init();
  MX_SPI3_Init();
  MX_TIM3_Init();
  MX_TIM4_Init();
  MX_USART1_UART_Init();
  MX_USART6_UART_Init();
  /* USER CODE BEGIN 2 */
  printf("\n\rGroup 1's Capstone Demo:\n\r===\n\r");

  // Init modules & peripherals:
  /* NOTE: for motion sensor, relevant UART & GPIO ports are already initialized from the .ioc file. */
  printf("Initializing...\n\r");
  ssd1331_init(); // Init OLED
  initRfid(); // Init RFID reader (SPI2)
  enableRfidMode(); // Init RFID interrupt
  initMotionInterrupt(); // Start the UART1 background listening
  initEspInterrupt(); // Start ESP module / UART6
  HAL_TIM_Base_Start_IT(&htim3); // Starts the 1-second Health Check Timer


  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
	  // Poll the interrupt flags (the ISR runs separately from the main while(1) loop and its only task is to change the flag):
	  rfidProcessTask();

	  // Poll the Motion Sensor-related flags:
	  runMotionTask();

	  // Poll the ESP-related flags:
	  runEspTask();

	  // If system's in Caution state, check if its transition timer has expired:
	  processStateTimers(HAL_GetTick());

	  // Periodic health check:
	  processHealthChecks();

	  // SLEEP MODE: Pauses CPU clock until ANY interrupt fires:
	  HAL_PWR_EnterSLEEPMode(PWR_MAINREGULATOR_ON, PWR_SLEEPENTRY_WFI); // sleep until next RFID read, motion sensor read or next health check

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  } // end of while(1)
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
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 100;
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
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */
PUTCHAR_PROTOTYPE
{
  /* Place your implementation of fputc here */
  /* e.g. write a character to the USART1 and Loop until the end of transmission */
  HAL_UART_Transmit(&huart2, (uint8_t *)&ch, 1, 0xFFFF);
  return ch;
}

GETCHAR_PROTOTYPE
{
  uint8_t ch = 0;
  // Clear the Overrun flag just before receiving the first character
  __HAL_UART_CLEAR_OREFLAG(&huart2);

  HAL_UART_Receive(&huart2, (uint8_t *)&ch, 1, 5);
  return ch;
}
/* USER CODE END 4 */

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
#ifdef USE_FULL_ASSERT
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
