/*
 * spi_protocol.c
 *
 *  Created on: Oct 26, 2025
 *      Author: Audio Mux Project
 *
 *  SPI 통신 프로토콜 구현
 */

#include "spi_protocol.h"
#include "command_handler.h"
#include <string.h>
#include <stdio.h>

/* SPI 전송 버퍼 (RAM_D1_DMA - DMA 접근 최적화, 캐시 OFF) */
uint8_t spi_tx_buffer[SPI_SLAVE_COUNT][SPI_BUFFER_SIZE]
    __attribute__((section(".ram_d1_dma")))
    __attribute__((aligned(32)));

/* Slave 설정 (CS 및 RDY 핀 매핑) */
static const SPI_SlaveConfig_t slave_config[SPI_SLAVE_COUNT] = {
    {OT_SPI1_NSS1_GPIO_Port, OT_SPI1_NSS1_Pin, IN_SPI1_RDY1_GPIO_Port, IN_SPI1_RDY1_Pin},  // Slave 0
    {OT_SPI1_NSS2_GPIO_Port, OT_SPI1_NSS2_Pin, IN_SPI1_RDY2_GPIO_Port, IN_SPI1_RDY2_Pin},  // Slave 1
    {OT_SPI1_NSS3_GPIO_Port, OT_SPI1_NSS3_Pin, IN_SPI1_RDY3_GPIO_Port, IN_SPI1_RDY3_Pin}   // Slave 2
};

/* SPI 핸들 (전역 변수, main.c에서 extern 선언됨) */
static SPI_HandleTypeDef *hspi_protocol = NULL;

/**
 * @brief  SPI 프로토콜 초기화
 */
void spi_protocol_init(SPI_HandleTypeDef *hspi)
{
    hspi_protocol = hspi;

    /* 모든 CS 핀을 HIGH로 설정 (비선택 상태) */
    for (uint8_t i = 0; i < SPI_SLAVE_COUNT; i++) {
        HAL_GPIO_WritePin(slave_config[i].cs_port, slave_config[i].cs_pin, GPIO_PIN_SET);
    }

    printf("SPI Protocol: Initialized\r\n");
}

/**
 * @brief  Slave 선택 (CS 핀 LOW)
 * @note   Hardware NSS 모드: CS LOW 직후 즉시 SPI 전송 시작
 *         지연 없음! (이전 100us 지연 제거됨)
 *         참고: https://github.com/trionking/stm32h523-spi-hardware-nss-dma
 */
void spi_select_slave(uint8_t slave_id)
{
    if (slave_id >= SPI_SLAVE_COUNT) {
        return;
    }

    HAL_GPIO_WritePin(slave_config[slave_id].cs_port, slave_config[slave_id].cs_pin, GPIO_PIN_RESET);
    // Hardware NSS: CS LOW 즉시 Slave 수신 시작 - 지연 금지!
}

/**
 * @brief  Slave 선택 해제 (CS 핀 HIGH)
 * @note   Hardware NSS 모드: SPI 전송 완료 후 즉시 CS HIGH
 *         지연 없음! (이전 짧은 지연 제거됨)
 */
void spi_deselect_slave(uint8_t slave_id)
{
    if (slave_id >= SPI_SLAVE_COUNT) {
        return;
    }

    HAL_GPIO_WritePin(slave_config[slave_id].cs_port, slave_config[slave_id].cs_pin, GPIO_PIN_SET);
    // Hardware NSS: 지연 금지!
}

/**
 * @brief  RDY 핀 상태 확인 (Active Low)
 * @note   LOW = Ready (1), HIGH = Busy (0)
 */
uint8_t spi_check_ready(uint8_t slave_id)
{
    if (slave_id >= SPI_SLAVE_COUNT) {
        return 0;
    }

    GPIO_PinState state = HAL_GPIO_ReadPin(slave_config[slave_id].rdy_port, slave_config[slave_id].rdy_pin);
    return (state == GPIO_PIN_RESET) ? 1 : 0;  // Active Low: LOW = ready (1), HIGH = busy (0)
}

/**
 * @brief  명령 패킷 전송
 */
HAL_StatusTypeDef spi_send_command(uint8_t slave_id, uint8_t channel, uint8_t cmd, uint16_t param)
{
    SPI_CommandPacket_t packet;
    HAL_StatusTypeDef status;

    if (slave_id >= SPI_SLAVE_COUNT || hspi_protocol == NULL) {
        return HAL_ERROR;
    }

    /* 명령 패킷 구성 (5바이트 - slave_id 제거됨) */
    packet.header = SPI_CMD_HEADER;
    packet.channel = channel;
    packet.cmd = cmd;
    packet.param_h = (param >> 8) & 0xFF;
    packet.param_l = param & 0xFF;

    /* 디버그: 패킷 내용 출력 (CS LOW 이전에 출력) */
    printf("[DEBUG] Sending to Slave%d: %02X %02X %02X %02X %02X (%u bytes)\r\n",
           slave_id, packet.header, packet.channel, packet.cmd, packet.param_h, packet.param_l,
           sizeof(SPI_CommandPacket_t));

    /* 패킷 전송 - CS LOW부터 HIGH까지 최소 시간 유지 */
    spi_select_slave(slave_id);

    /* Slave 외부 인터럽트 처리 대기 (1ms) */
    HAL_Delay(1);

    status = HAL_SPI_Transmit(hspi_protocol, (uint8_t*)&packet, sizeof(SPI_CommandPacket_t), 100);
    spi_deselect_slave(slave_id);

    /* 디버그: 전송 결과 출력 (CS HIGH 이후) */
    printf("[DEBUG] SPI result: %s (status=%d)\r\n", (status == HAL_OK) ? "OK" : "FAILED", status);

    if (status == HAL_OK) {
        printf("SPI: Sent cmd=0x%02X to Slave%d Ch%d param=%u\r\n", cmd, slave_id, channel, param);
    } else {
        printf("SPI: Failed to send command (error %d)\r\n", status);
    }

    return status;
}

/**
 * @brief  데이터 패킷 전송 (폴링 모드로 변경 - DMA 제거)
 * @note   DMA 제거 이유:
 *         - SPI1 Master 1개만 사용 (동시 전송 불필요)
 *         - DMA 전송 중 USB CDC 인터럽트 충돌 발생
 *         - 코드 단순화 및 디버깅 용이
 */
HAL_StatusTypeDef spi_send_data_dma(uint8_t slave_id, uint8_t channel, uint16_t *samples, uint16_t num_samples)
{
    HAL_StatusTypeDef status;
    uint8_t *tx_buf;
    SPI_DataPacketHeader_t *header;

    if (slave_id >= SPI_SLAVE_COUNT || hspi_protocol == NULL || samples == NULL || num_samples == 0) {
        return HAL_ERROR;
    }

    /* 전송 버퍼 가져오기 */
    tx_buf = spi_tx_buffer[slave_id];

    /* 데이터 패킷 헤더 구성 (4바이트 - slave_id 제거됨) */
    header = (SPI_DataPacketHeader_t*)tx_buf;
    header->header = SPI_DATA_HEADER;
    header->channel = channel;
    header->length_h = (num_samples >> 8) & 0xFF;
    header->length_l = num_samples & 0xFF;

    /* 오디오 데이터 복사 (헤더 이후) */
    memcpy(tx_buf + sizeof(SPI_DataPacketHeader_t), samples, num_samples * 2);

    /* 전송 크기: 헤더(4) + 오디오 데이터(num_samples * 2) */
    uint32_t tx_size = sizeof(SPI_DataPacketHeader_t) + (num_samples * 2);

    /* 디버그: 전송 정보 출력 (CS LOW 이전) */
    printf("[SPI_TX] DATA Packet to Slave%d Ch%d:\r\n", slave_id, channel);
    printf("         sample_count=%u\r\n", num_samples);
    printf("         Header bytes: %u\r\n", sizeof(SPI_DataPacketHeader_t));
    printf("         Sample bytes: %u (= %u samples × 2)\r\n", num_samples * 2, num_samples);
    printf("         Total bytes: %lu\r\n", tx_size);
    printf("         First 8 bytes: %02X %02X %02X %02X %02X %02X %02X %02X\r\n",
           tx_buf[0], tx_buf[1], tx_buf[2], tx_buf[3],
           tx_buf[4], tx_buf[5], tx_buf[6], tx_buf[7]);

    /* CS 선택 */
    spi_select_slave(slave_id);

    /* Slave 외부 인터럽트 처리 대기 (1ms) */
    HAL_Delay(1);

    /* 폴링 모드 전송 (CS LOW → 1ms delay → TX data → CS HIGH) */
    /* Timeout: 대용량 데이터 전송 고려 (최대 4100바이트 → ~100ms) */
    status = HAL_SPI_Transmit(hspi_protocol, tx_buf, tx_size, 1000);

    /* 전송 완료 후 즉시 CS 해제 */
    spi_deselect_slave(slave_id);

    if (status != HAL_OK) {
        printf("SPI: Failed to send data (error %d), SPI_State=%d, ErrorCode=0x%lx\r\n",
               status, hspi_protocol->State, hspi_protocol->ErrorCode);
        return status;
    }

    printf("SPI: Sent %u samples to Slave%d Ch%d (%lu bytes)\r\n",
           num_samples, slave_id, channel, tx_size);

    return HAL_OK;
}

/**
 * @brief  DMA 전송 완료 대기 (폴링 모드로 변경하여 더 이상 사용 안 함)
 * @note   하위 호환성을 위해 함수 유지, 즉시 OK 반환
 */
HAL_StatusTypeDef spi_wait_dma_complete(uint32_t timeout_ms)
{
    (void)timeout_ms;  // 미사용 파라미터
    return HAL_OK;  // 폴링 모드에서는 전송이 이미 완료됨
}

/**
 * @brief  SPI 전송 버퍼 가져오기
 */
uint8_t* spi_get_tx_buffer(uint8_t slave_id)
{
    if (slave_id >= SPI_SLAVE_COUNT) {
        return NULL;
    }
    return spi_tx_buffer[slave_id];
}

/**
 * @brief  SPI TX DMA 완료 콜백 (폴링 모드로 변경하여 더 이상 사용 안 함)
 * @note   하위 호환성을 위해 함수 유지, 빈 구현
 */
void HAL_SPI_TxCpltCallback(SPI_HandleTypeDef *hspi)
{
    (void)hspi;  // 미사용 파라미터
    /* 폴링 모드에서는 콜백 불필요 */
}
