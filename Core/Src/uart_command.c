/*
 * uart_command.c
 *
 *  UART 명령 파서 구현
 */

#include "uart_command.h"
#include "command_handler.h"
#include "ansi_colors.h"
#include "usbd_cdc_if.h"  // USB CDC 전송 함수
#include "ring_buffer.h"   // 큐 함수
#include "user_com.h"      // uart2_stat_ST, queues
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdbool.h>

// 전역 변수
static UART_HandleTypeDef *huart_cmd = NULL;
static char uart_rx_line_buffer[UART_CMD_MAX_LENGTH];
static CmdTransport_t current_transport = CMD_TRANSPORT_UART;  // 기본값: UART

// 초기화
void uart_command_init(UART_HandleTypeDef *huart)
{
    if (huart == NULL) {
        printf("[ERROR] uart_command_init: huart is NULL!\r\n");
        return;
    }

    huart_cmd = huart;

    printf("[DEBUG] UART2 command init: START\r\n");
    UART2_Process_TX_Queue();  // 즉시 전송

    // DMA 및 IDLE 인터럽트는 init_UART_COM()에서 이미 시작됨
    // 여기서는 추가 설정만 수행

    printf("[DEBUG] UART2 command init: COMPLETE\r\n");
    UART2_Process_TX_Queue();
}

/**
 * @brief UART2 IDLE 인터럽트 콜백 - 사용 안 함 (Stub 함수)
 * @note  stm32h7xx_it.c의 USART2_IRQHandler에서 직접 처리
 *        DMA Abort/Restart 방식 사용 (uart2_stat_ST.uart_rx_dma_buf)
 */
void uart_command_rx_callback(void)
{
    // 이 함수는 호출되지 않음
    // UART2 IDLE 인터럽트는 stm32h7xx_it.c:USART2_IRQHandler에서 직접 처리
}

/**
 * @brief UART2에서 한 줄 읽기 (CR/LF 종료 기준)
 * @param line_buf 출력 버퍼
 * @return true: 라인 수신 완료, false: 아직 라인 완료 안됨
 */
bool UART2_GetLine(char *line_buf)
{
    uint16_t q_len;
    uint8_t rx_dat;
    bool line_received = false;
    static bool skip_next_lf = false;  // CR 다음의 LF 건너뛰기
    static uint32_t debug_count = 0;

    q_len = Len_queue(&rx_UART2_queue);
    if (q_len) {
        for (uint16_t i = 0; i < q_len; i++) {
            rx_dat = Dequeue(&rx_UART2_queue);

            // CR 다음의 LF는 건너뛰기
            if (skip_next_lf && rx_dat == '\n') {
                skip_next_lf = false;
                continue;
            }
            skip_next_lf = false;

            // CR 또는 LF 체크
            if (rx_dat == '\r' || rx_dat == '\n') {
                // 라인 큐에 데이터가 있으면 명령 완료
                uint16_t line_len = Len_queue(&rx_UART2_line_queue);
                if (line_len > 0) {
                    Dequeue_bytes(&rx_UART2_line_queue, (uint8_t*)line_buf, line_len);
                    line_buf[line_len] = '\0';  // NULL 종료
                    line_received = true;

                    // CR인 경우 다음 LF 건너뛰기 플래그 설정
                    if (rx_dat == '\r') {
                        skip_next_lf = true;
                    }

                    // 현재 라인만 처리하고 리턴 (다음 명령은 다음 호출에서 처리)
                    break;
                } else {
                    // 디버그: 빈 라인 감지 (처음 5번만 출력)
                    if (debug_count < 5) {
                        debug_count++;
                        printf("[DEBUG] Empty line detected (CR/LF without data)\r\n");
                    }
                }
            }
            else {
                // 일반 문자는 라인 큐에 추가
                Enqueue(&rx_UART2_line_queue, rx_dat);
            }
        }
    }

    return line_received;
}

// 명령 파싱
void parse_and_execute_command(char *cmd_line)
{
    UartCommand_t cmd;
    char *token;

    // 초기화
    memset(&cmd, 0, sizeof(cmd));
    cmd.argc = 0;

    // 첫 번째 토큰 (명령어)
    token = strtok(cmd_line, " ");
    if (token == NULL) {
        return;  // 빈 명령
    }

    strncpy(cmd.command, token, sizeof(cmd.command) - 1);

    // 나머지 토큰 (인수)
    while ((token = strtok(NULL, " ")) != NULL && cmd.argc < UART_CMD_MAX_ARGS) {
        cmd.argv[cmd.argc++] = token;
    }

    // 명령 실행
    execute_command(&cmd);
}

// 전송 방식 설정
void set_command_transport(CmdTransport_t transport)
{
    // Transport가 실제로 변경될 때만 메시지 출력
    if (current_transport != transport) {
        current_transport = transport;
        printf("[DEBUG] Command transport changed to %s\r\n",
               transport == CMD_TRANSPORT_UART ? "UART" : "USB CDC");
    }
}

// 현재 전송 방식 반환
CmdTransport_t get_command_transport(void)
{
    return current_transport;
}

// USB CDC 초기화
void usb_cdc_command_init(void)
{
    current_transport = CMD_TRANSPORT_USB_CDC;
    printf("[DEBUG] USB CDC command interface initialized\r\n");
}

/**
 * @brief PC로 응답 메시지 전송 (Transport Layer 추상화)
 * @note  함수명은 uart_send_response()이지만 실제로는 current_transport에 따라
 *        USB CDC 또는 UART2로 전송됨 (현재는 USB CDC 사용 중)
 * @param format printf 형식 문자열
 * @param ...    가변 인자
 * @details 전송 완료까지 blocking (다음 호출 시 충돌 방지)
 * @todo  추후 리팩토링 시 send_response() 또는 cmd_send_response()로 이름 변경 권장
 */
void uart_send_response(const char *format, ...)
{
    char buffer[512];
    va_list args;

    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    size_t len = strlen(buffer);

    // 전송 방식에 따라 다르게 전송
    if (current_transport == CMD_TRANSPORT_USB_CDC) {
        // USB CDC로 전송 - UserTxBufferHS에 복사하여 전송
        extern USBD_HandleTypeDef hUsbDeviceHS;
        extern uint8_t UserTxBufferHS[APP_TX_DATA_SIZE];

        USBD_CDC_HandleTypeDef *hcdc = (USBD_CDC_HandleTypeDef*)hUsbDeviceHS.pClassData;

        // pClassData NULL 체크 (빠른 실패)
        if (hcdc == NULL) {
            return;  // 조용히 실패 (무한 재귀 방지)
        }

        uint8_t result;
        uint32_t retry_count = 0;
        const uint32_t max_retries = 50;  // 50회로 감소 (최대 50ms)

        // 이전 전송 완료 대기
        while (hcdc->TxState != 0 && retry_count < max_retries) {
            retry_count++;
            HAL_Delay(1);  // 1ms 대기 - 인터럽트 처리 시간 제공
        }

        if (retry_count >= max_retries) {
            // 타임아웃 - 조용히 실패
            return;
        }

        // UserTxBufferHS에 데이터 복사 (버퍼 수명 문제 해결)
        if (len > APP_TX_DATA_SIZE) {
            len = APP_TX_DATA_SIZE;
        }
        memcpy(UserTxBufferHS, buffer, len);

        // 전송 (비동기 방식)
        result = CDC_Transmit_HS(UserTxBufferHS, len);
        if (result == USBD_BUSY) {
            // Busy 상태면 잠시 후 재시도
            HAL_Delay(1);
            result = CDC_Transmit_HS(UserTxBufferHS, len);
        }

        // 전송 실패 시 조용히 리턴 (printf 사용 안 함)

        // 전송 완료까지 대기 (다음 호출을 위해)
        if (result == USBD_OK) {
            retry_count = 0;
            while (hcdc->TxState != 0 && retry_count < max_retries) {
                retry_count++;
                HAL_Delay(1);  // 1ms 대기 - 인터럽트 처리 시간 제공
            }
        }
    } else {
        // UART로 전송 - printf와 동일하게 큐 기반으로 전송
        // 직접 HAL_UART_Transmit() 사용 시 printf와 충돌 가능
        extern void Enqueue_bytes(Queue *queue, uint8_t *buffer, uint32_t length);
        extern Queue tx_UART2_queue;
        extern void UART2_Process_TX_Queue(void);

        // TX 큐에 추가
        Enqueue_bytes(&tx_UART2_queue, (uint8_t*)buffer, len);

        // 즉시 전송 시도
        UART2_Process_TX_Queue();
    }
}

// 에러 응답
void uart_send_error(int code, const char *message)
{
    uart_send_response(ANSI_RED "ERR" ANSI_RESET " %d %s\r\n", code, message);
}

/**
 * @brief UART2 명령 처리 태스크 (메인 루프에서 주기적으로 호출)
 */
void uart_command_task(void)
{
    static uint32_t cmd_count = 0;  // 명령 수신 카운터

    // UART2에서 라인 읽기
    if (UART2_GetLine(uart_rx_line_buffer)) {
        cmd_count++;

        // 디버그: 처음 5개 명령만 출력
        if (cmd_count <= 5) {
            printf("[DEBUG] UART2 CMD #%lu: '%s' (len=%u)\r\n",
                   cmd_count, uart_rx_line_buffer, strlen(uart_rx_line_buffer));
        }

        // UART2 전송 모드로 설정
        set_command_transport(CMD_TRANSPORT_UART);

        // 명령 파싱 및 처리
        parse_and_execute_command(uart_rx_line_buffer);
    }
}
