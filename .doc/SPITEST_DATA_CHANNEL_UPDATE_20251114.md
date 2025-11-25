# SPITEST DATA 명령어 채널 파라미터 추가 (2025-11-14)

## 📋 변경 요약

**목적**: Slave 보드의 2채널 독립 재생 지원을 위해 SPITEST DATA 명령어에 채널 파라미터 추가

**변경일**: 2025-11-14

## 🔄 변경 내용

### 1. 명령어 형식 변경

**기존**:
```
SPITEST DATA <slave_id>
```
- 항상 채널 0(DAC1)으로만 데이터 전송
- 채널 1(DAC2) 테스트 불가능

**변경 후**:
```
SPITEST DATA <slave_id> <channel>
```
- `slave_id`: Slave 보드 번호 (0~2)
- `channel`: Slave DAC 채널 번호 (0=DAC1, 1=DAC2)

### 2. 명령어 예시

| 명령어 | 설명 |
|-------|------|
| `SPITEST DATA 0 0` | Slave 0의 채널 0(DAC1)으로 데이터 전송 |
| `SPITEST DATA 0 1` | Slave 0의 채널 1(DAC2)으로 데이터 전송 |
| `SPITEST DATA 1 0` | Slave 1의 채널 0(DAC1)으로 데이터 전송 |
| `SPITEST DATA 2 1` | Slave 2의 채널 1(DAC2)으로 데이터 전송 |

### 3. 명령어 일관성

DATA 명령이 PLAY/STOP 명령과 동일한 파라미터 형식 사용:

| 명령어 | 형식 | 예시 |
|-------|------|------|
| **PLAY** | `SPITEST PLAY <slave_id> <channel>` | `SPITEST PLAY 0 1` |
| **STOP** | `SPITEST STOP <slave_id> <channel>` | `SPITEST STOP 0 1` |
| **DATA** | `SPITEST DATA <slave_id> <channel>` | `SPITEST DATA 0 1` |

## 📝 수정된 파일

### 1. Core/Inc/user_def.h
```c
// 기존
void spi_test_data_simple(uint8_t slave_id);

// 변경 후
void spi_test_data_simple(uint8_t slave_id, uint8_t channel);
```

### 2. Core/Src/spi_test_simple.c
- 함수 시그니처에 `channel` 파라미터 추가
- 채널 유효성 검사 추가 (0 또는 1)
- `spi_send_data_dma()` 호출 시 채널 파라미터 전달
- 디버그 메시지에 채널 정보 표시

**변경 사항**:
```c
void spi_test_data_simple(uint8_t slave_id, uint8_t channel)
{
    if (slave_id >= SPI_SLAVE_COUNT) {
        return;
    }

    if (channel > 1) {
        printf("Error: Invalid channel %d (must be 0 or 1)\r\n", channel);
        return;
    }

    // ... (생략)

    printf("\r\n=== SPITEST DATA %d %d - Simplified Test ===\r\n", slave_id, channel);
    printf("Sending 50 samples to Slave%d Ch%d\r\n", slave_id, channel);

    spi_send_data_dma(slave_id, channel, samples, 50);

    // ... (생략)
}
```

### 3. Core/Src/command_handler.c
- DATA 명령을 PLAY/STOP와 동일한 파싱 로직으로 통합
- 파라미터 개수 검증 (slave_id + channel 필수)
- 채널 범위 검증 (0~1)
- Usage 메시지 업데이트

**변경 사항**:
```c
// PLAY, STOP, DATA 명령은 slave_id와 channel 필요
if (strcmp(test_type, "PLAY") == 0 ||
    strcmp(test_type, "STOP") == 0 ||
    strcmp(test_type, "DATA") == 0) {

    if (cmd->argc < 3) {
        uart_send_error(401, "Invalid arguments: requires slave_id and channel");
        uart_send_response("Usage: SPITEST %s <slave_id> <channel>\r\n", test_type);
        return;
    }

    int slave_id = atoi(cmd->argv[1]);
    int channel = atoi(cmd->argv[2]);

    // 유효성 검사
    if (slave_id < 0 || slave_id > 2) {
        uart_send_error(402, "Invalid slave_id (must be 0~2)");
        return;
    }

    if (channel < 0 || channel > 1) {
        uart_send_error(403, "Invalid channel (must be 0 or 1)");
        return;
    }

    // DATA 명령 처리
    if (strcmp(test_type, "DATA") == 0) {
        uart_send_response(ANSI_OK " Starting Data Transfer Test (Slave %d Ch %d)\r\n",
                          slave_id, channel);
        HAL_Delay(50);
        spi_test_data_simple(slave_id, channel);
        HAL_Delay(50);
        uart_send_response(ANSI_OK " Test complete\r\n");
    }
    // ... (PLAY, STOP 처리)
}
```

**Usage 메시지 업데이트**:
```c
uart_send_response("  DATA <slave_id> <channel>  : Data transfer test\r\n");
```

### 4. CLAUDE.md
SPITEST 명령 테이블 업데이트:

```markdown
| 서브 명령 | 설명 | 예시 |
|----------|------|------|
| `SPITEST DATA <slave_id> <ch>` | 데이터 패킷 전송 테스트 | `SPITEST DATA 0 0` |
| `SPITEST PLAY <slave_id> <ch>` | PLAY 명령 전송 | `SPITEST PLAY 0 1` |
| `SPITEST STOP <slave_id> <ch>` | STOP 명령 전송 | `SPITEST STOP 0 1` |

**파라미터:**
- `slave_id`: Slave 보드 번호 (0~2)
- `ch`: Slave DAC 채널 번호 (0=DAC1, 1=DAC2)
```

## ✅ 빌드 및 테스트

### 빌드 결과
```bash
$ make -j all
...
Finished building target: audio_mux_v101.elf
   text    data     bss     dec     hex filename
 147880     352  204708  352940   562ac audio_mux_v101.elf
```

**상태**: ✅ 빌드 성공 (경고 없음)

### 테스트 방법

1. **Slave 보드 준비**:
   - DIP 스위치로 SPI 테스트 모드(Test 5) 설정
   - 시리얼 터미널 연결 (115200 baud)

2. **Main 보드 명령 실행**:
   ```
   SPITEST DATA 0 0    # Slave 0, Channel 0 테스트
   SPITEST DATA 0 1    # Slave 0, Channel 1 테스트
   ```

3. **예상 출력 (Main 보드)**:
   ```
   OK Starting Data Transfer Test (Slave 0 Ch 0)

   === SPITEST DATA 0 0 - Simplified Test ===
   Sending 50 samples to Slave0 Ch0
     Sample array size: 100 bytes (50 samples × 2 bytes)
     Expected total: 104 bytes (header 4 + samples 100)
   === Test Complete ===

   OK Test complete
   ```

4. **Slave 터미널 확인**:
   - 헤더: `0xDA` (데이터 패킷)
   - 채널: `0x00` 또는 `0x01`
   - 샘플 수: `0x00 0x32` (50개)
   - 데이터: `0x00 0x00, 0x01 0x00, 0x02 0x00, ...` (100 bytes)

## 🎯 향후 작업

이 변경 사항은 **READY 핀 기반 실시간 오디오 스트리밍 구현**을 위한 준비 작업입니다:

### 다음 단계:
1. **RDY 핀 폴링 메커니즘 구현**
   - `spi_check_ready()` 함수를 사용하여 Slave 준비 상태 확인
   - DMA 전송 전 RDY 신호 대기

2. **실시간 오디오 스트리밍 구현**
   - SD 카드에서 WAV 파일 읽기
   - 청크 단위로 데이터 준비
   - RDY 신호 확인 후 SPI 전송
   - 6채널 동시 재생 지원

3. **버퍼링 전략 최적화**
   - 더블 버퍼링 구현
   - DMA 전송과 데이터 준비 오버랩
   - 언더런 방지 메커니즘

4. **에러 처리 강화**
   - RDY 타임아웃 처리
   - 재전송 메커니즘
   - 채널별 독립적인 에러 복구

## 📚 관련 문서

- `CLAUDE.md` - 프로젝트 전체 가이드
- `Core/Inc/spi_protocol.h` - SPI 프로토콜 정의
- `SPITEST_COMMAND_GUIDE.md` - SPITEST 명령어 상세 가이드 (업데이트 필요)
- `SPI_TEST_GUIDE.md` - SPI 테스트 절차 (업데이트 필요)

## 📊 변경 통계

- **수정된 파일**: 4개
- **추가된 코드 라인**: ~30 라인
- **삭제된 코드 라인**: ~20 라인
- **빌드 시간**: ~5초
- **바이너리 크기 변화**: 미미함 (~100 bytes 증가)

## ✨ 주요 개선 사항

1. ✅ **2채널 독립 제어**: 각 Slave의 DAC1, DAC2를 개별적으로 테스트 가능
2. ✅ **명령어 일관성**: PLAY/STOP/DATA가 동일한 파라미터 형식 사용
3. ✅ **에러 처리 강화**: 채널 범위 검증 추가
4. ✅ **디버그 편의성**: 로그 메시지에 채널 정보 명시
5. ✅ **확장성**: 향후 실시간 스트리밍 구현을 위한 기반 마련

---

**작성일**: 2025-11-14
**작성자**: Audio Mux Main Board Development Team
**프로젝트**: STM32H723 Audio Multiplexer Firmware v1.0.1
**관련 이슈**: Slave 2채널 독립 재생 지원
