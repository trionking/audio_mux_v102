# Slave RDY 핀 - 첫 번째 청크 이후 문제 (2025-01-16)

## 📋 추가 문제 발견

**현상**: 첫 번째 DATA 패킷 (2048 샘플)은 전송되지만, 그 이후 RDY 핀이 HIGH로 올라가서 나머지 데이터가 전송되지 않음

**발견 시각**: 2025-01-16 (Slave RDY 수정 후)

---

## 🔍 Main 디버그 로그

```
Audio: Loaded file '/audio/ch1/2.wav' on channel 1 (Slave0 DAC1)
Audio: Monitor select 1 (for channel 1)
[DEBUG] Sending to Slave0: C0 01 01 00 00 (5 bytes)  ← PLAY 명령
SPI: Sent cmd=0x01

CH1 (Slave0 DAC1): PLAYING | Samples: 2048/114816  ← 첫 청크만 전송됨!

Audio: CH1 waiting for RDY (Slave0)  ← RDY가 HIGH로 올라감!
Audio: CH1 waiting for RDY (Slave0)  ← 계속 대기...
```

**분석**:
- ✅ PLAY 명령 성공
- ✅ 첫 번째 DATA 패킷 (2048 샘플) 전송 성공
- ❌ 두 번째 DATA 패킷 전송 안 됨 (RDY = HIGH)
- ❌ 나머지 112768 샘플 전송 안 됨

---

## 🎯 예상 원인

### 1. DATA 패킷 처리 후 RDY를 HIGH로 올림

```c
// 잘못된 구현 예시
void handle_data_packet(uint8_t dac_channel, uint16_t *samples, uint16_t count) {
    buffer_add_samples(dac_channel, samples, count);

    // ❌ 잘못: 버퍼에 넣은 후 RDY를 HIGH로 올림
    HAL_GPIO_WritePin(RDY_Pin, GPIO_PIN_SET);  // Busy
}
```

### 2. 버퍼가 가득 차서 RDY를 HIGH로 올렸지만, LOW로 복원 안 함

```c
// 문제 있는 구현 예시
void handle_data_packet(...) {
    buffer_add_samples(...);

    if (buffer_full()) {
        HAL_GPIO_WritePin(RDY_Pin, GPIO_PIN_SET);  // Busy
        // ❌ 문제: DAC가 데이터를 소비해도 RDY를 다시 LOW로 안 내림
    }
}
```

---

## ✅ 올바른 구현

### Option 1: 항상 RDY = LOW (권장, 버퍼 충분한 경우)

```c
void handle_data_packet(uint8_t dac_channel, uint16_t *samples, uint16_t count) {
    // 데이터를 버퍼에 저장
    buffer_add_samples(dac_channel, samples, count);

    // ✅ RDY를 항상 LOW로 유지 (Ready)
    HAL_GPIO_WritePin(RDY_Pin, GPIO_PIN_RESET);  // Ready

    // 디버그 로그
    printf("[DATA] DAC%d: %d samples, RDY = 0 (Ready)\r\n",
           dac_channel + 1, count);
}
```

**전제 조건**:
- 버퍼 크기가 충분히 커야 함 (예: 8192 샘플 이상)
- DAC DMA가 계속 데이터를 소비함

### Option 2: 버퍼 상태에 따라 RDY 관리

```c
void handle_data_packet(uint8_t dac_channel, uint16_t *samples, uint16_t count) {
    // 데이터를 버퍼에 저장
    buffer_add_samples(dac_channel, samples, count);

    // 버퍼 여유 공간 확인
    uint16_t free_space = buffer_get_free_space(dac_channel);

    if (free_space >= 2048) {  // 다음 청크를 받을 수 있음
        // ✅ RDY = LOW (Ready)
        HAL_GPIO_WritePin(RDY_Pin, GPIO_PIN_RESET);
        printf("[DATA] DAC%d: %d samples, RDY = 0 (Ready, free=%d)\r\n",
               dac_channel + 1, count, free_space);
    } else {
        // ⚠️ RDY = HIGH (Busy) - 버퍼 부족
        HAL_GPIO_WritePin(RDY_Pin, GPIO_PIN_SET);
        printf("[DATA] DAC%d: %d samples, RDY = 1 (Busy, free=%d)\r\n",
               dac_channel + 1, count, free_space);
    }
}

// ✅ 중요: DAC DMA 콜백에서 RDY 복원!
void HAL_DAC_ConvCpltCallback(DAC_HandleTypeDef *hdac) {
    // DAC가 데이터를 소비함 → 버퍼 공간 확보

    uint8_t dac_channel = get_dac_channel(hdac);
    uint16_t free_space = buffer_get_free_space(dac_channel);

    if (free_space >= 2048) {
        // ✅ RDY를 다시 LOW로 (Ready)
        HAL_GPIO_WritePin(RDY_Pin, GPIO_PIN_RESET);
        printf("[DMA] DAC%d: buffer freed, RDY = 0 (Ready)\r\n",
               dac_channel + 1);
    }
}
```

---

## 🧪 테스트용 디버그 로그

Slave 펌웨어에 다음 로그를 추가해주세요:

```c
// DATA 패킷 수신 시
void handle_data_packet(uint8_t dac_channel, uint16_t *samples, uint16_t count) {
    uint8_t rdy_before = HAL_GPIO_ReadPin(RDY_Pin);

    buffer_add_samples(dac_channel, samples, count);

    // RDY 상태 관리 (Option 1 또는 Option 2)
    // ...

    uint8_t rdy_after = HAL_GPIO_ReadPin(RDY_Pin);

    printf("[DATA] DAC%d: %d samples\r\n", dac_channel + 1, count);
    printf("       RDY: %d → %d (%s)\r\n",
           rdy_before, rdy_after,
           rdy_after == 0 ? "Ready" : "Busy");
    printf("       Buffer free: %d samples\r\n",
           buffer_get_free_space(dac_channel));
}
```

**예상 출력 (정상)**:
```
[DATA] DAC2: 2048 samples
       RDY: 0 → 0 (Ready)
       Buffer free: 6144 samples

[DATA] DAC2: 2048 samples
       RDY: 0 → 0 (Ready)
       Buffer free: 4096 samples

[DATA] DAC2: 2048 samples
       RDY: 0 → 0 (Ready)
       Buffer free: 2048 samples
...
```

**예상 출력 (비정상 - 현재 문제)**:
```
[DATA] DAC2: 2048 samples
       RDY: 0 → 1 (Busy)  ← 문제!
       Buffer free: ??? samples

(이후 데이터 안 옴)
```

---

## 🔍 확인 요청 사항

### 1. Slave 터미널 로그

Main에서 채널 2를 재생했을 때 Slave 터미널에 어떤 메시지가 나오나요?

**예상**:
```
[PLAY] DAC2 start, RDY = 0 (Ready)
[DATA] DAC2: 2048 samples, RDY = ? (?)  ← 여기가 중요!
       Buffer free: ??? samples
```

### 2. 버퍼 크기

DAC 버퍼 크기가 얼마나 되나요?
- 2048 샘플보다 작으면 → 첫 청크만 받고 가득 참
- 충분히 크면 (8192+) → 계속 받을 수 있음

### 3. RDY 관리 코드

DATA 패킷 처리 코드에서 RDY 핀을 어떻게 관리하나요?
```c
void handle_data_packet(...) {
    buffer_add_samples(...);

    // ← 이 부분 코드를 보여주세요
}
```

---

## 📌 핵심 요약

### 현재 문제:

**첫 번째 DATA 패킷 수신 후 RDY가 HIGH로 올라가서 나머지 데이터를 못 받음**

### 해결 방법:

**Option A (간단)**:
- DATA 패킷 받은 후 **항상 RDY = LOW** 유지

**Option B (정교)**:
- 버퍼 여유 있으면 RDY = LOW
- 버퍼 부족하면 RDY = HIGH
- **DAC DMA 콜백에서 RDY를 다시 LOW로 복원** ← 중요!

### 디버그 로그:

```c
printf("[DATA] DAC%d: %d samples, RDY: %d → %d, Free: %d\r\n",
       dac_ch, count, rdy_before, rdy_after, free_space);
```

---

**작성일**: 2025-01-16
**프로젝트**: STM32H723 Audio Multiplexer
**대상**: Slave 펌웨어 개발팀
**우선순위**: 🔴 CRITICAL (데이터 전송 중단)
**핵심**: 첫 번째 DATA 패킷 이후 RDY를 HIGH로 올리지 마세요!
