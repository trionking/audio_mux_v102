# SPITEST DATA - WAV 파일 전송 기능 구현 (2025-11-14)

## 📋 변경 요약

**목적**: SPITEST DATA 명령을 테스트용 더미 데이터에서 **실제 WAV 파일 전체 전송**으로 변경

**변경일**: 2025-11-14

---

## 🔄 주요 변경 사항

### 1. 명령어 형식 변경

**기존 (테스트용 더미 데이터)**:
```
SPITEST DATA <slave_id> <channel>
```
- 예시: `SPITEST DATA 0 0`
- 동작: 0, 1, 2, 3, ... 49 (50개 샘플) 전송
- 용도: SPI 통신 테스트만 가능

**변경 후 (실제 WAV 파일 전송)**:
```
SPITEST DATA <slave_id> <channel> <filename>
```
- 예시: `SPITEST DATA 0 0 test.wav`
- 동작: SD 카드에서 WAV 파일을 읽어 **전체 샘플** 전송
- 용도: 실제 오디오 재생 테스트 가능

### 2. WAV 파일 경로 자동 생성

파일 경로가 자동으로 생성됩니다:

| 명령 | 실제 파일 경로 |
|------|---------------|
| `SPITEST DATA 0 0 test.wav` | `/audio/ch0/test.wav` |
| `SPITEST DATA 0 1 test.wav` | `/audio/ch1/test.wav` |
| `SPITEST DATA 1 0 test.wav` | `/audio/ch2/test.wav` |
| `SPITEST DATA 1 1 test.wav` | `/audio/ch3/test.wav` |
| `SPITEST DATA 2 0 test.wav` | `/audio/ch4/test.wav` |
| `SPITEST DATA 2 1 test.wav` | `/audio/ch5/test.wav` |

**매핑 공식**: `/audio/ch{slave_id * 2 + channel}/{filename}`

---

## 🎯 주요 기능

### 1. WAV 파일 검증

전송 전 WAV 파일 유효성 검사:
- **샘플레이트**: 32kHz 확인
- **채널**: Mono 확인
- **비트 수**: 12-bit 또는 16-bit 확인
- **포맷**: PCM 포맷 확인

### 2. 청크 단위 전송

- **청크 크기**: 2048 샘플
- **RDY 핀 확인**: 각 청크 전송 전 Slave 준비 상태 확인
- **타임아웃**: 1초 (RDY 대기)
- **진행 상황 표시**: 10 청크마다 진행률 출력

### 3. 전송 통계

전송 완료 후 다음 정보 표시:
- 총 전송 샘플 수
- 전송 시간 (초)
- 청크 개수
- 진행률 (%)

---

## 💻 구현 세부 사항

### 1. 새로운 함수: `spi_send_file()`

**위치**: `Core/Src/spi_test_simple.c`

**함수 시그니처**:
```c
void spi_send_file(uint8_t slave_id, uint8_t channel, const char *filename);
```

**동작 플로우**:
```
1. 파라미터 검증 (slave_id, channel)
2. WAV 파일 열기 (wav_open)
3. WAV 파일 검증 (wav_is_valid)
4. 파일 정보 출력 (샘플 수, 재생 시간 등)
5. 반복 (파일 끝까지):
   a. 2048 샘플 읽기 (wav_read_samples)
   b. RDY 핀 확인 (spi_check_ready)
   c. SPI로 전송 (spi_send_data_dma)
   d. 진행 상황 표시
   e. 10ms 대기
6. WAV 파일 닫기 (wav_close)
7. 전송 결과 표시
```

### 2. 명령어 파서 수정

**위치**: `Core/Src/command_handler.c`

**변경 사항**:
- DATA 명령을 PLAY/STOP과 분리
- argc 검증: 3개 → 4개로 변경
- 파일 경로 자동 생성
- Usage 메시지 업데이트

**코드 예시**:
```c
if (strcmp(test_type, "DATA") == 0) {
    if (cmd->argc < 4) {
        uart_send_error(401, "Invalid arguments: requires slave_id, channel, and filename");
        return;
    }

    int slave_id = atoi(cmd->argv[1]);
    int channel = atoi(cmd->argv[2]);
    char *filename = cmd->argv[3];

    // 파일 경로 생성
    char file_path[128];
    snprintf(file_path, sizeof(file_path), "/audio/ch%d/%s",
             slave_id * 2 + channel, filename);

    spi_send_file(slave_id, channel, file_path);
}
```

### 3. 헤더 파일 수정

**위치**: `Core/Inc/user_def.h`

**변경 사항**:
```c
// 기존
void spi_test_data_simple(uint8_t slave_id, uint8_t channel);

// 변경 후
void spi_send_file(uint8_t slave_id, uint8_t channel, const char *filename);
```

---

## 📊 출력 예시

### 성공적인 전송

```
> SPITEST DATA 0 0 test.wav
OK Starting WAV file transmission

=== SPITEST DATA: Sending WAV File ===
Target: Slave0 Ch0
File: /audio/ch0/test.wav

WAV: Opened /audio/ch0/test.wav
  Sample rate: 32000 Hz
  Bits/sample: 16
  Channels: 1
  Total samples: 96000

WAV file opened successfully
  Sample rate: 32000 Hz
  Bits/sample: 16
  Total samples: 96000
  Duration: 3.00 seconds

Starting transmission...
  Progress: 20480 / 96000 samples (21.3%)
  Progress: 40960 / 96000 samples (42.7%)
  Progress: 61440 / 96000 samples (64.0%)
  Progress: 81920 / 96000 samples (85.3%)

=== Transmission Complete ===
Total sent: 96000 samples (3.00 seconds)
Chunks sent: 47

OK Transmission complete
```

### 에러 발생 시

**파일 없음**:
```
> SPITEST DATA 0 0 missing.wav
OK Starting WAV file transmission

=== SPITEST DATA: Sending WAV File ===
Target: Slave0 Ch0
File: /audio/ch0/missing.wav
Error: Failed to open WAV file (error 4)

OK Transmission complete
```

**잘못된 포맷**:
```
Error: Invalid WAV format (must be 32kHz, Mono, 12/16-bit)
```

**RDY 타임아웃**:
```
  Progress: 20480 / 96000 samples (21.3%)
Error: RDY timeout (Slave 0 not ready)

=== Transmission Incomplete ===
Sent: 20480 / 96000 samples
```

---

## 🔧 수정된 파일 목록

| 파일 | 수정 내용 |
|------|----------|
| `Core/Inc/user_def.h` | `spi_send_file()` 함수 선언 추가 |
| `Core/Src/spi_test_simple.c` | `spi_send_file()` 함수 구현 |
| `Core/Src/command_handler.c` | DATA 명령 파싱 로직 수정 |
| `CLAUDE.md` | SPITEST 명령 테이블 업데이트 |

---

## ✅ 빌드 결과

```bash
Finished building target: audio_mux_v101.elf
   text    data     bss     dec     hex filename
 149912     352  204708  354972   56a9c audio_mux_v101.elf
```

**상태**: ✅ 빌드 성공 (경고만 있음, 에러 없음)

**메모리 변화**:
- text: 147880 → 149912 bytes (약 +2KB)
- data: 352 bytes (변화 없음)
- bss: 204708 bytes (변화 없음)

---

## 🧪 테스트 방법

### 1. SD 카드 준비

```
/audio/
  ch0/
    test.wav      (32kHz, Mono, 16-bit)
    sample.wav
  ch1/
    test.wav
```

### 2. Slave 보드 준비

1. Slave 보드를 시리얼 터미널에 연결 (115200 baud)
2. **시리얼 메뉴에서 '5' 입력** (SPI Communication Test)
3. "SPI monitoring started. RDY pin set HIGH." 확인

### 3. Main 보드 명령 실행

```bash
# 채널 0에 test.wav 전송
SPITEST DATA 0 0 test.wav

# 채널 1에 test.wav 전송
SPITEST DATA 0 1 test.wav

# Slave 1, 채널 0에 sample.wav 전송
SPITEST DATA 1 0 sample.wav
```

### 4. 예상 결과

**Main 터미널**:
- WAV 파일 정보 출력
- 진행 상황 표시 (10 청크마다)
- 전송 완료 통계

**Slave 터미널**:
- 데이터 패킷 수신 로그
- 채널 번호 확인
- 샘플 수 확인
- 실제 오디오 데이터 (16진수)

---

## 🎯 RDY 핀 동작

### RDY 핀 확인 로직

```c
// RDY 핀 확인 (Slave 준비 대기)
uint32_t timeout = 1000;  // 1초 타임아웃
while (!spi_check_ready(slave_id) && timeout > 0) {
    HAL_Delay(1);
    timeout--;
}

if (timeout == 0) {
    printf("Error: RDY timeout (Slave %d not ready)\r\n", slave_id);
    break;
}
```

### RDY 핀 상태

| RDY 상태 | 의미 | Main 동작 |
|---------|------|-----------|
| **HIGH** | Slave 준비됨 | 데이터 전송 시작 |
| **LOW** | Slave 처리 중 | 대기 (최대 1초) |
| **LOW (1초 이상)** | 에러 또는 응답 없음 | 전송 중단, 에러 표시 |

---

## 🔜 향후 계획

이 기능은 **READY 핀 기반 실시간 스트리밍**의 기반이 됩니다.

### 단계별 진화

**1단계 (현재)**: 테스트용 파일 전송
- ✅ 단일 파일 전체 전송
- ✅ RDY 핀 확인
- ✅ 진행 상황 표시

**2단계 (계획)**: 6채널 동시 재생
- PLAY 명령과 통합
- 6개 채널에 각각 다른 파일 재생
- 동기화된 재생 시작

**3단계 (계획)**: 실시간 스트리밍 최적화
- 더블 버퍼링
- DMA 오버랩
- 언더런 방지
- 재생 위치 피드백

---

## 📚 관련 문서

- `CLAUDE.md` - 프로젝트 전체 가이드
- `Core/Inc/wav_parser.h` - WAV 파일 파서 API
- `Core/Inc/spi_protocol.h` - SPI 프로토콜 정의
- `SPITEST_COMMAND_GUIDE.md` - SPITEST 명령어 가이드 (업데이트 필요)

---

## ⚠️ 주의사항

### 1. 파일 경로 매핑

slave_id와 channel이 6개 오디오 채널에 매핑되는 방식 확인:

| Main Ch | Slave ID | Slave Ch | SD 경로 |
|---------|----------|----------|---------|
| CH0 | 0 | 0 | `/audio/ch0/` |
| CH1 | 0 | 1 | `/audio/ch1/` |
| CH2 | 1 | 0 | `/audio/ch2/` |
| CH3 | 1 | 1 | `/audio/ch3/` |
| CH4 | 2 | 0 | `/audio/ch4/` |
| CH5 | 2 | 1 | `/audio/ch5/` |

### 2. WAV 파일 요구사항

- **샘플레이트**: 반드시 32kHz
- **채널**: 반드시 Mono (1채널)
- **비트 수**: 12-bit 또는 16-bit PCM
- **포맷**: 표준 RIFF WAV

### 3. RDY 핀 타임아웃

Slave가 1초 이상 응답하지 않으면 전송 중단됩니다.
- Slave 보드가 Test 5 모드인지 확인
- RDY 핀 하드웨어 연결 확인
- Slave 프로그램 정상 동작 확인

### 4. 메모리 사용

`sample_buffer[2048]` (4096 bytes)가 스택에 할당되므로:
- 스택 오버플로우 주의
- 필요시 static 또는 동적 할당으로 변경 가능

---

## 📊 성능 예측

### 전송 시간 계산

**32kHz, 3초 WAV 파일**:
- 총 샘플: 96,000개
- 청크 수: 96000 / 2048 = 47개
- 청크당 시간: 약 70ms (전송 + RDY 대기 + 처리)
- 총 예상 시간: 47 × 70ms ≈ 3.3초

**실제 전송 시간은 다음에 따라 변동**:
- SPI 클럭 속도
- Slave 처리 속도
- SD 카드 읽기 속도
- RDY 핀 응답 시간

---

## ✨ 주요 개선 사항

1. ✅ **실제 파일 전송**: 테스트용 더미 데이터 → 실제 WAV 파일
2. ✅ **RDY 핀 활용**: Slave 준비 상태 확인으로 안정성 향상
3. ✅ **진행 상황 표시**: 사용자가 전송 진행 상황 확인 가능
4. ✅ **에러 처리**: 파일 없음, 포맷 오류, 타임아웃 등 상세 에러 표시
5. ✅ **청크 단위 전송**: 대용량 파일도 메모리 부담 없이 전송
6. ✅ **WAV 검증**: 32kHz Mono 검증으로 호환성 보장
7. ✅ **자동 경로 생성**: 사용자는 파일명만 입력

---

**작성일**: 2025-11-14
**작성자**: Main Board Development Team
**프로젝트**: STM32H723 Audio Multiplexer Firmware v1.0.1
**빌드**: audio_mux_v101.elf (149912 bytes text)
