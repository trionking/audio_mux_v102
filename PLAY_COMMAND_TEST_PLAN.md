# PLAY 명령 테스트 계획서
**작성일**: 2025-11-07
**목적**: Master → Slave SPI 오디오 데이터 전송 및 PLAY 명령 통합 테스트

---

## 1. 시스템 준비 상태 확인

### ✅ Master 펌웨어 준비 완료
- [x] 오디오 스트리밍 시스템 초기화 (`audio_stream_init()`)
- [x] 메인 루프에서 `audio_stream_task()` 호출 중 (user_def.c:882)
- [x] PLAY 명령 핸들러 구현 (command_handler.c:71-96)
- [x] SPI 프로토콜 v1.2 (Slave ID 제거됨)
- [x] USB CDC 명령 인터페이스 활성화
- [x] Y-MODEM 파일 업로드 기능 완료

### ⚠️ Slave 펌웨어 확인 필요
슬레이브팀이 다음 사항을 확인해야 합니다:
- [ ] SPI 프로토콜 v1.2로 업데이트 (Slave ID 필터링 제거)
- [ ] 데이터 패킷 파싱 오프셋 수정 (Byte 4부터 샘플 데이터)
- [ ] 명령 패킷 5바이트 처리
- [ ] 데이터 패킷 헤더 4바이트 처리
- [ ] DAC 출력 테스트 완료 (1kHz sine wave 확인)

**참고 문서**: `Z:\work\sign-tel\audio_mux\.doc\to-slave\SLAVE_DATA_PACKET_TEST_GUIDE_20251107.md`

---

## 2. 테스트 전 준비

### 2.1 하드웨어 연결 확인
```
Master (STM32H723)          Slave (STM32H523)
   PA5 (SPI1_SCK)  -------->  SCK
   PA6 (SPI1_MISO) <--------  MISO
   PA7 (SPI1_MOSI) -------->  MOSI

   PA4  (CS0)      -------->  NSS (Slave 0)
   PF11 (CS1)      -------->  NSS (Slave 1)
   PF12 (CS2)      -------->  NSS (Slave 2)

   PF13 (RDY0)     <--------  RDY (Slave 0)
   PF14 (RDY1)     <--------  RDY (Slave 1)
   PF15 (RDY2)     <--------  RDY (Slave 2)
```

### 2.2 오실로스코프 연결 (Slave DAC 출력)
- **CH1**: Slave DAC1 출력 (PA4)
- **CH2**: Slave DAC2 출력 (PA5)
- **Trigger**: Rising edge, 1V
- **Time/Div**: 100μs (1kHz 신호 확인용)
- **Volt/Div**: 500mV

### 2.3 시리얼 터미널 연결
- **Master UART2**: 115200 baud, 8N1 (디버그 출력)
- **Master USB CDC**: 115200 baud (명령 입력)
- **Slave UART**: 115200 baud, 8N1 (SPI 수신 로그)

---

## 3. 테스트 시퀀스

### Phase 1: 기본 SPI 통신 테스트 (SPITEST)

#### Test 1.1: 명령 패킷 테스트
```
Master (USB CDC) > SPITEST BASIC 0
```

**기대 결과**:
- Master: `OK Starting Basic Test (Slave 0)`
- Master: PLAY, STOP, VOLUME 명령 전송 성공
- Slave: UART 출력에 명령 수신 로그 표시
  ```
  [SPI] RX: 0xC0 00 01 00 00  (PLAY CH0)
  [SPI] RX: 0xC0 00 02 00 00  (STOP CH0)
  [SPI] RX: 0xC0 00 03 08 00  (VOLUME CH0 = 2048)
  ```

#### Test 1.2: 데이터 패킷 테스트
```
Master (USB CDC) > SPITEST DATA 0
```

**기대 결과**:
- Master: 3가지 크기의 데이터 패킷 전송
  - 10 samples → CH0 (DAC1)
  - 100 samples → CH1 (DAC2)
  - 2048 samples → CH0 (DAC1)
- Slave: 각 패킷 수신 로그 표시
  ```
  [DATA] Ch=0, Samples=10
  [DATA] Ch=1, Samples=100
  [DATA] Ch=0, Samples=2048
  ```
- 오실로스코프: DAC 출력에 1kHz sine wave 표시

**⚠️ 만약 실패한다면**:
- Slave 터미널에서 에러 메시지 확인
- `[ERROR] Invalid header` → 헤더 값 확인
- `[ERROR] Channel mismatch` → 채널 필드 오프셋 확인
- `[ERROR] Sample count too large` → Big-endian 변환 확인

---

### Phase 2: WAV 파일 업로드 및 재생

#### Test 2.1: 테스트 파일 업로드
PC에서 테스트용 WAV 파일을 Master SD 카드로 업로드합니다.

**파일 요구사항**:
- **포맷**: WAV (RIFF), PCM, 16-bit
- **샘플레이트**: 32000 Hz
- **채널**: Mono (1 channel)
- **길이**: 1~10초 권장

**업로드 명령**:
```bash
# TeraTerm, PuTTY 등 Y-MODEM 지원 터미널 사용
Master (USB CDC) > UPLOAD 0 test.wav
Master 응답 > OK Ready for Y-MODEM

# 터미널에서 Y-MODEM Send 실행
# - TeraTerm: File → Transfer → YMODEM → Send
# - PuTTY: 지원 안함 (ExtraPuTTY 사용 필요)
```

**기대 결과**:
```
Receiving file: test.wav (32768 bytes)
Writing to /audio/ch0/test.wav...
OK Upload complete /audio/ch0/test.wav
```

**파일 확인**:
```
Master (USB CDC) > LS 0
OK LS /audio/ch0
test.wav 32KB
END
```

#### Test 2.2: 파일 재생
```
Master (USB CDC) > PLAY 0 test.wav
```

**기대 결과**:
```
Audio: Loaded file '/audio/ch0/test.wav' on channel 0 (Slave0 DAC0)
Audio: Playing channel 0
OK Playing ch0: test.wav
```

**Master 터미널 로그 (5초마다 자동 출력)**:
```
===== Audio Stream Status =====
CH0 (Slave0 DAC0): PLAYING | File: /audio/ch0/test.wav | Vol: 2048 | Samples: 65536/102400
CH1 (Slave0 DAC1): IDLE
CH2 (Slave1 DAC0): IDLE
CH3 (Slave1 DAC1): IDLE
CH4 (Slave2 DAC0): IDLE
CH5 (Slave2 DAC1): IDLE
================================
```

**Slave 터미널 로그**:
```
[SPI] RX: 0xC0 00 01 00 00  (PLAY CH0)
[SPI] RX: 0xC0 00 03 08 00  (VOLUME CH0 = 2048)
[DATA] Ch=0, Samples=512
[DAC] Writing 512 samples to DAC1
[DATA] Ch=0, Samples=512
[DAC] Writing 512 samples to DAC1
... (계속 반복)
```

**오실로스코프 출력**:
- DAC1 (PA4): WAV 파일 파형 표시 (연속)
- DAC2 (PA5): 0V (아직 재생 안함)

#### Test 2.3: 재생 정지
```
Master (USB CDC) > STOP 0
```

**기대 결과**:
```
Audio: Stopped channel 0
OK Stopped ch0
```

**Slave 터미널**:
```
[SPI] RX: 0xC0 00 02 00 00  (STOP CH0)
[DAC] Stopped DAC1
```

---

### Phase 3: 다중 채널 동시 재생

#### Test 3.1: 3개 채널 동시 재생
```
# 파일 업로드 (각 채널별)
Master > UPLOAD 0 test0.wav
Master > UPLOAD 1 test1.wav
Master > UPLOAD 2 test2.wav

# 동시 재생
Master > PLAY 0 test0.wav
Master > PLAY 1 test1.wav
Master > PLAY 2 test2.wav
```

**기대 결과**:
- 3개 Slave 보드에서 각각 DAC1 출력 동작
- Master 상태 출력:
  ```
  CH0 (Slave0 DAC0): PLAYING
  CH1 (Slave0 DAC1): PLAYING
  CH2 (Slave1 DAC0): PLAYING
  ```

#### Test 3.2: 볼륨 조절
```
Master > VOLUME 0 1024   (25%)
Master > VOLUME 1 2048   (50%)
Master > VOLUME 2 4095   (100%)
```

**기대 결과**:
- 각 채널의 DAC 출력 진폭 변경 확인

---

## 4. 예상 문제 및 해결 방법

### 문제 1: `PLAY` 명령 후 Slave가 데이터를 받지 못함
**증상**: Master 로그에 `Audio: Failed to send PLAY command` 표시

**원인**:
- CS 핀 연결 문제
- RDY 핀 상태 확인 실패

**해결**:
1. 멀티미터로 CS 핀 전압 확인 (IDLE: HIGH, Active: LOW)
2. RDY 핀 논리 확인 (`spi_check_ready()` 함수)
3. Slave가 RDY 핀을 LOW로 설정하는지 확인

### 문제 2: 데이터 패킷은 받지만 오디오 출력 없음
**증상**: Slave 터미널에 `[DATA]` 로그 표시되지만 DAC 무응답

**원인**:
- 샘플 데이터 파싱 오프셋 오류 (Byte 5 대신 Byte 4에서 시작해야 함)
- Little-endian 변환 오류
- DAC 초기화 실패

**해결**:
1. Slave 코드에서 샘플 데이터 읽기 위치 확인:
   ```c
   uint16_t *samples = (uint16_t*)(&packet[4]);  // ← Byte 4부터!
   ```
2. DAC 출력 디버그 추가:
   ```c
   printf("[DAC] sample[0] = %u (0x%04X)\n", samples[0], samples[0]);
   ```

### 문제 3: `ERR 404 File not found`
**증상**: `PLAY` 명령 시 파일을 찾을 수 없음

**해결**:
1. 파일 경로 확인:
   ```
   Master > LS 0
   ```
2. 디렉토리 존재 확인:
   ```
   Master > LS
   ```
3. SD 카드 재마운트 또는 포맷:
   ```
   Master > FORMAT
   ```

### 문제 4: DMA 타임아웃 (`Audio: DMA timeout on channel 0`)
**증상**: Master 로그에 DMA timeout 메시지

**원인**:
- SPI DMA 전송 완료 플래그 대기 중 타임아웃
- Slave RDY 핀이 계속 HIGH (Busy 상태)

**해결**:
1. Slave가 데이터 수신 후 RDY 핀을 LOW로 되돌리는지 확인
2. Master 타임아웃 값 증가 (audio_stream.c:286):
   ```c
   status = spi_wait_dma_complete(500);  // 100ms → 500ms
   ```

---

## 5. 성공 기준

### ✅ Phase 1 성공 조건
- [ ] `SPITEST BASIC 0` 명령 3개 모두 전송 성공
- [ ] Slave 터미널에 명령 수신 로그 표시
- [ ] `SPITEST DATA 0` 데이터 패킷 3개 모두 전송 성공
- [ ] 오실로스코프에서 1kHz sine wave 확인

### ✅ Phase 2 성공 조건
- [ ] Y-MODEM 파일 업로드 성공
- [ ] `LS 0` 명령으로 파일 확인
- [ ] `PLAY 0 test.wav` 재생 시작
- [ ] Master 상태 로그에서 `PLAYING` 상태 확인
- [ ] Slave DAC 출력에서 파형 확인
- [ ] `STOP 0` 정지 확인

### ✅ Phase 3 성공 조건
- [ ] 3개 채널 동시 재생 동작
- [ ] 볼륨 조절 기능 동작
- [ ] 파일 끝까지 재생 후 자동 정지
- [ ] 메모리 누수 없음 (장시간 재생 후 확인)

---

## 6. 다음 단계

Phase 1-3이 모두 성공하면:

1. **루프 재생 테스트**:
   ```c
   // main.c의 USER CODE BEGIN 2 섹션에 추가
   if (audio_load_file(0, "/audio/ch0/test.wav", 1) == 0) {
       audio_play(0);  // loop=1로 로드했으므로 무한 반복
   }
   ```

2. **PC GUI 프로그램 통합**:
   - Python PyQt5 GUI로 파일 업로드/재생/정지 제어
   - 실시간 채널 상태 모니터링

3. **성능 최적화**:
   - SPI 클럭 속도 증가 (현재 설정 확인 필요)
   - DMA 버퍼 크기 최적화
   - 파일 읽기 버퍼링 개선

4. **에러 복구 메커니즘**:
   - SPI 통신 에러 자동 재시도
   - Slave 무응답 시 타임아웃 처리
   - SD 카드 에러 처리 강화

---

## 부록: 빠른 테스트 시퀀스

### 최소 테스트 (5분)
```bash
# 1. 기본 연결 확인
SPITEST BASIC 0

# 2. 데이터 전송 확인
SPITEST DATA 0

# 3. 파일 업로드
UPLOAD 0 test.wav
# (Y-MODEM 전송)

# 4. 재생 테스트
PLAY 0 test.wav
# (5초 후)
STOP 0
```

### 전체 테스트 (30분)
```bash
# Phase 1
SPITEST ALL 0
SPITEST ALL 1
SPITEST ALL 2

# Phase 2
UPLOAD 0 test0.wav
UPLOAD 1 test1.wav
UPLOAD 2 test2.wav

LS 0
LS 1
LS 2

# Phase 3
PLAY 0 test0.wav
PLAY 1 test1.wav
PLAY 2 test2.wav

STATUS
# (10초 후)

VOLUME 0 1024
VOLUME 1 2048
VOLUME 2 4095

STOPALL
STATUS
```

---

**작성자**: Claude Code
**참고 문서**:
- `PROTOCOL_SUMMARY.md` - SPI 프로토콜 v1.2 규격
- `AUDIO_STREAMING_IMPLEMENTATION.md` - 오디오 시스템 구조
- `SPITEST_COMMAND_GUIDE.md` - SPITEST 명령 사용법
- `PC_UART_PROTOCOL.md` - UART 명령 프로토콜
- `Z:\work\sign-tel\audio_mux\.doc\to-slave\SLAVE_DATA_PACKET_TEST_GUIDE_20251107.md` - Slave 구현 가이드
