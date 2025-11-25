# UART Y-MODEM 구현 요약

**작성일**: 2025-11-25 05:00
**상태**: 구현 완료 및 테스트 성공

## 개요

STM32H723 오디오 멀티플렉서 보드에서 UART2를 통한 Y-MODEM 파일 전송 구현. 기존 USB CDC Y-MODEM 구현을 UART로 확장.

## 시스템 구성

- **MCU**: STM32H723ZGT6
- **UART**: USART2, 115200 baud, 8N1
- **전송 방식**: DMA (일반 동작) → Polling (Y-MODEM 중)
- **파일 저장**: SD 카드 (FatFs)

## 핵심 구현 사항

### 1. DMA → Polling 모드 전환

Y-MODEM 프로토콜은 바이트 단위 정밀 제어가 필요하므로, 전송 시작 전 DMA를 중지하고 Polling 모드로 전환해야 합니다.

**ymodem.c - DMA 중지 및 Polling 전환:**
```c
// 1. TX queue의 모든 데이터를 DMA로 전송 완료할 때까지 대기
while (flush_retry < max_flush_retries) {
    uint16_t q_len = Len_queue(&tx_UART2_queue);
    HAL_DMA_StateTypeDef dma_state = hdma_usart2_tx.State;

    if (q_len == 0 && dma_state == HAL_DMA_STATE_READY) {
        break;
    }

    if (dma_state == HAL_DMA_STATE_READY && q_len > 0) {
        UART2_Process_TX_Queue();
    }

    HAL_Delay(1);
    flush_retry++;
}

// 2. UART DMA 완전 중지
HAL_UART_DMAStop(&huart2);

// 3. IDLE 인터럽트 비활성화
__HAL_UART_DISABLE_IT(&huart2, UART_IT_IDLE);

// 4. DMA 링크 해제
huart2.hdmatx = NULL;
huart2.hdmarx = NULL;

// 5. Polling 모드로 상태 초기화
huart2.gState = HAL_UART_STATE_READY;
huart2.RxState = HAL_UART_STATE_READY;

// 6. CR3 레지스터에서 DMA 비트 클리어
CLEAR_BIT(huart2.Instance->CR3, USART_CR3_DMAT | USART_CR3_DMAR);

// 7. RX 버퍼 클리어 (쓰레기 데이터 제거)
while (__HAL_UART_GET_FLAG(&huart2, UART_FLAG_RXNE)) {
    (void)huart2.Instance->RDR;
}
__HAL_UART_CLEAR_FLAG(&huart2, UART_CLEAR_OREF | UART_CLEAR_NEF | UART_CLEAR_FEF | UART_CLEAR_PEF);
```

### 2. printf 차단 (g_ymodem_active 플래그)

Y-MODEM 중 printf 출력이 프로토콜 데이터와 섞이면 Python 파서가 오염됩니다.

**user_com.c - printf 차단:**
```c
PUTCHAR_PROTOTYPE
{
    extern volatile uint8_t g_ymodem_active;
    if (g_ymodem_active) {
        return ch;  // Y-MODEM 중에는 모든 printf 무시
    }
    // ... 정상 출력 로직
}
```

### 3. UART vs USB CDC 타이밍 차이

**중요**: USB CDC와 UART는 ACK 후 타이밍 처리가 다릅니다.

```c
// ACK 전송 후
transmit_byte(huart, YMODEM_ACK);

// USB CDC 모드에서만 추가 지연 필요 (USB 버퍼링 특성)
// UART 모드에서는 지연 시 다음 패킷 시작 바이트를 놓쳐서 NAK 발생
if (using_cdc) {
    HAL_Delay(8);
}
```

| 항목 | USB CDC | UART |
|------|---------|------|
| ACK 후 지연 | 8ms 필요 | 불필요 (1ms만) |
| 이유 | USB 버퍼링 | 직접 전송 |

### 4. Y-MODEM 완료 후 DMA 복구

```c
// 1. DMA 링크 복구
huart2.hdmatx = &hdma_usart2_tx;
huart2.hdmarx = &hdma_usart2_rx;

// 2. CR3 레지스터에서 DMA 비트 설정
SET_BIT(huart2.Instance->CR3, USART_CR3_DMAT | USART_CR3_DMAR);

// 3. UART 상태 복구
huart2.gState = HAL_UART_STATE_READY;
huart2.RxState = HAL_UART_STATE_READY;

// 4. IDLE 인터럽트 재활성화
__HAL_UART_ENABLE_IT(&huart2, UART_IT_IDLE);

// 5. RX DMA 재시작
HAL_UART_Receive_DMA(&huart2, uart2_stat_ST.uart_rx_dma_buf, DMA_RX_BUFFER_SIZE);
```

## Python 측 수정 사항 (main.py)

### 백그라운드 시리얼 스레드 제어

SerialComm 클래스의 `run()` 메서드가 백그라운드에서 시리얼 데이터를 읽으므로, Y-MODEM 전송 시 충돌이 발생합니다.

**Y-MODEM 시작 전 스레드 정지:**
```python
def start_ymodem_transfer(self, channel, file_path):
    # 백그라운드 수신 스레드 일시 정지
    self.serial.is_running = False
    time.sleep(0.1)  # 스레드가 멈출 시간 제공

    # 시리얼 버퍼 플러시
    if hasattr(self.serial, 'flush_buffers'):
        self.serial.flush_buffers()
```

**Y-MODEM 완료 후 스레드 재시작:**
```python
def on_ymodem_finished(self, success, message):
    # 백그라운드 수신 스레드 재시작
    if not self.serial.is_running and self.serial.is_connected():
        self.serial.is_running = True
        if not self.serial.isRunning():
            self.serial.start()
```

## 테스트 결과

```
[04:54:37] Y-MODEM: Waiting for receiver... (2.wav, 229710 bytes)
[04:54:38] Y-MODEM: Sending... 11/225 packets (10.4 KB/s)
...
[04:54:59] Y-MODEM: Transfer complete! (10.5 KB/s avg, 21.4s)
[04:54:59] OK Upload complete /audio/ch0/2.wav
```

- **파일 크기**: 229,710 bytes (225 packets)
- **전송 시간**: 21.4초
- **전송 속도**: 10.5 KB/s
- **결과**: 성공

## 문제 해결 과정

| 문제 | 원인 | 해결 |
|------|------|------|
| 'C' 문자 미전송 | DMA 모드에서 polling 전환 실패 | DMA 완전 중지 및 상태 초기화 |
| 10회 재시도 1초 완료 | Python 백그라운드 스레드가 데이터 소비 | 스레드 일시 정지 |
| Unknown response 0x43 | 50ms 지연으로 패킷 놓침 | 지연 제거 |
| Unknown response 0x5B... | printf 출력이 프로토콜 오염 | g_ymodem_active 플래그로 차단 |
| Packet 2 NAK 반복 | ACK 후 8ms 지연으로 패킷 놓침 | UART에서 지연 제거 |

## 파일 목록

### 펌웨어 (수정됨)
- `Core/Src/ymodem.c` - Y-MODEM 프로토콜 구현
- `Core/Src/user_com.c` - printf 차단 로직

### Python 앱 (수정됨)
- `audio_win_app/main.py` - 스레드 제어 추가
- `audio_win_app/ymodem.py` - Y-MODEM 송신 구현
- `audio_win_app/serial_comm.py` - 시리얼 통신

## 사용 방법

1. Python 앱에서 COM 포트 연결 (115200 baud)
2. 채널 선택 후 "Upload" 버튼 클릭
3. WAV 파일 선택
4. 전송 완료 대기 (약 10.5 KB/s)

## 주의 사항

- Y-MODEM 중에는 다른 UART 명령 사용 불가
- 전송 중 printf 출력 금지 (프로토콜 오염)
- USB CDC와 UART는 타이밍이 다름 (조건부 지연 필요)
