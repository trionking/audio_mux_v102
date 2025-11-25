/*
 * user_com.c
 *
 *  Created on: Nov 2, 2021
 *      Author: trion
 */
#include <ctype.h>
#include <stdbool.h>

#include "stdio.h"
#include "stdarg.h"
#include "string.h"
#include "math.h"

#include "main.h"
#include "ring_buffer.h"
#include "user_com.h"
#include "user_def.h"
#include "string.h"
#include  <errno.h>
#include  <sys/unistd.h>

extern UART_HandleTypeDef huart2;
extern DMA_HandleTypeDef hdma_usart2_tx;

// UART2 queue
Queue rx_UART2_queue;
Queue rx_UART2_line_queue;
Queue tx_UART2_queue;


// UART DMA 버퍼는 RAM_D2에 배치 (DMA 접근 가능)
// DTCMRAM은 CPU만 접근 가능하므로 DMA 사용 불가!
__attribute__((section(".ram_d1_dma"))) __attribute__((aligned(32)))
struct uart_Stat_ST uart2_stat_ST = {0};


//#ifdef __GNUC__
// #define PUTCHAR_PROTOTYPE int __io_putchar(int ch)
//#else
// #define PUTCHAR_PROTOTYPE int fputc(int ch, FILE *f)
//#endif
//
//PUTCHAR_PROTOTYPE
//{
// HAL_UART_Transmit(&huart4, (uint8_t *)&ch, 1, 1);
// return ch;
//}
//
//int _write(int file, char *data, int len)
//{
//    int bytes_written;
//
//    if ((file != STDOUT_FILENO) && (file != STDERR_FILENO))
//    {
//        errno = EBADF;
//        return -1;
//    }
//
//    for (bytes_written = 0; bytes_written < len; bytes_written++)
//    {
//        __io_putchar(*data);
//        data++;
//    }
//
//    return bytes_written;
//}

#ifdef __GNUC__
 #define PUTCHAR_PROTOTYPE int __io_putchar(int ch)
#else
 #define PUTCHAR_PROTOTYPE int fputc(int ch, FILE *f)
#endif

PUTCHAR_PROTOTYPE
{
	// ========================================================================
	// Y-MODEM 진행 중: printf 완전 차단 (UART2 독점 모드)
	// ========================================================================
	extern volatile uint8_t g_ymodem_active;
	if (g_ymodem_active) {
		return ch;  // Y-MODEM 중에는 모든 printf 무시
	}

	// ========================================================================
	// Case 1: Queue not initialized yet (시스템 시작 초기에만 발생)
	// ========================================================================
	if (tx_UART2_queue.buf_size == 0)
	{
		// Blocking mode: 초기화 과정의 디버그 메시지를 안전하게 출력
		// (init_UART_COM() 호출 전에 printf가 실행되는 경우 대비)
		HAL_UART_Transmit(&huart2, (uint8_t *)&ch, 1, 10);
		return ch;
	}

	// ========================================================================
	// Case 2: Queue 초기화 완료 - Non-blocking 모드 (정상 동작)
	// ========================================================================
	// Queue에 여유 공간이 있으면 문자 저장 (10바이트 여유 확보)
	if (Len_queue(&tx_UART2_queue) < (tx_UART2_queue.buf_size - 10))
	{
		Enqueue(&tx_UART2_queue, (uint8_t)ch);
	}
	// Queue가 거의 가득 차면 문자 버림 (블로킹 방지)
	// → TIM7이 10ms마다 DMA로 전송 처리

	// 즉시 복귀 (TIM7 타이머가 백그라운드에서 DMA 전송 처리)
	return ch;
}

 int _write(int file, char *data, int len)
 {
     int bytes_written;

     if ((file != STDOUT_FILENO) && (file != STDERR_FILENO))
     {
         errno = EBADF;
         return -1;
     }

     for (bytes_written = 0; bytes_written < len; bytes_written++)
     {
         __io_putchar(*data);
         data++;
     }

     return bytes_written;
 }



uint8_t atoh(char in_ascii)
{
    uint8_t rtn_val;

    if ( (in_ascii >= '0') && (in_ascii <= '9') )
    {
        rtn_val = in_ascii - '0';
    }
    else if ( (in_ascii >= 'a') && (in_ascii <= 'f') )
    {
        rtn_val = in_ascii - 'a' + 0x0A;
    }
    else if ( (in_ascii >= 'A') && (in_ascii <= 'F') )
    {
        rtn_val = in_ascii - 'A' + 0x0A;
    }
    else
    {
        rtn_val = 0xFF;
    }

    return rtn_val;
}

uint8_t atod(char in_ascii)
{
    uint8_t rtn_val;

    if ( (in_ascii >= '0') || (in_ascii <= '9') )
    {
        rtn_val = in_ascii - '0';
    }
    else
    {
        rtn_val = 0xFF;
    }

    return rtn_val;
}

/*
uint32_t atoh_str(char *in_asc_str,uint8_t len)
{
	uint32_t rtn_val,i,j;

	rtn_val = 0;

	for(i=0,j=1;i<len;i++,j*=0x10)
	{
		rtn_val += (uint32_t)atoh(in_asc_str[len-1-i])*j;
	}

	return rtn_val;
}
*/

uint32_t atoh_str(char *str, uint8_t len)
{
	uint32_t val = 0;
	for (uint8_t i = 0; i < len; i++)
	{
		char ch = str[i];
		uint8_t digit = atoh(ch);  // 안전하게 처리돼야 함
		val = (val << 4) | (digit & 0xF);  // 한 자리씩 shift 후 추가
	}
	return val;
}

uint32_t atod_str(char *in_asc_str,uint8_t len)
{
	uint32_t rtn_val,i,j;

	rtn_val = 0;

	for(i=0,j=1;i<len;i++,j*=10)
	{
		rtn_val += (uint32_t)atod(in_asc_str[len-1-i])*j;
	}

	return rtn_val;
}

bool is_float(const char *str)
{
	bool dot_found = false;

	if (str == NULL || *str == '\0')
		return false;

	if (*str == '+' || *str == '-')
		str++;

	if (*str == '\0') return false;

	while (*str)
	{
		if (*str == '.')
		{
			if (dot_found) return false;
			dot_found = true;
		}
		else if (!isdigit((unsigned char)*str))
		{
			return false;
		}
		str++;
	}
	return true;
}

bool is_numeric(const char *str)
{
	if (str == NULL || *str == '\0')
		return false;

	while (*str)
	{
		if (!isdigit((unsigned char)*str))
			return false;
		str++;
	}
	return true;
}

void UART_baudrate_set(UART_HandleTypeDef *tm_hart,uint32_t baud_rate)
{

  /* USER CODE BEGIN USART1_Init 0 */

  /* USER CODE END USART1_Init 0 */

  /* USER CODE BEGIN USART1_Init 1 */

  /* USER CODE END USART1_Init 1 */
  //huart1.Instance = USART1;
  //huart1.Init.BaudRate = 9600;
	tm_hart->Init.BaudRate = baud_rate;
  if (HAL_UART_Init(tm_hart) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART1_Init 2 */

  /* USER CODE END USART1_Init 2 */

}

void init_UART_COM(void)
{
	// UART2는 main.c에서 이미 115200으로 초기화됨
	// 재초기화하면 DMA 링크나 상태가 꼬일 수 있음
	//UART_baudrate_set(&huart2,115200);

	// uart2
	InitQueue(&rx_UART2_line_queue,RX_LINE_BUFFER_SIZE+8);
	InitQueue(&rx_UART2_queue,DMA_RX_BUFFER_SIZE+8);
	InitQueue(&tx_UART2_queue,DMA_TX_BUFFER_SIZE+8);  // 초기화 메시지용 큐 크기 증가

	// UART2 상태를 강제로 READY로 설정 (DMA TX를 위해)
	huart2.gState = HAL_UART_STATE_READY;

	// IDLE 인터럽트 활성화 및 DMA RX 시작
	__HAL_UART_ENABLE_IT(&huart2, UART_IT_IDLE);
	HAL_UART_Receive_DMA(&huart2, uart2_stat_ST.uart_rx_dma_buf, DMA_RX_BUFFER_SIZE);

	// 디버그: IDLE 인터럽트 활성화 확인
	printf("[DEBUG] UART2 CR1=0x%08lX (IDLEIE bit should be set)\r\n", USART2->CR1);
	printf("[DEBUG] UART2 DMA RX started, buffer size=%d\r\n", DMA_RX_BUFFER_SIZE);
	printf("*** FIRMWARE BUILD: 2025-11-25 04:10 - HAL TRANSMIT ***\r\n");

	HAL_Delay(10);
	flush_queue(&rx_UART2_queue);
}

void printf_UARTC(UART_HandleTypeDef *h_tmUART,uint8_t color,const char *str_buf,...)
{
    char tx_bb[512];
    uint32_t len=0;

    if (color != PR_NOP)
    {
			// color set
			sprintf(tx_bb,"\033[%dm",color);
			len = strlen(tx_bb);
    }


    va_list ap;
    va_start(ap, str_buf);
    vsprintf(&tx_bb[len], str_buf, ap);
    va_end(ap);

    len = strlen(tx_bb);
    tx_bb[len] = 0;
    if (h_tmUART->Instance == USART2)		// 485 UART
    {
      //Enqueue_bytes(&tx_UART2_queue,(uint8_t *)tx_bb,len);
      HAL_UART_Transmit(&huart2,(uint8_t *)tx_bb,len,1000);
    }
}


//*************************************************************************
//               이하 사용금지 예정
//               UART2_GetLine()은 uart_command.c로 이동됨
//*************************************************************************

void UART2_Process_TX_Queue(void)
{
	// Check if there's data in TX queue
	uint16_t q_len = Len_queue(&tx_UART2_queue);
	if (q_len == 0)
	{
		return;  // Nothing to send
	}

	// Check if DMA is ready (레퍼런스 코드 방식)
	if (hdma_usart2_tx.State == HAL_DMA_STATE_READY)
	{
		// Limit chunk size to DMA buffer size
		if (q_len > DMA_TX_BUFFER_SIZE)
		{
			q_len = DMA_TX_BUFFER_SIZE;
		}

		// Copy data from queue to DMA buffer
		Dequeue_bytes(&tx_UART2_queue, uart2_stat_ST.uart_tx_dma_buf, q_len);

		// DTCMRAM은 캐시를 거치지 않으므로 flush 불필요
		// Start DMA transmission
		HAL_UART_Transmit_DMA(&huart2, uart2_stat_ST.uart_tx_dma_buf, q_len);
	}
}

/**
 * @brief UART2 TX DMA complete callback
 * @note Called from HAL_UART_TxCpltCallback in stm32h7xx_it.c
 */
void UART2_TX_Complete_Callback(void)
{
	// Immediately process next chunk if available (non-blocking)
	UART2_Process_TX_Queue();
}

/**
 * @brief UART2 DMA Error Callback
 * @note Called from HAL_UART_ErrorCallback in stm32h7xx_it.c
 */
void UART2_Error_Callback(void)
{
	// 에러 플래그 클리어
	__HAL_UART_CLEAR_FLAG(&huart2, UART_CLEAR_PEF | UART_CLEAR_FEF | UART_CLEAR_NEF | UART_CLEAR_OREF);
}
