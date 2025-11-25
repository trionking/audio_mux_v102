# [Slave 팀 공지] SPITEST 명령어 업데이트 (2025-11-14)

## 📢 변경 요약

Main 보드의 `SPITEST DATA` 명령어가 **2채널 독립 제어**를 지원하도록 업데이트되었습니다.

---

## 🔄 변경된 명령어

### SPITEST DATA

**기존 형식**:
```
SPITEST DATA <slave_id>
```
- 예시: `SPITEST DATA 0`
- 항상 채널 0(DAC1)으로만 데이터 전송

**새로운 형식**:
```
SPITEST DATA <slave_id> <channel>
```
- 예시:
  - `SPITEST DATA 0 0` → Slave 0의 채널 0(DAC1)으로 전송
  - `SPITEST DATA 0 1` → Slave 0의 채널 1(DAC2)으로 전송

### 추가된 명령어 (이미 구현되어 있었음)

```
SPITEST PLAY <slave_id> <channel>
SPITEST STOP <slave_id> <channel>
```

**예시**:
- `SPITEST PLAY 0 0` → Slave 0, 채널 0 재생 시작
- `SPITEST PLAY 0 1` → Slave 0, 채널 1 재생 시작
- `SPITEST STOP 0 1` → Slave 0, 채널 1 정지

---

## 🎯 파라미터 설명

| 파라미터 | 범위 | 설명 |
|---------|------|------|
| `slave_id` | 0~2 | Slave 보드 번호 |
| `channel` | 0~1 | DAC 채널 번호 (0=DAC1, 1=DAC2) |

---

## 📡 SPI 프로토콜 변경사항

### ⚠️ 중요: SPI 프로토콜 자체는 변경 없음!

기존 SPI 프로토콜에 이미 채널 정보가 포함되어 있었습니다:

**명령 패킷 구조** (5 bytes):
```
Byte 0: Header (0xC0)
Byte 1: Channel (0=DAC1, 1=DAC2)  ← 이미 존재했음!
Byte 2: Command
Byte 3: Param High
Byte 4: Param Low
```

**데이터 패킷 구조**:
```
Byte 0: Header (0xDA)
Byte 1: Channel (0=DAC1, 1=DAC2)  ← 이미 존재했음!
Byte 2: Length High
Byte 3: Length Low
Byte 4~: Audio samples
```

**→ Slave 보드 코드 수정 불필요!**

이번 업데이트는 Main 보드에서 테스트 명령어로 **양쪽 채널을 선택할 수 있게** 한 것입니다.

---

## 🧪 테스트 시나리오

### 시나리오 1: 채널 0 테스트

**Main 보드 명령**:
```
SPITEST DATA 0 0
```

**Slave 터미널 예상 출력**:
```
[DATA] Ch=0, Samples=50
  -> For ME! (100 bytes audio data)
  Data: 00 00 01 00 02 00 03 00 ...
```

### 시나리오 2: 채널 1 테스트

**Main 보드 명령**:
```
SPITEST DATA 0 1
```

**Slave 터미널 예상 출력**:
```
[DATA] Ch=1, Samples=50
  -> For ME! (100 bytes audio data)
  Data: 00 00 01 00 02 00 03 00 ...
```

### 시나리오 3: PLAY/STOP 테스트

**Main 보드 명령**:
```
SPITEST PLAY 0 0
SPITEST PLAY 0 1
SPITEST STOP 0 1
SPITEST STOP 0 0
```

**Slave 터미널 예상 출력**:
```
[CMD] Ch=0, Cmd=PLAY
  -> For ME! PLAY command

[CMD] Ch=1, Cmd=PLAY
  -> For ME! PLAY command

[CMD] Ch=1, Cmd=STOP
  -> For ME! STOP command

[CMD] Ch=0, Cmd=STOP
  -> For ME! STOP command
```

---

## ✅ Slave 팀 확인 사항

### 1. 기존 구현 확인
- [ ] Slave 보드가 SPI 패킷의 채널 필드(Byte 1)를 올바르게 읽고 있는지 확인
- [ ] DAC1(채널 0)과 DAC2(채널 1)가 독립적으로 동작하는지 확인
- [ ] 두 채널이 동시에 데이터를 받을 수 있는지 확인

### 2. 테스트 권장 사항
- [ ] `SPITEST DATA 0 0` 실행 → 채널 0 데이터 수신 확인
- [ ] `SPITEST DATA 0 1` 실행 → 채널 1 데이터 수신 확인
- [ ] `SPITEST PLAY 0 0` + `SPITEST PLAY 0 1` → 두 채널 동시 재생 확인

### 3. 버그 가능성 체크
- [ ] 잘못된 채널 번호(2 이상) 수신 시 에러 처리
- [ ] 채널 간 데이터 혼선 없는지 확인
- [ ] 두 채널 동시 데이터 수신 시 버퍼 오버플로우 없는지 확인

---

## 🔜 다음 단계: READY 핀 기반 실시간 스트리밍

이번 업데이트는 향후 **READY 핀을 이용한 실시간 오디오 스트리밍**을 위한 준비 작업입니다.

### 예정된 동작 방식:
1. Main 보드가 오디오 데이터를 준비
2. Slave의 **RDY 핀 상태 확인** (HIGH = 준비됨)
3. RDY가 HIGH이면 SPI로 데이터 전송
4. Slave가 데이터를 받아 DAC로 재생
5. 버퍼가 비면 Slave가 RDY 핀을 다시 HIGH로 설정
6. 반복...

### Slave 팀 준비 사항:
- RDY 핀 제어 로직 확인
- 버퍼 관리 전략 확인 (더블 버퍼링 등)
- 언더런 방지 메커니즘 확인
- 샘플링 레이트 32kHz 동작 확인

---

## 📋 테스트 체크리스트

### Slave 보드 준비 (테스트 전)

**⚠️ 중요: DIP 스위치가 아닙니다!**

1. Slave 보드를 시리얼 터미널에 연결 (115200 baud)
2. **시리얼 터미널 메뉴에서 '5' 입력** (SPI Communication Test)
3. "SPI monitoring started. RDY pin set HIGH." 메시지 확인

### Main 보드 명령 실행
```bash
# 채널 0 테스트
SPITEST DATA 0 0

# 채널 1 테스트
SPITEST DATA 0 1

# PLAY/STOP 테스트
SPITEST PLAY 0 0
SPITEST STOP 0 0
SPITEST PLAY 0 1
SPITEST STOP 0 1
```

### Slave 터미널 확인 사항
- [ ] 채널 번호가 정확히 출력되는가?
- [ ] 각 채널이 올바른 데이터를 받는가?
- [ ] 에러 메시지가 없는가?
- [ ] 통계 카운터가 정상 증가하는가?

---

## 📞 문의 사항

테스트 중 문제 발생 시 다음 정보를 포함하여 Main 팀에 문의해주세요:

1. **실행한 명령어**: 예) `SPITEST DATA 0 1`
2. **Slave 터미널 출력**: 전체 로그 복사
3. **예상 동작**: 어떻게 동작해야 하는지
4. **실제 동작**: 실제로 어떻게 동작했는지
5. **Slave 테스트 모드**: 시리얼 메뉴에서 Test 5를 선택했는지 확인

---

## 📚 관련 문서

- **SPITEST_COMMAND_GUIDE.md**: SPITEST 명령어 전체 가이드 (업데이트 예정)
- **SPI_PROTOCOL_SUMMARY.md**: SPI 프로토콜 요약
- **Core/Inc/spi_protocol.h**: SPI 패킷 구조체 정의

---

## 🎯 요약

### ✅ 변경사항
- `SPITEST DATA` 명령어에 채널 파라미터 추가
- `SPITEST PLAY/STOP` 명령어도 채널 지정 가능 (이미 구현되어 있었음)

### ✅ 영향
- **Slave 코드 수정 불필요** (SPI 프로토콜 자체는 동일)
- Main 보드에서 양쪽 채널을 개별적으로 테스트 가능

### ✅ 테스트 필요
- 채널 0, 1 데이터 수신 확인
- 두 채널 독립 동작 확인
- PLAY/STOP 명령 정상 동작 확인

### ✅ 다음 단계
- RDY 핀 기반 실시간 스트리밍 구현 예정
- Slave 팀의 버퍼 관리 및 RDY 핀 로직 확인 필요

---

**작성일**: 2025-11-14
**작성자**: Main Board Development Team
**프로젝트**: STM32H723 Audio Multiplexer Firmware v1.0.1
**배포 대상**: Slave Development Team
