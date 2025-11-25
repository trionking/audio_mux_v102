# 문서 디렉토리 (.doc)

이 폴더는 STM32H723 오디오 멀티플렉서 프로젝트의 기술 문서를 담고 있습니다.

## 📚 문서 목록

### 프로젝트 전체

| 문서 | 설명 | 최종 업데이트 |
|------|------|--------------|
| **PROJECT_UPDATE_SUMMARY.md** | 프로젝트 전체 진행 상황 요약 | 2025-11-06 |
| **INTEGRATION_TEST_CHECKLIST.md** | Master-Slave 통합 테스트 체크리스트 | 2025-11-01 |

### Main Board (STM32H723)

| 문서 | 설명 | 최종 업데이트 |
|------|------|--------------|
| **AUDIO_STREAMING_IMPLEMENTATION.md** | 오디오 스트리밍 시스템 구현 요약 | 2025-11-06 |
| **PC_UART_PROTOCOL.md** | PC ↔ Main Board UART 프로토콜 명세 | 2025-11-01 |
| **YMODEM_UPLOAD_GUIDE.md** | Y-MODEM 파일 업로드 시스템 가이드 | 2025-11-06 |
| **SDMMC_DMA_SETUP.md** | SDMMC DMA 모드 설정 가이드 | 2025-10-26 |

### Slave Board (STM32H523)

| 문서 | 설명 | 최종 업데이트 |
|------|------|--------------|
| **SLAVE_IMPLEMENTATION_SPEC.md** | Slave 펌웨어 상세 명세서 (58KB) | 2025-11-06 |
| **SLAVE_AUDIO_STREAM_GUIDE_20251106.md** | Slave 오디오 스트리밍 실무 가이드 | 2025-11-06 |

### Master-Slave 통신 (SPI)

| 문서 | 설명 | 최종 업데이트 |
|------|------|--------------|
| **PROTOCOL_SUMMARY.md** | SPI 프로토콜 요약 (양팀 공유용) | 2025-11-06 |
| **SPITEST_COMMAND_GUIDE.md** | SPI 통신 테스트 명령 가이드 | 2025-11-03 |

### 문제 해결 기록

| 문서 | 설명 | 최종 업데이트 |
|------|------|--------------|
| **SPI_DEBUG_ANALYSIS.md** | SPI 수신 문제 분석 및 해결 | 2025-11-04 |
| **USB_CDC_TIMEOUT_FIX.md** | USB CDC 타임아웃 문제 해결 | 2025-10-27 |

---

## 📁 백업 파일 (.archive)

더 이상 사용하지 않는 구식 문서들은 `.archive` 폴더에 백업되어 있습니다:

- `FIRMWARE_UART_YMODEM_GUIDE.md` (구식, YMODEM_UPLOAD_GUIDE.md로 대체)
- `SPI_TEST_GUIDE.md` (SPITEST_COMMAND_GUIDE.md로 통합)
- `SPI_PROTOCOL_TEST.md` (SPITEST_COMMAND_GUIDE.md로 통합)

---

## 🔍 문서 선택 가이드

**프로젝트를 처음 시작한다면:**
1. PROJECT_UPDATE_SUMMARY.md (전체 개요)
2. PROTOCOL_SUMMARY.md (Master-Slave 통신)

**Main 보드 개발자:**
1. AUDIO_STREAMING_IMPLEMENTATION.md (시스템 구조)
2. PC_UART_PROTOCOL.md (명령 프로토콜)
3. YMODEM_UPLOAD_GUIDE.md (파일 업로드)

**Slave 보드 개발자:**
1. PROTOCOL_SUMMARY.md (프로토콜 개요)
2. SLAVE_AUDIO_STREAM_GUIDE_20251106.md (실무 가이드)
3. SLAVE_IMPLEMENTATION_SPEC.md (상세 명세)

**통합 테스트 담당자:**
1. INTEGRATION_TEST_CHECKLIST.md (체크리스트)
2. SPITEST_COMMAND_GUIDE.md (테스트 명령)

---

**최종 정리일**: 2025-11-07
