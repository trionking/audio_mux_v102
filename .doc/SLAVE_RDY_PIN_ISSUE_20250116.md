# Slave RDY 핀 관리 요청 사항 (2025-01-16)

## 📋 문제 요약

**현상**: Main에서 Slave0 DAC2 채널로 데이터 전송 시 RDY 핀이 LOW 상태로 유지되어 데이터가 전송되지 않음

**발견일**: 2025-01-16
**영향 범위**: Slave0 DAC2 채널 (UI 채널 2)

---

## 🔍 문제 상세

### 1. 증상

**채널 1 (Slave0 DAC1)**:
- ✅ RDY 핀 정상 동작
- ✅ 데이터 전송 정상
- ✅ 오디오 출력 정상

**채널 2 (Slave0 DAC2)**:
- ❌ RDY 핀 LOW 상태 유지
- ❌ Main에서 "waiting for RDY" 메시지 반복
- ❌ 데이터 전송 안 됨 (Samples: 0/114816)
- ❌ 오디오 출력 없음

### 2. Main 디버그 로그

```
Audio: Monitor select 1 (for channel 1)
Audio: Playing channel 1 (Slave0 DAC2, total 114816 samples)
Audio: CH1 waiting for RDY (Slave0)  ← RDY 핀이 LOW
Audio: CH1 waiting for RDY (Slave0)  ← 10초마다 반복
Audio: CH1 waiting for RDY (Slave0)
...
```

**정상 케이스 (채널 1)**:
```
Audio: Playing channel 0 (Slave0 DAC1, total 114816 samples)
Audio: CH0 25% complete
Audio: CH0 50% complete
Audio: CH0 75% complete
Audio: End of file on channel 0
INFO: PLAY_COMPLETE 0
```

---

## 🏗️ 시스템 구조

### Main → Slave 채널 매핑

| Main UI | Main 내부 ID | Slave | DAC | RDY 핀 |
|---------|-------------|-------|-----|--------|
| 채널 1 | 0 | Slave 0 | DAC1 | **RDY_0** |
| 채널 2 | 1 | Slave 0 | DAC2 | **RDY_0** (공유) |
| 채널 3 | 2 | Slave 1 | DAC1 | RDY_1 |
| 채널 4 | 3 | Slave 1 | DAC2 | RDY_1 (공유) |
| 채널 5 | 4 | Slave 2 | DAC1 | RDY_2 |
| 채널 6 | 5 | Slave 2 | DAC2 | RDY_2 (공유) |

### 하드웨어 구성

```
Main STM32H723
    ↓ SPI
Slave 0 (STM32H523)
    ├─ DAC1 (채널 1) ─┐
    ├─ DAC2 (채널 2) ─┼─→ RDY_0 핀 1개 (공유)
    └─ RDY 핀        ─┘
```

---

## ⚙️ RDY 핀 동작 요구사항

### 1. **기본 원칙**

RDY 핀은 **Slave가 다음 데이터를 받을 준비가 되었음**을 Main에게 알리는 신호입니다.

**⚠️ 중요: Active Low 로직 사용**

- **LOW (0V)**: 데이터 수신 가능 (Ready) ✅
- **HIGH (3.3V)**: 데이터 처리 중, 대기 필요 (Busy) ❌

Main 펌웨어는 다음과 같이 RDY 핀을 읽습니다:
```c
// Main: spi_protocol.c
GPIO_PinState state = HAL_GPIO_ReadPin(RDY_Pin);
return (state == GPIO_PIN_RESET) ? 1 : 0;  // LOW = Ready, HIGH = Busy
```

### 2. **초기 상태 (Test 5 모드 시작)**

```c
// Slave 펌웨어 초기화
void spi_test_mode_5_init(void) {
    // RDY 핀을 LOW로 설정 (준비 완료) - Active Low!
    HAL_GPIO_WritePin(RDY_GPIO_Port, RDY_Pin, GPIO_PIN_RESET);

    printf("SPI monitoring started. RDY pin set LOW (Ready).\r\n");
}
```

**설명**:
- `GPIO_PIN_RESET` → RDY 핀 = LOW (0V) → Main은 "Ready" 인식 ✅
- `GPIO_PIN_SET` → RDY 핀 = HIGH (3.3V) → Main은 "Busy" 인식 ❌

### 3. **PLAY 명령 수신 시**

Main에서 PLAY 명령 전송:
```
[MAIN → SLAVE] C0 01 01 00 00
                 ↑  ↑  ↑
                 │  │  └─ CMD: 0x01 (PLAY)
                 │  └──── Channel: 0x01 (DAC2)
                 └─────── Header
```

**Slave 동작**:
```c
// PLAY 명령 수신
void handle_play_command(uint8_t dac_channel) {
    printf("[PLAY] DAC%d start\r\n", dac_channel + 1);

    // DAC 초기화
    start_dac_playback(dac_channel);

    // RDY 핀을 LOW로 유지 (데이터 수신 준비) - Active Low!
    HAL_GPIO_WritePin(RDY_GPIO_Port, RDY_Pin, GPIO_PIN_RESET);

    printf("[PLAY] RDY pin set LOW (Ready)\r\n");
}
```

### 4. **DATA 패킷 수신 시**

Main에서 데이터 패킷 전송 (2048 샘플):
```
[MAIN → SLAVE] C0 02 01 00 08 [2048 samples × 2 bytes]
                 ↑  ↑  ↑  ↑  ↑
                 │  │  │  │  └─ Length: 2048 samples
                 │  │  │  └──── Channel: 0x01
                 │  │  └─────── CMD: 0x02 (DATA)
                 │  └────────── Slave ID: 0x00
                 └───────────── Header
```

**Slave 동작 (중요!)**:

#### Option A: 버퍼가 충분한 경우 (권장)
```c
void handle_data_packet(uint8_t dac_channel, uint16_t *samples, uint16_t count) {
    // 데이터를 버퍼에 저장
    buffer_add_samples(dac_channel, samples, count);

    // RDY 핀을 항상 LOW로 유지 (Ready) - Active Low!
    // (버퍼가 충분하므로 계속 받을 수 있음)
    HAL_GPIO_WritePin(RDY_GPIO_Port, RDY_Pin, GPIO_PIN_RESET);
}
```

#### Option B: 버퍼가 부족한 경우
```c
void handle_data_packet(uint8_t dac_channel, uint16_t *samples, uint16_t count) {
    // 데이터를 버퍼에 저장
    buffer_add_samples(dac_channel, samples, count);

    // 버퍼 여유 공간 확인
    if (buffer_get_free_space(dac_channel) < CHUNK_SIZE) {
        // 버퍼가 거의 찼으면 RDY를 HIGH로 (Busy) - Active Low!
        HAL_GPIO_WritePin(RDY_GPIO_Port, RDY_Pin, GPIO_PIN_SET);
    } else {
        // 여유 있으면 LOW 유지 (Ready)
        HAL_GPIO_WritePin(RDY_GPIO_Port, RDY_Pin, GPIO_PIN_RESET);
    }
}

// DAC DMA 콜백에서 (데이터 소비됨)
void HAL_DAC_ConvCpltCallback(DAC_HandleTypeDef *hdac) {
    // 버퍼 공간 확보됨
    if (buffer_get_free_space(dac_channel) >= CHUNK_SIZE) {
        // RDY를 다시 LOW로 (Ready) - Active Low!
        HAL_GPIO_WritePin(RDY_GPIO_Port, RDY_Pin, GPIO_PIN_RESET);
    }
}
```

**중요한 차이점 요약**:
- Ready (데이터 받을 수 있음) → `GPIO_PIN_RESET` (LOW)
- Busy (데이터 못 받음) → `GPIO_PIN_SET` (HIGH)

### 5. **DAC1과 DAC2 공유 문제**

현재 Slave는 RDY 핀이 1개이므로 **두 DAC가 같은 RDY 핀을 공유**합니다.

#### 해결 방법 1: 동시 재생 금지 (간단)
```c
// DAC1이 재생 중이면 DAC2는 대기 (또는 반대)
if (is_dac_playing(0) && dac_channel == 1) {
    // RDY HIGH (Busy) - DAC1 재생 중이므로 DAC2는 대기
    HAL_GPIO_WritePin(RDY_GPIO_Port, RDY_Pin, GPIO_PIN_SET);
} else if (is_dac_playing(1) && dac_channel == 0) {
    // RDY HIGH (Busy) - DAC2 재생 중이므로 DAC1은 대기
    HAL_GPIO_WritePin(RDY_GPIO_Port, RDY_Pin, GPIO_PIN_SET);
} else {
    // 여유 있음 - RDY LOW (Ready)
    HAL_GPIO_WritePin(RDY_GPIO_Port, RDY_Pin, GPIO_PIN_RESET);
}
```

#### 해결 방법 2: 둘 다 허용 (권장)
```c
// 두 DAC 모두 버퍼 여유 있는지 확인
bool dac1_ready = buffer_get_free_space(0) >= CHUNK_SIZE;
bool dac2_ready = buffer_get_free_space(1) >= CHUNK_SIZE;

if (dac1_ready && dac2_ready) {
    // 둘 다 여유 있음 - RDY LOW (Ready)
    HAL_GPIO_WritePin(RDY_GPIO_Port, RDY_Pin, GPIO_PIN_RESET);
} else {
    // 하나라도 바쁨 - RDY HIGH (Busy)
    HAL_GPIO_WritePin(RDY_GPIO_Port, RDY_Pin, GPIO_PIN_SET);
}
```

---

## 🧪 테스트 방법

### 1. Slave 펌웨어 수정 후

**A. Test 5 모드 시작**:
```
> 5
SPI monitoring started. RDY pin set LOW (Ready).  ← 확인 (LOW!)
```

**B. Main에서 PLAY 명령 전송 시 Slave 출력**:
```
[PLAY] DAC2 start
[PLAY] RDY pin set LOW (Ready)  ← 추가 로그 (LOW!)
```

**C. Main에서 DATA 패킷 전송 시**:
```
[DATA] DAC2: received 2048 samples
RDY pin: LOW (Ready)  ← 계속 LOW 유지 (Ready!)
```

### 2. Main 디버그 로그 확인

**정상 동작**:
```
Audio: Playing channel 1 (Slave0 DAC2, total 114816 samples)
Audio: CH1 25% complete  ← RDY HIGH, 데이터 전송 시작
Audio: CH1 50% complete
Audio: CH1 75% complete
Audio: End of file on channel 1
INFO: PLAY_COMPLETE 1
```

**비정상 동작**:
```
Audio: Playing channel 1 (Slave0 DAC2, total 114816 samples)
Audio: CH1 waiting for RDY (Slave0)  ← RDY LOW 상태 유지
Audio: CH1 waiting for RDY (Slave0)
...
```

---

## 📝 체크리스트

Slave 펌웨어에서 확인할 사항:

- [ ] **Test 5 모드 시작 시 RDY 핀을 LOW로 설정하는가?** (Active Low!)
- [ ] **PLAY 명령 수신 후에도 RDY를 LOW로 유지하는가?** (Ready = LOW)
- [ ] **DATA 패킷 수신 시 RDY를 HIGH로 변경하는가?** (필요시, Busy = HIGH)
- [ ] **데이터 처리 완료 후 RDY를 다시 LOW로 복원하는가?** (Ready = LOW)
- [ ] DAC1과 DAC2가 같은 RDY 핀을 공유하는 것을 고려하는가?
- [ ] 디버그 로그에 RDY 핀 상태가 출력되는가?

---

## 🔧 추가 디버그 로그 제안

Slave 펌웨어에 다음 로그 추가를 권장합니다:

```c
// Test 5 모드 시작
uint8_t rdy_state = HAL_GPIO_ReadPin(RDY_GPIO_Port, RDY_Pin);
printf("SPI Test Mode 5: RDY pin = %d (%s)\r\n",
       rdy_state,
       rdy_state == GPIO_PIN_RESET ? "LOW-Ready" : "HIGH-Busy");

// PLAY 명령 처리
rdy_state = HAL_GPIO_ReadPin(RDY_GPIO_Port, RDY_Pin);
printf("[PLAY] DAC%d, RDY = %d (%s)\r\n",
       dac_channel + 1,
       rdy_state,
       rdy_state == GPIO_PIN_RESET ? "Ready" : "Busy");

// DATA 패킷 처리
rdy_state = HAL_GPIO_ReadPin(RDY_GPIO_Port, RDY_Pin);
printf("[DATA] DAC%d: %d samples, RDY = %d (%s)\r\n",
       dac_channel + 1,
       sample_count,
       rdy_state,
       rdy_state == GPIO_PIN_RESET ? "Ready" : "Busy");
```

**정상 출력 예시**:
```
SPI Test Mode 5: RDY pin = 0 (LOW-Ready)
[PLAY] DAC2, RDY = 0 (Ready)
[DATA] DAC2: 2048 samples, RDY = 0 (Ready)
```

---

## 🎯 예상 결과

### Slave 터미널 출력

```
> 5
SPI monitoring started. RDY pin set LOW (Ready).
RDY pin = 0  ← LOW (Ready)

[PLAY] DAC2, RDY = 0  ← LOW (Ready)
[DATA] DAC2: 2048 samples, RDY = 0  ← LOW (Ready)
[DATA] DAC2: 2048 samples, RDY = 0
[DATA] DAC2: 2048 samples, RDY = 0
...
[DATA] DAC2: 2048 samples, RDY = 0
[END] DAC2: playback complete
```

**중요**: RDY 핀 값이 **0 (LOW)**이어야 정상입니다! (Active Low)

### Main 터미널 출력

```
Audio: Monitor select 1 (for channel 1)
Audio: Playing channel 1 (Slave0 DAC2, total 114816 samples)
Audio: CH1 25% complete
Audio: CH1 50% complete
Audio: CH1 75% complete
Audio: End of file on channel 1
INFO: PLAY_COMPLETE 1
```

---

## 📞 문의

Main 펌웨어 수정이 필요하거나 추가 정보가 필요한 경우:
- `.doc/` 폴더에 질문 문서 작성
- Main 팀에 전달

---

## 📌 핵심 요약 (TL;DR)

### ⚠️ RDY 핀은 Active Low 로직입니다!

| 상태 | RDY 핀 값 | Main 인식 | Slave 동작 |
|------|----------|-----------|-----------|
| **Ready** (데이터 받을 수 있음) | **LOW (0V)** | ✅ Ready | `GPIO_PIN_RESET` |
| **Busy** (데이터 못 받음) | **HIGH (3.3V)** | ❌ Busy | `GPIO_PIN_SET` |

### 수정이 필요한 곳:

1. **Test 5 초기화**:
   ```c
   HAL_GPIO_WritePin(RDY_Pin, GPIO_PIN_RESET);  // LOW = Ready
   ```

2. **PLAY 명령 수신**:
   ```c
   HAL_GPIO_WritePin(RDY_Pin, GPIO_PIN_RESET);  // LOW = Ready
   ```

3. **DATA 패킷 수신**:
   ```c
   HAL_GPIO_WritePin(RDY_Pin, GPIO_PIN_RESET);  // LOW = Ready (버퍼 여유)
   // 또는
   HAL_GPIO_WritePin(RDY_Pin, GPIO_PIN_SET);    // HIGH = Busy (버퍼 부족)
   ```

### 현재 문제:

Slave가 RDY 핀을 **HIGH**로 설정하고 있어서 Main이 **Busy**로 인식
→ 데이터 전송 안 됨
→ `Audio: CH1 waiting for RDY` 반복

---

**작성일**: 2025-01-16
**프로젝트**: STM32H723 Audio Multiplexer - Main Board
**대상**: Slave 펌웨어 개발팀
**우선순위**: 🔴 HIGH (채널 2 동작 불가)
**핵심**: RDY 핀은 **LOW = Ready**, **HIGH = Busy** (Active Low!)
