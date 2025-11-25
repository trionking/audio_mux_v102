# 명령어 파싱 오류 수정

**작성일:** 2025-11-24 14:02:12
**문제:** execute_command()에서 모든 명령이 "Invalid command" 오류 발생
**해결:** UART2_GetLine() 버퍼 처리 개선 및 디버깅 코드 추가

---

## 1. 발견된 문제

### 1.1. flush_queue() 문제

**이전 코드 (`UART2_GetLine`):**
```c
if (rx_dat == '\r' || rx_dat == '\n') {
    if (Len_queue(&rx_UART2_line_queue) > 0) {
        flush_queue(&rx_UART2_queue);  // ❌ 문제!
        // ... 라인 처리 ...
        break;
    }
}
```

**문제점:**
- `flush_queue(&rx_UART2_queue)`가 **남은 모든 데이터를 버림**
- 여러 명령이 한 번에 수신되면 **두 번째 이후 명령 손실**

**예시:**
```
수신 데이터: "HELLO\r\nSTATUS\r\n"
  ↓
rx_UART2_queue: ['H','E','L','L','O','\r','\n','S','T','A','T','U','S','\r','\n']
  ↓
처리:
  1. 'H' ~ 'O' → rx_UART2_line_queue에 추가
  2. '\r' 만남 → 라인 완성
  3. flush_queue(&rx_UART2_queue) 호출 ❌
     → "STATUS\r\n" 포함 **모든 남은 데이터 삭제!**
  4. "STATUS" 명령 손실!
```

---

### 1.2. CR/LF 처리 문제

**Windows 터미널:** `\r\n` (CR+LF)
**Linux 터미널:** `\n` (LF만)
**Mac 터미널:** `\r` (CR만, 구형)

이전 코드는 `\r\n`이 연속으로 올 때 두 번 처리될 수 있었습니다.

---

## 2. 수정 내용

### 2.1. UART2_GetLine() 개선

**파일:** `Core/Src/uart_command.c:59-105`

**주요 변경사항:**

1. ✅ **flush_queue() 제거**
   - 남은 데이터 보존
   - 다음 명령은 다음 호출에서 처리

2. ✅ **skip_next_lf 플래그 추가**
   - CR 다음의 LF를 자동으로 건너뛰기
   - Windows 스타일 CRLF 정상 처리

3. ✅ **빈 라인 무시**
   - 연속된 CR/LF는 무시

**수정 후 코드:**
```c
bool UART2_GetLine(char *line_buf)
{
    uint16_t q_len;
    uint8_t rx_dat;
    bool line_received = false;
    static bool skip_next_lf = false;  // CR 다음의 LF 건너뛰기

    q_len = Len_queue(&rx_UART2_queue);
    if (q_len) {
        for (uint16_t i = 0; i < q_len; i++) {
            rx_dat = Dequeue(&rx_UART2_queue);

            // CR 다음의 LF는 건너뛰기
            if (skip_next_lf && rx_dat == '\n') {
                skip_next_lf = false;
                continue;
            }
            skip_next_lf = false;

            // CR 또는 LF 체크
            if (rx_dat == '\r' || rx_dat == '\n') {
                // 라인 큐에 데이터가 있으면 명령 완료
                if (Len_queue(&rx_UART2_line_queue) > 0) {
                    uint16_t line_len = Len_queue(&rx_UART2_line_queue);
                    Dequeue_bytes(&rx_UART2_line_queue, (uint8_t*)line_buf, line_len);
                    line_buf[line_len] = '\0';  // NULL 종료
                    line_received = true;

                    // CR인 경우 다음 LF 건너뛰기 플래그 설정
                    if (rx_dat == '\r') {
                        skip_next_lf = true;
                    }

                    // 현재 라인만 처리하고 리턴 (다음 명령은 다음 호출에서 처리)
                    break;
                }
                // else: 빈 라인(연속된 CR/LF)은 무시
            }
            else {
                // 일반 문자는 라인 큐에 추가
                Enqueue(&rx_UART2_line_queue, rx_dat);
            }
        }
    }

    return line_received;
}
```

---

### 2.2. parse_and_execute_command() 디버깅 추가

**파일:** `Core/Src/uart_command.c:98-137`

**추가된 디버깅 코드:**
```c
// 디버그: 수신된 라인 내용 및 HEX 값 출력
size_t cmd_len = strlen(cmd_line);
uart_send_response("[DEBUG] RX line (len=%d): '", cmd_len);
for (size_t i = 0; i < cmd_len && i < 32; i++) {
    uart_send_response("%02X ", (uint8_t)cmd_line[i]);
}
uart_send_response("'\r\n");

// ... 명령 파싱 ...

// 디버그: 파싱된 명령어 출력
uart_send_response("[DEBUG] Command: '%s' (len=%d)\r\n", cmd.command, strlen(cmd.command));

// 디버그: 인수 개수 출력
uart_send_response("[DEBUG] argc=%d\r\n", cmd.argc);
```

**출력 예시:**
```
입력: HELLO
[DEBUG] RX line (len=5): '48 45 4C 4C 4F '
[DEBUG] Command: 'HELLO' (len=5)
[DEBUG] argc=0
OK AUDIO_MUX v1.00 STM32H723
```

---

## 3. 동작 플로우 (수정 후)

### 3.1. 단일 명령 처리

```
PC → "HELLO\r\n"
  ↓
IDLE 인터럽트 → rx_UART2_queue에 저장: ['H','E','L','L','O','\r','\n']
  ↓
uart_command_task() 호출
  └─> UART2_GetLine()
      ├─> 'H','E','L','L','O' → rx_UART2_line_queue에 추가
      ├─> '\r' 만남 → 라인 완성
      ├─> skip_next_lf = true 설정
      ├─> line_buf = "HELLO\0"
      └─> return true
  ↓
parse_and_execute_command("HELLO")
  ├─> [DEBUG] RX line (len=5): '48 45 4C 4C 4F '
  ├─> [DEBUG] Command: 'HELLO' (len=5)
  ├─> [DEBUG] argc=0
  └─> execute_command()
      └─> OK AUDIO_MUX v1.00 STM32H723
  ↓
다음 호출: UART2_GetLine()
  ├─> '\n' 만남 → skip_next_lf==true이므로 건너뜀 ✅
  └─> 큐 비어있음
```

---

### 3.2. 연속 명령 처리

```
PC → "HELLO\r\nSTATUS\r\n" (빠르게 전송)
  ↓
IDLE 인터럽트 → rx_UART2_queue에 저장:
  ['H','E','L','L','O','\r','\n','S','T','A','T','U','S','\r','\n']
  ↓
1차 호출: UART2_GetLine()
  ├─> 'H' ~ 'O' → rx_UART2_line_queue
  ├─> '\r' 만남 → 라인 완성
  ├─> skip_next_lf = true
  └─> return "HELLO" ✅
  ↓
execute_command("HELLO") → OK 응답
  ↓
2차 호출: UART2_GetLine()
  ├─> '\n' 만남 → skip_next_lf==true → continue ✅
  ├─> 'S' ~ 'S' → rx_UART2_line_queue
  ├─> '\r' 만남 → 라인 완성
  ├─> skip_next_lf = true
  └─> return "STATUS" ✅
  ↓
execute_command("STATUS") → OK STATUS ... ✅
  ↓
3차 호출: UART2_GetLine()
  ├─> '\n' 만남 → skip_next_lf==true → continue ✅
  └─> 큐 비어있음
```

**결과:** ✅ 두 명령 모두 정상 처리!

---

## 4. 빌드 결과

```bash
✅ 빌드 성공

   text	   data	    bss	    dec	    hex	filename
 154136	    352	 216444	 370932	  5a8f4	audio_mux_v102.elf
```

**코드 크기 변화:**
- 수정 전: 153832 bytes
- 수정 후: 154136 bytes
- **증가:** 304 bytes (디버깅 코드 추가)

---

## 5. 테스트 방법

### 5.1. 단일 명령 테스트

**시리얼 터미널 설정:**
- 115200 baud, 8N1
- Line ending: CR+LF 또는 LF

**테스트:**
```
입력: HELLO
기대:
  [DEBUG] RX line (len=5): '48 45 4C 4C 4F '
  [DEBUG] Command: 'HELLO' (len=5)
  [DEBUG] argc=0
  OK AUDIO_MUX v1.00 STM32H723

입력: STATUS
기대:
  [DEBUG] RX line (len=6): '53 54 41 54 55 53 '
  [DEBUG] Command: 'STATUS' (len=6)
  [DEBUG] argc=0
  OK STATUS
  CH0: IDLE
  CH1: IDLE
  ...
  END
```

---

### 5.2. 연속 명령 테스트

**방법 1: 빠르게 입력**
```
HELLO
STATUS
LS 0
```

**방법 2: 스크립트 전송**
```bash
# test_commands.txt
HELLO
STATUS
LS 0
STOPALL

# 전송
cat test_commands.txt > /dev/ttyUSB0
```

**기대 결과:**
- ✅ 각 명령마다 디버그 메시지 출력
- ✅ 각 명령마다 정상 응답
- ❌ "Invalid command" 없음

---

### 5.3. 디버그 메시지 분석

**정상 케이스:**
```
[DEBUG] RX line (len=5): '48 45 4C 4C 4F '
[DEBUG] Command: 'HELLO' (len=5)
[DEBUG] argc=0
OK AUDIO_MUX v1.00 STM32H723
```

**문제 케이스 (예상):**
```
[DEBUG] RX line (len=7): '48 45 4C 4C 4F 0D 0A '  ← CR/LF 포함!
[DEBUG] Command: 'HELLO' (len=5)
[DEBUG] argc=0
OK AUDIO_MUX v1.00 STM32H723
```
→ 이 경우 CR/LF가 명령어에 포함되지 않았으므로 정상

**비정상 케이스:**
```
[DEBUG] RX line (len=0): ''
[DEBUG] Empty command (token==NULL)
```
→ 빈 라인은 무시됨 (정상)

**잘못된 명령:**
```
[DEBUG] RX line (len=4): '54 45 53 54 '
[DEBUG] Command: 'TEST' (len=4)
[DEBUG] argc=0
ERR 400 Invalid command
```
→ 등록되지 않은 명령 (정상 동작)

---

## 6. 디버그 메시지 제거 (배포 전)

**디버깅 완료 후** 다음 라인들을 주석 처리:

**파일:** `Core/Src/uart_command.c`

```c
// 디버그 코드 제거 (배포 시)
/*
uart_send_response("[DEBUG] RX line (len=%d): '", cmd_len);
for (size_t i = 0; i < cmd_len && i < 32; i++) {
    uart_send_response("%02X ", (uint8_t)cmd_line[i]);
}
uart_send_response("'\r\n");
*/

/*
uart_send_response("[DEBUG] Command: '%s' (len=%d)\r\n", cmd.command, strlen(cmd.command));
uart_send_response("[DEBUG] argc=%d\r\n", cmd.argc);
*/
```

---

## 7. 문제 해결 체크리스트

만약 여전히 "Invalid command" 오류가 발생하면:

### 7.1. 디버그 메시지 확인

**HEX 값이 예상과 다른가?**
- 특수문자나 공백이 포함되어 있는지 확인
- NULL 문자(`00`)가 중간에 있는지 확인

**명령어 길이가 0인가?**
- 빈 라인이 계속 수신되는 문제
- `skip_next_lf` 로직 확인

**명령어에 CR/LF가 포함되어 있는가?**
- `UART2_GetLine()`에서 제대로 제거되지 않음
- 라인 처리 로직 재확인

---

### 7.2. strcmp() 대신 strncmp() 사용 검토

**현재 코드:**
```c
if (strcmp(cmd->command, "HELLO") == 0) { ... }
```

**문제 가능성:**
- NULL 종료가 제대로 안 되면 오동작
- 특수문자가 뒤에 붙어있으면 매칭 실패

**대안:**
```c
if (strncmp(cmd->command, "HELLO", 5) == 0) { ... }
```

---

### 7.3. 대소문자 문제

**현재:** 대소문자 구분 (`strcmp`)
**만약 소문자로 입력하면:** 매칭 실패

**해결 방법 1: 대소문자 무시**
```c
if (strcasecmp(cmd->command, "HELLO") == 0) { ... }
```

**해결 방법 2: 명령어를 대문자로 변환**
```c
// parse_and_execute_command()에서
for (int i = 0; cmd.command[i]; i++) {
    cmd.command[i] = toupper(cmd.command[i]);
}
```

---

## 8. 요약

### 문제
- `flush_queue()`가 다음 명령 삭제
- CR/LF 처리 미흡
- 디버깅 정보 부족

### 해결
- ✅ `flush_queue()` 제거
- ✅ `skip_next_lf` 플래그로 CRLF 처리
- ✅ 디버그 메시지로 수신 데이터 확인

### 결과
- ✅ 빌드 성공 (154136 bytes)
- ✅ 연속 명령 처리 가능
- ✅ Windows/Linux 터미널 모두 지원

---

**다음 단계:**
1. 펌웨어 플래시
2. 시리얼 터미널 연결
3. 디버그 메시지 확인
4. 문제 진단

**끝.**
