/*
 * spi_test_simple.c - SPI WAV file transmission
 * Note: 폴링 모드로 변경되어 spi_wait_dma_complete() 호출 불필요
 */

#include "user_def.h"
#include "spi_protocol.h"
#include "wav_parser.h"
#include "ansi_colors.h"
#include <stdint.h>
#include <stdio.h>

#define CHUNK_SIZE 2048  // 2048 샘플씩 전송

/**
 * @brief WAV 파일을 SPI로 전송
 * @param slave_id: Slave 보드 번호 (0~2)
 * @param channel: Slave DAC 채널 번호 (0=DAC1, 1=DAC2)
 * @param filename: WAV 파일 경로 (예: "/audio/ch0/test.wav")
 */
void spi_send_file(uint8_t slave_id, uint8_t channel, const char *filename)
{
    static WAV_FileInfo_t wav_info;  // static으로 변경!
    FRESULT fres;
    static uint16_t sample_buffer[CHUNK_SIZE];  // 스택 오버플로우 방지
    uint32_t samples_read;
    uint32_t total_sent = 0;
    uint32_t chunk_count = 0;

    // 파라미터 검증
    if (slave_id >= SPI_SLAVE_COUNT) {
        printf(ANSI_RED "Error: Invalid slave_id %d (must be 0~2)\r\n" ANSI_RESET, slave_id);
        return;
    }

    if (channel > 1) {
        printf(ANSI_RED "Error: Invalid channel %d (must be 0 or 1)\r\n" ANSI_RESET, channel);
        return;
    }

    printf("\r\n" ANSI_CYAN "=== SPITEST DATA: Sending WAV File ===" ANSI_RESET "\r\n");
    printf("Target: Slave%d Ch%d\r\n", slave_id, channel);
    printf("File: %s\r\n", filename);

    // WAV 파일 열기
    fres = wav_open(&wav_info, filename);
    if (fres != FR_OK) {
        printf(ANSI_RED "Error: Failed to open WAV file (error %d)\r\n" ANSI_RESET, fres);
        return;
    }

    // WAV 파일 검증 (32kHz, Mono)
    if (!wav_is_valid(&wav_info)) {
        printf(ANSI_RED "Error: Invalid WAV format (must be 32kHz, Mono, 12/16-bit)\r\n" ANSI_RESET);
        wav_close(&wav_info);
        return;
    }

    printf(ANSI_GREEN "WAV file opened successfully\r\n" ANSI_RESET);
    printf("  Sample rate: %lu Hz\r\n", wav_info.sample_rate);
    printf("  Bits/sample: %u\r\n", wav_info.bits_per_sample);
    printf("  Total samples: %lu\r\n", wav_info.total_samples);
    printf("  Duration: %.2f seconds\r\n", (float)wav_info.total_samples / wav_info.sample_rate);
    printf("\r\n");

    // 청크 단위로 파일 읽기 및 전송
    printf(ANSI_YELLOW "Starting transmission...\r\n" ANSI_RESET);

    while (1) {
        // WAV 파일에서 샘플 읽기
        fres = wav_read_samples(&wav_info, sample_buffer, CHUNK_SIZE, &samples_read);
        if (fres != FR_OK) {
            printf(ANSI_RED "\r\nError: Failed to read WAV file (error %d)\r\n" ANSI_RESET, fres);
            break;
        }

        // 파일 끝 도달
        if (samples_read == 0) {
            break;
        }

        // RDY 핀 확인 (Slave 준비 대기)
        uint32_t timeout = 1000;  // 1초 타임아웃
        while (!spi_check_ready(slave_id) && timeout > 0) {
            HAL_Delay(1);
            timeout--;
        }

        if (timeout == 0) {
            printf(ANSI_RED "\r\nError: RDY timeout (Slave %d not ready)\r\n" ANSI_RESET, slave_id);
            break;
        }

        // SPI로 데이터 전송
        HAL_StatusTypeDef status = spi_send_data_dma(slave_id, channel, sample_buffer, samples_read);
        if (status != HAL_OK) {
            printf(ANSI_RED "\r\nError: SPI transmission failed\r\n" ANSI_RESET);
            break;
        }

        total_sent += samples_read;
        chunk_count++;

        // 진행 상황 표시 (10 청크마다)
        if (chunk_count % 10 == 0) {
            float progress = (float)total_sent / wav_info.total_samples * 100.0f;
            printf("  Progress: %lu / %lu samples (%.1f%%)\r\n",
                   total_sent, wav_info.total_samples, progress);
        }

        // Slave 처리 시간 대기
        HAL_Delay(10);
    }

    // WAV 파일 닫기
    wav_close(&wav_info);

    // 완료 표시
    if (total_sent == wav_info.total_samples) {
        printf("\r\n" ANSI_GREEN "=== Transmission Complete ===" ANSI_RESET "\r\n");
        printf("Total sent: %lu samples (%.2f seconds)\r\n",
               total_sent, (float)total_sent / wav_info.sample_rate);
        printf("Chunks sent: %lu\r\n", chunk_count);
    } else {
        printf("\r\n" ANSI_YELLOW "=== Transmission Incomplete ===" ANSI_RESET "\r\n");
        printf("Sent: %lu / %lu samples\r\n", total_sent, wav_info.total_samples);
    }

    printf("\r\n");
}
