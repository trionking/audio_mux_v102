# Master 펌웨어 테스트 준비 완료

**날짜**: 2025-11-07
**상태**: ✅ **테스트 준비 완료**

---

## ✅ 완료된 작업

### 1. SPI 프로토콜 v1.2 업데이트 완료
- **명령 패킷**: 6바이트 → 5바이트 (Slave ID 제거)
  ```c
  // spi_protocol.c:107-112
  packet.header = 0xC0;
  packet.channel = channel;
  packet.cmd = cmd;
  packet.param_h = (param >> 8) & 0xFF;
  packet.param_l = param & 0xFF;
  ```

- **데이터 패킷 헤더**: 5바이트 → 4바이트 (Slave ID 제거)
  ```c
  // spi_protocol.c:158-163
  header->header = 0xDA;
  header->channel = channel;
  header->length_h = (num_samples >> 8) & 0xFF;
  header->length_l = num_samples & 0xFF;
  // 이후 바로 샘플 데이터
  ```

### 2. 오디오 스트리밍 시스템 구현 완료
- `audio_stream_init()`: 6채널 초기화 (user_def.c:840)
- `audio_stream_task()`: 메인 루프에서 실행 중 (user_def.c:882)
- `audio_load_file()`: WAV 파일 로드 (SD 카드)
- `audio_play()`: SPI를 통해 Slave에 PLAY 명령 전송
- `audio_stop()`: 재생 정지
- `audio_set_volume()`: 볼륨 조절 (0~4095)

### 3. UART/USB CDC 명령 시스템 완료
- ✅ `HELLO`: 연결 테스트
- ✅ `STATUS`: 전체 채널 상태 조회
- ✅ `PLAY <ch> <file>`: 파일 재생
- ✅ `STOP <ch>`: 재생 정지
- ✅ `STOPALL`: 모든 채널 정지
- ✅ `VOLUME <ch> <vol>`: 볼륨 설정
- ✅ `LS [ch]`: 파일 목록 조회
- ✅ `DELETE <ch> <file>`: 파일 삭제
- ✅ `UPLOAD <ch> <file>`: Y-MODEM 파일 업로드
- ✅ `SPITEST <type> [id]`: SPI 테스트
- ✅ `RESET`: 시스템 리셋

### 4. Y-MODEM 파일 전송 완료
- USB CDC를 통한 파일 업로드 동작 확인
- Null 패킷 제거 이슈 해결 완료

### 5. 문서화 완료
| 문서 | 위치 | 설명 |
|------|------|------|
| PLAY_COMMAND_TEST_PLAN.md | 프로젝트 루트 | **⭐ 메인 테스트 계획서** |
| PROTOCOL_SUMMARY.md | .doc/ | SPI 프로토콜 v1.2 규격 |
| AUDIO_STREAMING_IMPLEMENTATION.md | .doc/ | 오디오 시스템 구조 |
| INTEGRATION_TEST_CHECKLIST.md | .doc/ | 통합 테스트 체크리스트 |
| SLAVE_DATA_PACKET_TEST_GUIDE_20251107.md | Z:\work\sign-tel\audio_mux\\.doc\to-slave\ | **⭐ Slave팀 전달 문서** |

---

## 🎯 다음 단계: 통합 테스트 실행

### Slave 팀 협조 사항 확인
Slave 펌웨어가 다음 사항을 준비했는지 확인하세요:

1. **SPI 프로토콜 v1.2 적용**
   - ❌ `if (packet[1] != MY_SLAVE_ID) return;` 코드 제거
   - ✅ 명령 패킷 5바이트 파싱 (`0xC0 | Channel | CMD | Param_H | Param_L`)
   - ✅ 데이터 패킷 헤더 4바이트 파싱 (`0xDA | Channel | Length_H | Length_L`)
   - ✅ 샘플 데이터 시작 위치: **Byte 4** (이전 Byte 5에서 변경됨)

2. **DAC 출력 테스트 완료**
   - 오실로스코프로 DAC1/DAC2 출력 확인 완료
   - 1kHz sine wave 테스트 완료

3. **RDY 핀 동작 확인**
   - 초기 상태: LOW (Ready)
   - 데이터 처리 중: HIGH (Busy)
   - 처리 완료 후: LOW (Ready)

**참고 문서**: `Z:\work\sign-tel\audio_mux\.doc\to-slave\SLAVE_DATA_PACKET_TEST_GUIDE_20251107.md`

---

### 테스트 시퀀스

#### Phase 1: 기본 SPI 통신 테스트 (5분)
```bash
# Master USB CDC 터미널에서 실행

# 1. 명령 패킷 테스트
SPITEST BASIC 0

# 2. 데이터 패킷 테스트
SPITEST DATA 0
```

**기대 결과**:
- Master: 명령 및 데이터 패킷 전송 성공 로그
- Slave: UART 터미널에 수신 패킷 로그 표시
- 오실로스코프: DAC 출력에 1kHz sine wave 확인

**⚠️ 실패 시**:
- Slave 터미널 에러 로그 확인
- 패킷 오프셋 문제 (`[ERROR] Invalid header`) → Slave ID 필터링 제거 확인
- 샘플 데이터 위치 문제 → Byte 4부터 시작하는지 확인

---

#### Phase 2: WAV 파일 재생 테스트 (10분)

**2.1 테스트 파일 준비**
- 포맷: WAV (RIFF), PCM, 16-bit, 32000 Hz, Mono
- 길이: 1~10초
- 예: `test.wav` (약 32KB)

**2.2 파일 업로드**
```bash
# Master USB CDC 터미널
UPLOAD 0 test.wav
# (Y-MODEM 전송 시작)
```

TeraTerm 사용법:
1. 위 명령 입력
2. `OK Ready for Y-MODEM` 응답 확인
3. File → Transfer → YMODEM → Send
4. `test.wav` 파일 선택
5. 전송 완료 대기

**2.3 파일 확인**
```bash
LS 0
# 출력:
# OK LS /audio/ch0
# test.wav 32KB
# END
```

**2.4 재생 시작**
```bash
PLAY 0 test.wav
```

**기대 결과**:
```
Audio: Loaded file '/audio/ch0/test.wav' on channel 0 (Slave0 DAC0)
Audio: Playing channel 0
OK Playing ch0: test.wav

===== Audio Stream Status ===== (5초마다 자동 출력)
CH0 (Slave0 DAC0): PLAYING | File: /audio/ch0/test.wav | Vol: 2048 | Samples: 16384/102400
CH1 (Slave0 DAC1): IDLE
CH2 (Slave1 DAC0): IDLE
CH3 (Slave1 DAC1): IDLE
CH4 (Slave2 DAC0): IDLE
CH5 (Slave2 DAC1): IDLE
================================
```

**Slave 터미널 출력**:
```
[SPI] RX: 0xC0 00 01 00 00  (PLAY CH0)
[SPI] RX: 0xC0 00 03 08 00  (VOLUME CH0 = 2048)
[DATA] Ch=0, Samples=512
[DAC] Writing 512 samples to DAC1
[DATA] Ch=0, Samples=512
... (계속)
```

**오실로스코프**: DAC1 (PA4)에서 WAV 파형 확인

**2.5 재생 정지**
```bash
STOP 0
```

---

#### Phase 3: 다중 채널 테스트 (선택사항)
```bash
# 여러 파일 업로드
UPLOAD 0 test0.wav
UPLOAD 1 test1.wav
UPLOAD 2 test2.wav

# 동시 재생
PLAY 0 test0.wav
PLAY 1 test1.wav
PLAY 2 test2.wav

# 상태 확인
STATUS

# 전체 정지
STOPALL
```

---

## 📋 테스트 체크리스트

### Slave 준비 확인
- [ ] Slave 펌웨어 v1.2 업데이트 완료
- [ ] Slave ID 필터링 코드 제거
- [ ] 패킷 오프셋 수정 (Byte 4부터 샘플 데이터)
- [ ] DAC 출력 테스트 완료
- [ ] RDY 핀 동작 확인

### 하드웨어 연결 확인
- [ ] SPI 핀 연결 (SCK, MISO, MOSI)
- [ ] CS 핀 연결 (PA4, PF11, PF12)
- [ ] RDY 핀 연결 (PF13, PF14, PF15)
- [ ] 오실로스코프 연결 (DAC 출력)
- [ ] UART 터미널 연결 (Master + Slave)

### Phase 1: 기본 테스트
- [ ] `SPITEST BASIC 0` 성공
- [ ] `SPITEST DATA 0` 성공
- [ ] Slave 터미널에 패킷 수신 로그 표시
- [ ] 오실로스코프에서 1kHz 확인

### Phase 2: 파일 재생
- [ ] Y-MODEM 파일 업로드 성공
- [ ] `LS 0` 명령으로 파일 확인
- [ ] `PLAY 0 test.wav` 재생 시작
- [ ] Master 상태 로그에서 `PLAYING` 확인
- [ ] Slave DAC 출력 확인
- [ ] `STOP 0` 정지 확인

### Phase 3: 다중 채널 (선택)
- [ ] 3개 채널 동시 재생
- [ ] 볼륨 조절 (`VOLUME`) 동작
- [ ] 파일 끝까지 재생 후 자동 정지

---

## 🛠️ 문제 해결 가이드

### 문제: Slave가 패킷을 받지 못함
**증상**: Slave 터미널에 아무 로그 없음

**확인 사항**:
1. CS 핀 연결 확인 (멀티미터로 전압 측정)
2. SPI 클럭 확인 (오실로스코프)
3. Slave SPI 인터럽트 활성화 확인

### 문제: `[ERROR] Invalid header: 0xXX`
**증상**: Slave가 헤더를 인식 못함

**원인**: Slave ID 필터링 코드가 아직 남아있음

**해결**: Slave 코드에서 다음 제거:
```c
// ❌ 제거할 코드
if (packet[1] != MY_SLAVE_ID) {
    return;  // 다른 Slave용 패킷 무시
}
```

### 문제: 데이터 패킷은 받지만 오디오 출력 없음
**증상**: `[DATA]` 로그는 보이지만 DAC 무응답

**확인 사항**:
1. 샘플 데이터 읽기 위치:
   ```c
   // ✅ 올바른 코드
   uint16_t *samples = (uint16_t*)(&packet[4]);  // Byte 4부터!

   // ❌ 잘못된 코드 (v1.0)
   uint16_t *samples = (uint16_t*)(&packet[5]);  // Byte 5 (Slave ID 제거됨!)
   ```

2. DAC 디버그 출력 추가:
   ```c
   printf("[DAC] sample[0] = %u (0x%04X)\n", samples[0], samples[0]);
   HAL_DAC_SetValue(hdac, DAC_CHANNEL_1, DAC_ALIGN_12B_R, samples[0] >> 4);
   ```

### 문제: `Audio: DMA timeout on channel 0`
**증상**: Master가 DMA 전송 완료를 못 기다림

**원인**: Slave RDY 핀이 계속 HIGH (Busy)

**확인 사항**:
1. Slave가 데이터 처리 후 RDY 핀을 LOW로 되돌리는지 확인
2. Master 타임아웃 값 증가 (임시):
   ```c
   // audio_stream.c:286
   status = spi_wait_dma_complete(500);  // 100ms → 500ms
   ```

---

## 📞 연락처

### Slave 팀 전달 문서 위치
`Z:\work\sign-tel\audio_mux\.doc\to-slave\SLAVE_DATA_PACKET_TEST_GUIDE_20251107.md`

### Master 관련 문서
- `PLAY_COMMAND_TEST_PLAN.md` - 상세 테스트 계획
- `.doc\PROTOCOL_SUMMARY.md` - SPI 프로토콜 규격
- `.doc\SPITEST_COMMAND_GUIDE.md` - SPITEST 명령 사용법

---

**작성**: Claude Code
**버전**: Master v1.01 (SPI Protocol v1.2)
