# SPITEST DATA WAV 파일 전송 최종 구현 (2025-11-15)

## 📋 작업 요약

**목표**: SPITEST DATA 명령으로 실제 WAV 파일을 Slave로 전송하여 재생

**작업일**: 2025-11-14 ~ 2025-11-15

---

## 🔄 주요 변경 사항

### 1. 명령어 형식 변경

**최종 형식**:
```bash
SPITEST DATA <slave_id> <channel> <filename>
```

**예시**:
```bash
SPITEST DATA 0 0 1.wav
SPITEST DATA 0 1 test.wav
```

**파일 경로 자동 생성**:
- `slave_id * 2 + channel` 로 6채널 매핑
- `/audio/ch{N}/filename` 형식

### 2. 구현 내용

#### A. WAV 파일 전송 (`spi_send_file()`)
- **위치**: `Core/Src/spi_test_simple.c`
- **기능**: SD 카드에서 WAV 파일 읽어 SPI로 전송
- **청크 크기**: 2048 샘플
- **RDY 핀 확인**: 매 청크마다 (1초 타임아웃)

#### B. 주요 해결 과제

**문제 1: 메모리 에러 (FR_DISK_ERR)**
- **원인**: 스택에 할당된 FIL 구조체
- **해결**: static 변수로 변경
```c
static WAV_FileInfo_t wav_info;
static uint16_t sample_buffer[CHUNK_SIZE];
```

**문제 2: 16비트 → 12비트 변환**
- **원인**: signed/unsigned 미스매치, DC offset 없음
- **해결**: 올바른 변환 로직
```c
int16_t signed_sample = (int16_t)buffer[i];
buffer[i] = ((uint32_t)(signed_sample + 32768)) >> 4;
```

**문제 3: 볼륨이 작음**
- **원인**: WAV 파일 헤드룸으로 실제 범위가 작음
- **해결**: 2배 게인 적용
```c
int32_t gained = (int32_t)signed_sample * 2;
if (gained > 32767) gained = 32767;
if (gained < -32768) gained = -32768;
buffer[i] = ((uint32_t)(gained + 32768)) >> 4;
```

---

## 📝 수정된 파일

| 파일 | 수정 내용 |
|------|----------|
| `Core/Inc/user_def.h` | `spi_send_file()` 선언 |
| `Core/Src/spi_test_simple.c` | WAV 전송 함수 구현 (static 변수) |
| `Core/Src/command_handler.c` | filename 파라미터 추가, 파싱 |
| `Core/Src/wav_parser.c` | 16→12bit 변환 + 2배 게인 |
| `CLAUDE.md` | 명령어 테이블 업데이트 |

---

## 🎯 최종 동작

### 명령 실행
```bash
SPITEST DATA 0 0 1.wav
```

### 출력 예시
```
=== SPITEST DATA: Sending WAV File ===
Target: Slave0 Ch0
File: /audio/ch0/1.wav
WAV: File opened successfully
WAV file opened successfully
  Sample rate: 32000 Hz
  Bits/sample: 16
  Total samples: 114816
  Duration: 3.59 seconds

Starting transmission...
  Progress: 20480 / 114816 samples (17.8%)
  Progress: 40960 / 114816 samples (35.7%)
  ...

=== Transmission Complete ===
Total sent: 114816 samples (3.59 seconds)
Chunks sent: 56
```

---

## ✅ 빌드 정보

```
text: 149784 bytes
data: 352 bytes
bss:  212976 bytes (+8KB for static buffers)
```

---

## 🧪 테스트 결과

- ✅ WAV 파일 읽기 성공
- ✅ SPI 전송 성공 (2048 샘플 청크)
- ✅ Slave 재생 성공
- ✅ 16→12bit 변환 정상 (깨끗한 소리)
- ✅ 2배 게인으로 적절한 볼륨

---

## 🔧 핵심 변환 로직

```c
// 16비트 signed → 12비트 unsigned (2x gain)
int16_t signed_sample = (int16_t)buffer[i];
int32_t gained = (int32_t)signed_sample * 2;
if (gained > 32767) gained = 32767;
if (gained < -32768) gained = -32768;
buffer[i] = ((uint32_t)(gained + 32768)) >> 4;
```

**변환 예시**:
- 입력: -10000 (16bit signed)
- 2배 게인: -20000
- +32768: 12768
- /16: 798 (12bit unsigned)

---

## 📚 참고 문서

- `.doc/SPITEST_DATA_CHANNEL_UPDATE_20251114.md`
- `.doc/SPITEST_WAV_FILE_TRANSMISSION_20251114.md`
- `.doc/SLAVE_TEAM_NOTICE_SPITEST_UPDATE_20251114.md`

---

**작성일**: 2025-11-15
**프로젝트**: STM32H723 Audio Multiplexer v1.0.1
**상태**: ✅ 완료 및 테스트 성공
