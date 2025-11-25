/*
 * user_com.h
 *
 *  Created on: Nov 2, 2021
 *      Author: trion
 */

#ifndef INC_USER_COM_H_
#define INC_USER_COM_H_
#include <ctype.h>
#include <stdbool.h>

#include "main.h"
#include "ring_buffer.h"
#include "user_def.h"

#define PR_NOP    99        // No style
#define PR_INI    0         // initial value
#define PR_BLK    30        // Black
#define PR_RED    31        // Red
#define PR_GRN    32        // Green
#define PR_YEL    33        // Yellow
#define PR_BLE    34        // Blue
#define PR_MAG    35        // Magenta
#define PR_CYN    36        // Cyan
#define PR_WHT    37        // White

#define RX_LINE_BUFFER_SIZE	1024
#define DMA_RX_BUFFER_SIZE	1024
#define DMA_TX_BUFFER_SIZE	2048

struct uart_Stat_ST {
	uint8_t f_uart_rcvd;	// uart dma rx recieved complete flag
	uint8_t f_tx_busy;
	uint8_t cnt_rx;

	uint8_t uart_rx_line_buf[DMA_RX_BUFFER_SIZE+8];
	uint8_t uart_rx_dma_buf[DMA_RX_BUFFER_SIZE+8];
	uint8_t uart_tx_dma_buf[DMA_TX_BUFFER_SIZE+8];
	uint32_t dma_rx_len;
	uint16_t rx_CRC16;
	uint16_t tx_CRC16;
	uint16_t cal_CRC16;
};

typedef enum
{
  NOT_LINE = 0,
  RCV_LINE = 1,
  WNG_LINE = 2,
  PAS_LINE = 3,
} COM_Idy_Typ;

#define UART2_ECHO
#define UART2_ETX		'\r'

// UART2 queues and status (defined in user_com.c)
extern Queue rx_UART2_queue;
extern Queue rx_UART2_line_queue;
extern Queue tx_UART2_queue;
extern struct uart_Stat_ST uart2_stat_ST;

extern union flash_UT ufl_UT;

uint8_t atoh(char in_ascii);
uint8_t atod(char in_ascii);
uint32_t atoh_str(char *in_asc_str,uint8_t len);
uint32_t atod_str(char *in_asc_str,uint8_t len);
bool is_float(const char *str);
bool is_numeric(const char *str);

void UART_baudrate_set(UART_HandleTypeDef *tm_hart,uint32_t baud_rate);
void init_UART_COM(void);

void printf_UARTC(UART_HandleTypeDef *h_tmUART,uint8_t color,const char *str_buf,...);

// UART2_GetLine() deprecated - now in uart_command.h

void UART2_Process_TX_Queue(void);
void UART2_TX_Complete_Callback(void);
void UART2_Error_Callback(void);

#endif /* INC_USER_COM_H_ */
