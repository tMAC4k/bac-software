# CSP over CAN PoC Test Report

**Document ID:** BAC-FSW-TR-001
**Version:** 0.1.0 (Draft)

---

## Table of Contents

1. [Introduction](#1-introduction)
2. [Hardware](#2-hardware)
3. [Software and Versions](#3-software-and-versions)
4. [Protocol and Architecture](#4-protocol-and-architecture)
5. [Test Results](#5-test-results)
   - [T1 — Raw CAN TX/RX](#t1--raw-can-txrx)
   - [T2 — CSP Ping](#t2--csp-ping)
   - [T3 — Heartbeat 2 Hz](#t3--heartbeat-2-hz)
   - [T4 — Fragmented HK (64-byte)](#t4--fragmented-hk-64-byte)
   - [T5 — Bus Error Recovery](#t5--bus-error-recovery)
6. [Zephyr + libcsp Compliance](#6-zephyr--libcsp-compliance)
7. [Build and Flash Commands](#7-build-and-flash-commands)
8. [Conclusion](#8-conclusion)
- [Appendix A — Revision History](#appendix-a--revision-history)

---

## 1. Introduction

### 1.1 Purpose

This document records the results of the BAC CubeSat CSP over CAN proof-of-concept (PoC) hardware validation. The PoC validates the protocol decision from BAC-FSW-TN-001 (Hybrid CSP + SpaceCAN services) by exercising CAN bus communication, CSP transport, and baseline application services on target hardware.

### 1.2 Scope

Five progressive tests (T1–T5) were executed on two physical STM32F405 nodes connected via a CAN bus. Each test validates a specific layer of the communication stack, from raw CAN frames through CSP fragmentation to FDIR bus error recovery.

### 1.3 Reference Documents

| Document | ID | Version |
|---|---|---|
| Flight Software Architecture | BAC-FSW-SDD-001 | 0.3.0 |
| Protocol Trade Study | BAC-FSW-TN-001 | 0.2.1 |
| Test Procedure | BAC-FSW-TP-001 | 0.1.0 |
| Code Quality Guide | BAC-FSW-QA-001 | 0.1.0 |

---

## 2. Hardware

### 2.1 Boards

| Item | Detail |
|---|---|
| **MCU** | 2× WeAct STM32F405RGT6 Core Board **V1.1** |
| **SoC** | STM32F405RGT6 — ARM Cortex-M4F, 168 MHz, 1 MB Flash, 192 KB SRAM |
| **HSE** | 8 MHz crystal → PLL → 168 MHz SYSCLK |
| **LED** | **PB2** (GPIO_ACTIVE_HIGH) — Blue LED |
| **Button** | PA0 (not used in tests) |
| **USB** | USB-C (PA11/PA12) — not used (bare-metal firmware) |

### 2.2 CAN Transceiver

| Item | Detail |
|---|---|
| **Module** | SN65HVD230 (VP230) — 3.3V CAN transceiver |
| **IC** | Texas Instruments SN65HVD230 |
| **Voltage** | 3.3V (powered from WeAct 3V3 pin) |
| **Bitrate** | 500 kbps, sample point 87.5% |
| **Termination** | 120Ω between CANH and CANL (jumper on module) |

### 2.3 Wiring

```mermaid
graph LR
    subgraph Node_A["Node A (Server, addr 2)"]
        A_MCU["WeAct STM32F405<br/>PB9=CAN1_TX<br/>PB8=CAN1_RX"]
    end

    subgraph XCVR_A["SN65HVD230 #1"]
        A_TX["CTX"]
        A_RX["CRX"]
        A_H["CANH"]
        A_L["CANL"]
    end

    subgraph CAN_BUS["CAN Bus (500 kbps)"]
        BUS_H["CANH"]
        BUS_L["CANL"]
        TERM["120Ω termination"]
    end

    subgraph XCVR_B["SN65HVD230 #2"]
        B_TX["CTX"]
        B_RX["CRX"]
        B_H["CANH"]
        B_L["CANL"]
    end

    subgraph Node_B["Node B (Client, addr 3)"]
        B_MCU["WeAct STM32F405<br/>PB9=CAN1_TX<br/>PB8=CAN1_RX"]
    end

    A_MCU -- "PB9 → CTX" --> A_TX
    A_RX -- "CRX → PB8" --> A_MCU
    A_H --- BUS_H
    A_L --- BUS_L
    BUS_H --- TERM
    BUS_L --- TERM
    BUS_H --- B_H
    BUS_L --- B_L
    B_MCU -- "PB9 → CTX" --> B_TX
    B_RX -- "CRX → PB8" --> B_MCU
```

**Power:** Both SN65HVD230 modules powered from WeAct 3V3 pin (3.3V). GND shared.

### 2.4 Debug Probes

| Probe | Board | Flash Tool |
|---|---|---|
| **J-Link ARM-OB STM32** (S/N 20090928, V7.00, FW Aug 2012) | Node B (Client, addr 3) | JLinkExe direct |
| **ST-Link V2** (JTAG v42, API v2) | Node A (Server, addr 2) | OpenOCD 0.10.0 |

### 2.5 Host Environment

| Item | Detail |
|---|---|
| **OS** | WSL2 Ubuntu 20.04 on Windows (Linux 6.6.87.2-microsoft-standard-WSL2) |
| **USB passthrough** | usbipd-win v5.3.0 |

---

## 3. Software and Versions

| Component | Version |
|---|---|
| **Zephyr RTOS** | v3.7.1 |
| **libcsp** | v2.1 (commit `aceef30a`) |
| **Zephyr SDK** | 0.17.0 (ARM toolchain `arm-zephyr-eabi-gcc` 12.2.0) |
| **CMake** | 3.26.0 |
| **Ninja** | 1.11.1 |
| **Python** | 3.11.14 |
| **west** | 1.5.0 |
| **J-Link Software** | V8.10a |
| **OpenOCD** | 0.10.0 |

### 3.1 Custom Board Definition

A new Zephyr board definition was created at `boards/weact/stm32f405_core/` (7 files):

- `board.yml`, `board.cmake`, `Kconfig.stm32f405_core`, `Kconfig.defconfig`
- `stm32f405_core_defconfig` — clock, serial, CAN, GPIO, MPU, flash, log
- `stm32f405_core.dts` — device tree: PB2 LED (active high), PA0 button, USART1 PA9/PA10, CAN1 PB8/PB9, HSE 8 MHz → 168 MHz PLL
- `stm32f405_core-pinctrl.dtsi` — pin control overrides (empty, uses HAL defaults)

---

## 4. Protocol and Architecture

### 4.1 Protocol Stack

```mermaid
block-beta
    columns 1
    block:APP["Application Layer"]
        HB["Heartbeat<br/>(port 8)"]
        HK["Housekeeping<br/>(port 11)"]
        PING["CSP Ping<br/>(port 1)"]
        FDIR["FDIR<br/>(loss detection)"]
    end
    block:CSP["Transport Layer"]
        LIBCSP["libcsp v2.1<br/>routing · fragmentation (CFP v2) · services"]
    end
    block:DRV["Driver Layer"]
        ZCAN["Zephyr CAN API<br/>STM32F4 bxCAN driver"]
    end
    block:PHY["Physical Layer"]
        CAN["CAN 2.0B · 500 kbps · 29-bit extended ID · 8-byte MTU"]
    end

    APP --> CSP --> DRV --> PHY
```

### 4.2 Test Coverage Map

```mermaid
graph TD
    T1["T1: Raw CAN TX/RX"] --> DRV["Zephyr CAN Driver"]
    T2["T2: CSP Ping"] --> CSP["libcsp Transport"]
    T3["T3: Heartbeat 2 Hz"] --> APP["Application Services"]
    T4["T4: Fragmented HK"] --> FRAG["CSP CFP v2 Fragmentation"]
    T5["T5: Bus Error Recovery"] --> ERR["CAN Error Handling + FDIR"]

    DRV --> PHY["Physical Bus<br/>(bxCAN + SN65HVD230)"]
    CSP --> DRV
    APP --> CSP
    FRAG --> CSP
    ERR --> DRV

    style T1 fill:#22c55e,color:#fff
    style T2 fill:#22c55e,color:#fff
    style T3 fill:#22c55e,color:#fff
    style T4 fill:#22c55e,color:#fff
    style T5 fill:#22c55e,color:#fff
```

### 4.3 CSP Ports

| Port | Service |
|---|---|
| 1 | CSP_PING (libcsp built-in) |
| 8 | BAC_PORT_HEARTBEAT |
| 11 | BAC_PORT_HK |

### 4.4 CSP Node Topology

```mermaid
graph LR
    A["Node A<br/>CSP addr 2<br/>Server<br/>(ST-Link)"] <-- "CAN Bus 500 kbps<br/>CSP over CAN (CFP v2)" --> B["Node B<br/>CSP addr 3<br/>Client<br/>(J-Link)"]

    style A fill:#3b82f6,color:#fff
    style B fill:#f59e0b,color:#fff
```

---

## 5. Test Results

### T1 — Raw CAN TX/RX

| Item | Detail |
|---|---|
| **Objective** | Validate CAN bus connectivity using Zephyr CAN API directly, without CSP |
| **Layer tested** | Zephyr CAN driver → bxCAN → SN65HVD230 → physical bus |
| **Data sent** | 100 CAN frames, ID `0x100`, DLC=4, payload `[seq, seq>>8, 0xBA, 0xC0]` |
| **Interval** | 100 ms between frames |
| **RX timeout** | 15 seconds |

#### Flow

```mermaid
sequenceDiagram
    participant S as Node A (Server)
    participant BUS as CAN Bus
    participant C as Node B (Client)

    S->>S: can_add_rx_filter(0x100)
    Note over S: Waiting for 100 frames...
    C->>C: k_sleep(1s)

    loop 100 frames @ 100 ms
        C->>BUS: CAN frame [ID=0x100, DLC=4, seq|0xBAC0]
        BUS->>S: RX callback → rx_count++
    end

    Note over S: rx_count == 100 → PASS
    Note over C: err_count == 0 → PASS
```

#### CAN Message on Bus

```
CAN ID: 0x100 (11-bit standard)
DLC: 4 bytes
Data: [00 00 BA C0]  (frame 0)
      [01 00 BA C0]  (frame 1)
      ...
      [63 00 BA C0]  (frame 99)
```

#### Result

| Metric | Client | Server |
|---|---|---|
| Frames TX | 100 | — |
| TX Errors | 0 | — |
| Frames RX | — | 100 |
| CAN ESR (Error Status) | 0x00000000 | 0x00000000 |
| TEC/REC | 0/0 | 0/0 |
| **Verdict** | **PASS** | **PASS** |

#### LED Visual

Client blinks fast (250 ms), Server blinks slow (1000 ms) — to identify boards.

---

### T2 — CSP Ping

| Item | Detail |
|---|---|
| **Objective** | Validate CSP transport layer over CAN (connect, send, receive, close) |
| **Layer tested** | libcsp (routing, CFP v2 fragmentation, service handler) |
| **Protocol** | CSP Ping — port 1 (built-in), 10-byte echo |
| **Mode** | Infinite, LED ping-pong visual |

#### Flow

```mermaid
sequenceDiagram
    participant C as Node B (Client)
    participant CSP_C as libcsp
    participant BUS as CAN Bus (CFP v2)
    participant CSP_S as libcsp
    participant S as Node A (Server)

    S->>CSP_S: csp_bind(CSP_ANY) + csp_listen()
    C->>C: k_sleep(2s)

    loop Infinite ping-pong
        C->>CSP_C: csp_ping(addr=2, 10 bytes)
        CSP_C->>BUS: CAN frame 1 [BEGIN + 8B]
        CSP_C->>BUS: CAN frame 2 [CONT + 2B]
        BUS->>CSP_S: Reassemble 10 bytes
        CSP_S->>S: csp_service_handler() → echo
        Note over S: LED ON 500 ms
        CSP_S->>BUS: CAN frame 3 [BEGIN + 8B]
        CSP_S->>BUS: CAN frame 4 [CONT + 2B]
        BUS->>CSP_C: Reassemble 10 bytes
        CSP_C->>C: RTT measured
        Note over C: LED ON 500 ms
    end
```

#### CAN Messages on Bus (per ping)

Total: **4 CAN frames** per ping-pong (2 request + 2 response).
CSP Header encoded in 29-bit extended CAN ID: source, destination, sport, dport, priority.

#### Result

| Metric | Client | Server |
|---|---|---|
| Pings OK | 10 | 10 received |
| Pings Fail | 0 | 0 |
| **Verdict** | **PASS** | **PASS** |

#### LED Visual

Server LED on 500 ms when ping received → Client LED on 500 ms when pong received → alternating visual.

---

### T3 — Heartbeat 2 Hz

| Item | Detail |
|---|---|
| **Objective** | Validate continuous heartbeat service and loss detection (FDIR) |
| **Layer tested** | CSP application service + FDIR watchdog |
| **Protocol** | Heartbeat broadcast at 2 Hz (500 ms), CSP port 8 |
| **Mode** | Infinite, symmetric (both TX and RX simultaneously) |
| **Miss threshold** | 3 consecutive heartbeats (1.5 s timeout) |

#### Flow

```mermaid
sequenceDiagram
    participant A as Node A
    participant BUS as CAN Bus
    participant B as Node B

    par Symmetric — both TX and RX simultaneously
        loop Every 500 ms (2 Hz)
            A->>BUS: Heartbeat [state, err, uptime, seq]
            BUS->>B: RX → validate sequence
            Note over B: LED lub-dub
        end
    and
        loop Every 500 ms (2 Hz)
            B->>BUS: Heartbeat [state, err, uptime, seq]
            BUS->>A: RX → validate sequence
            Note over A: LED lub-dub
        end
    end

    Note over A,B: CAN cable disconnected!

    A--xBUS: TX fails (no ACK)
    B--xBUS: TX fails (no ACK)
    Note over A: 3 misses → peer LOST → LED flatline
    Note over B: 3 misses → peer LOST → LED flatline

    Note over A,B: CAN cable reconnected!
    A->>BUS: Heartbeat resumes
    BUS->>B: RX → peer ALIVE
    Note over A,B: LEDs resume lub-dub
```

#### Heartbeat Message (11 bytes via CSP)

```c
struct bac_heartbeat {
    uint8_t  node_state;    // BAC_STATE_NOMINAL (1)
    uint16_t error_count;   // 0
    uint32_t uptime_ms;     // milliseconds since boot
    uint32_t seq;           // incremental sequence
} __packed;
```

- Fragmented into 2 CAN frames (11 bytes > 8 MTU)
- Rate: 4 CAN frames/s per node (2 Hz × 2 frames)
- Total on bus: 8 CAN frames/s (both nodes)

#### Physical FDIR Test

1. CAN cable connected → LEDs do lub-dub (heartbeat visual)
2. **CAN cable disconnected** → LEDs go dark (flatline) within ~1.5 s
3. **CAN cable reconnected** → LEDs resume beating

#### Result

| Metric | Result |
|---|---|
| Heartbeat TX/RX | Functional on both nodes |
| Loss detection | < 2 s after disconnection |
| Recovery after reconnection | Automatic |
| **Verdict** | **PASS** |

#### LED Visual

Lub-dub (double pulse like a real heartbeat) when peer alive, flatline (LED off) when peer lost.

---

### T4 — Fragmented HK (64-byte)

| Item | Detail |
|---|---|
| **Objective** | Validate CSP CFP v2 fragmentation with large packet (64 bytes) |
| **Layer tested** | CSP fragmentation + reassembly + data integrity |
| **Protocol** | HK request/response, CSP port 11 |
| **Packet size** | 64 bytes (forces ~9 fragmented CAN frames) |
| **Mode** | Infinite, with integrity verification each cycle |

#### Flow

```mermaid
sequenceDiagram
    participant C as Node B (Client)
    participant BUS as CAN Bus
    participant S as Node A (Server)

    S->>S: csp_bind(port 11) + csp_listen()
    C->>C: k_sleep(2s)

    loop Infinite HK request/response
        C->>BUS: 1 CAN frame [HK request, 1 byte]
        BUS->>S: csp_read() → request received
        S->>S: bac_hk_fill() → 64-byte packet
        S->>BUS: CAN frame 1/9 [BEGIN]
        S->>BUS: CAN frame 2/9 [CONT]
        S->>BUS: ...
        S->>BUS: CAN frame 9/9 [END]
        BUS->>C: CFP v2 reassembly → 64 bytes
        C->>C: Verify fields (temp, voltage, GNSS, IMU)
        Note over C: LED accelerating wave (9 blinks)
        C->>C: k_sleep(2s)
    end
```

#### HK Packet (64 bytes, forcing fragmentation)

The on-the-wire HK packet is `struct bac_mcu_hk_pkt` defined in
`shared/include/bac/msg_defs.h`. It uses integer fixed-point throughout
(mV / mA / mC / udeg / mm / Q14) so the layout is byte-exact between the
MCU firmware and the SBC F Prime bridge. See #36 for the rationale and
the migration from the previous float-based `bac_hk_packet`.

```c
struct __attribute__((packed)) bac_mcu_hk_pkt {
    uint32_t uptime_s;       uint32_t rtc_epoch;       /*  8 bytes */
    uint16_t vbus_mV;        int16_t  ibus_mA;         /*  4 bytes */
    uint16_t power_mW;                                 /*  2 bytes */
    int16_t  mcu_temp_mC;    int16_t  imu_temp_mC;     /*  4 bytes */
    int32_t  gnss_lat_udeg;  int32_t  gnss_lon_udeg;
    int32_t  gnss_alt_mm;                              /* 12 bytes */
    int16_t  imu_quat_w;     int16_t  imu_quat_x;
    int16_t  imu_quat_y;     int16_t  imu_quat_z;      /*  8 bytes (Q14) */
    uint32_t can_tx_count;   uint32_t can_rx_count;
    uint16_t can_err_count;                            /* 10 bytes */
    uint16_t error_count;    uint16_t fram_usage;
    uint8_t  node_state;     uint8_t  gnss_fix;
    uint16_t seq;                                      /*  8 bytes */
    uint8_t  _reserved[8];                             /*  8 bytes */
};                                                     /* Total: 64 bytes */
```

#### CAN Frames on Bus (per request/response)

```
Client→Server: 1 CAN frame (1-byte request)
Server→Client: ~9 CAN frames (64 bytes / ~7 payload per CFP v2 frame)

Total: ~10 CAN frames per HK cycle
Each frame: 29-bit extended CAN ID + 8 bytes data
```

#### Integrity Verification

| Field | Expected | Verified |
|---|---|---|
| `mcu_temp_mC` | 25500 (25.5 °C) | Match |
| `node_state` | BAC_STATE_NOMINAL | Match |
| `gnss_fix` | BAC_GNSS_FIX_3D | Match |
| `vbus_mV` | 3300 (3.3 V) | Match |
| `imu_quat_w` | 16384 (Q14 = 1.0, identity) | Match |

#### Result

| Metric | Value |
|---|---|
| Requests sent | 10+ |
| Responses OK | 10+ (100%) |
| Integrity verification | All fields match |
| Fragmentation/Reassembly | 64 bytes across ~9 CAN frames |
| **Verdict** | **PASS** |

#### LED Visual

Client does accelerating wave (9 blinks getting faster, simulating fragments arriving) → off → repeats every ~2.5 s.

---

### T5 — Bus Error Recovery

| Item | Detail |
|---|---|
| **Objective** | Validate automatic CAN bus error recovery (bus-off recovery) |
| **Layer tested** | CAN error handling + FDIR + CSP resilience |
| **Active services** | Heartbeat 2 Hz + HK server (simultaneous) |
| **Mode** | Infinite, continuous CAN state monitoring |
| **Recovery mode** | `CAN_MANUAL_RECOVERY_MODE` (Kconfig) + `can_recover()` |

#### Flow

```mermaid
stateDiagram-v2
    [*] --> ERROR_ACTIVE: Boot + CAN start

    ERROR_ACTIVE --> ERROR_ACTIVE: Normal operation<br/>LED: lub-dub
    ERROR_ACTIVE --> ERROR_WARNING: TX_ERR > 96<br/>Cable issue

    ERROR_WARNING --> ERROR_PASSIVE: TX_ERR > 127
    ERROR_WARNING --> ERROR_ACTIVE: Errors cleared

    ERROR_PASSIVE --> BUS_OFF: TX_ERR > 255
    ERROR_PASSIVE --> ERROR_ACTIVE: Errors cleared

    BUS_OFF --> ERROR_ACTIVE: can_recover() + cable reconnected<br/>LED: 3 celebration flashes

    state ERROR_ACTIVE {
        [*] --> Healthy
        Healthy: LED lub-dub (heartbeat)
        Healthy: Heartbeat TX/RX active
        Healthy: HK server running
    }

    state ERROR_WARNING {
        [*] --> Warning
        Warning: LED frantic blink (50 ms)
    }

    state ERROR_PASSIVE {
        [*] --> Passive
        Passive: LED frantic blink (50 ms)
    }

    state BUS_OFF {
        [*] --> Dead
        Dead: LED off (flatline)
        Dead: can_recover(2s) called
    }
```

**Monitor thread** reads `can_get_state()` every 200 ms. On `BUS_OFF`, calls `can_recover(timeout=2s)` to attempt bus re-entry. After recovery, heartbeat and HK services resume automatically.

#### Physical Test

| Step | Action | CAN State | LED |
|---|---|---|---|
| 1 | Cable connected | ERROR_ACTIVE (TX_ERR=0, RX_ERR=0) | Lub-dub |
| 2 | Cable disconnected | ERROR_ACTIVE → WARNING → PASSIVE → BUS_OFF (~100 ms) | Lub-dub → frantic blink → off |
| 3 | `can_recover()` called | Waiting for 11 recessive bits (up to 2 s) | Off |
| 4 | Cable reconnected | BUS_OFF → ERROR_ACTIVE | Off → 3 celebration flashes → lub-dub |

#### Result

| Metric | Result |
|---|---|
| Bus-off detection | Automatic via `can_get_state()` |
| Automatic recovery | `can_recover()` successful |
| Heartbeat resumed | Yes, after reconnection |
| LED visual correct | Lub-dub → frantic → off → celebration → lub-dub |
| **Verdict** | **PASS** |

#### LED Visual

| LED Pattern | Meaning |
|---|---|
| Lub-dub (double pulse) | Bus healthy, peer alive |
| Frantic fast blink (50 ms) | Bus error or peer lost |
| Off | Bus-off (dead) |
| 3 long flashes | Bus just recovered |

---

## 6. Zephyr + libcsp Compliance

| Requirement | Status | Evidence |
|---|---|---|
| Zephyr CAN API functional (bxCAN STM32F4) | **PASS** | T1: 100/100 frames, 0 errors |
| libcsp as Zephyr module | **PASS** | west.yml imports libcsp, compiles as module |
| CSP over CAN (29-bit extended ID) | **PASS** | T2–T5: CSP routing functional |
| CSP fragmentation CFP v2 | **PASS** | T4: 64 bytes → ~9 CAN frames reassembled |
| CSP service handler (ping) | **PASS** | T2: 10/10 pings, RTT measured |
| Custom CSP services (heartbeat, HK) | **PASS** | T3: 2 Hz continuous; T4: request/response |
| CAN error detection | **PASS** | T5: ERROR_ACTIVE/WARNING/PASSIVE/BUS_OFF |
| CAN bus-off recovery | **PASS** | T5: `can_recover()` + automatic resume |
| FDIR heartbeat monitoring | **PASS** | T3/T5: loss detection < 2 s |
| Dual-node CAN communication | **PASS** | All tests: 2× STM32F405 via SN65HVD230 |
| MISRA-C compiler flags | **PASS** | `-Wall -Wextra -Werror -Wshadow -Wconversion` |
| Zero frame loss (nominal) | **PASS** | T1: 100/100, T4: 10/10 |

---

## 7. Build and Flash Commands

### 7.1 Build

```bash
# General pattern
west build -b stm32f405_core app -d app/<build_dir> \
  -- -DOVERLAY_CONFIG="<overlay>.conf" \
     -DPython3_EXECUTABLE=/usr/local/bin/python3.11

# Example: T1 client
west build -b stm32f405_core app -d app/build_weact_a \
  -- -DOVERLAY_CONFIG="weact_test.conf" \
     -DPython3_EXECUTABLE=/usr/local/bin/python3.11
```

### 7.2 Flash

```bash
# Flash via J-Link (Node B / Client)
JLinkExe -device STM32F405RG -if SWD -speed 4000 -autoconnect 1 \
  -CommandFile <(echo "loadfile app/build_weact_a/zephyr/zephyr.hex
r
g
exit")

# Flash via ST-Link V2 (Node A / Server)
sudo openocd -f interface/stlink-v2.cfg -f target/stm32f4x.cfg \
  -c "program app/build_weact_b/zephyr/zephyr.hex verify reset exit"
```

### 7.3 Read Results via Debugger

```bash
# J-Link: read result struct from RAM
JLinkExe -device STM32F405RG -if SWD -speed 4000 -autoconnect 1 \
  -CommandFile <(echo "h
mem32 <addr> 5
g
exit")

# ST-Link: read result struct from RAM
sudo openocd -f interface/stlink-v2.cfg -f target/stm32f4x.cfg \
  -c "init; halt; mdw <addr> 5; resume; exit"
```

### 7.4 USB Passthrough (WSL2)

```powershell
# On Windows PowerShell (Admin)
usbipd list
usbipd bind --busid <BUSID>
usbipd attach --wsl --busid <BUSID>
```

---

## 8. Conclusion

The **CSP over CAN** proof-of-concept is **fully validated on real hardware**. The Zephyr 3.7.1 + libcsp v2.1 stack over bxCAN at 500 kbps with SN65HVD230 transceiver is functional, reliable, and recovers from bus errors automatically. The five tests cover every layer from raw CAN through FDIR with recovery, validating the full communication stack defined in BAC-FSW-TN-001 (Hybrid CSP + SpaceCAN services).

### Summary

```mermaid
graph TB
    subgraph Results["All Tests PASSED"]
        T1["T1: Raw CAN TX/RX<br/>100/100 frames"]
        T2["T2: CSP Ping<br/>10/10 pings"]
        T3["T3: Heartbeat 2 Hz<br/>FDIR validated"]
        T4["T4: Fragmented HK<br/>64B → 9 CAN frames"]
        T5["T5: Bus Error Recovery<br/>Auto recovery OK"]
    end

    T1 --> L1["Zephyr CAN Driver<br/>+ Physical Bus"]
    T2 --> L2["CSP Transport<br/>+ Fragmentation"]
    T3 --> L3["Application Services<br/>+ FDIR"]
    T4 --> L4["CSP CFP v2<br/>Reassembly"]
    T5 --> L5["CAN Error Handling<br/>+ Auto Recovery"]

    style T1 fill:#22c55e,color:#fff
    style T2 fill:#22c55e,color:#fff
    style T3 fill:#22c55e,color:#fff
    style T4 fill:#22c55e,color:#fff
    style T5 fill:#22c55e,color:#fff
    style L1 fill:#1e40af,color:#fff
    style L2 fill:#1e40af,color:#fff
    style L3 fill:#1e40af,color:#fff
    style L4 fill:#1e40af,color:#fff
    style L5 fill:#1e40af,color:#fff
```

| Test | Verdict | Layer Validated |
|---|---|---|
| **T1** Raw CAN TX/RX | **PASS** (100/100) | Zephyr CAN driver + physical bus |
| **T2** CSP Ping | **PASS** (10/10) | CSP transport + fragmentation |
| **T3** Heartbeat 2 Hz | **PASS** | CSP application service + FDIR |
| **T4** Fragmented HK | **PASS** (10/10) | CSP CFP v2 64-byte reassembly |
| **T5** Bus Error Recovery | **PASS** | CAN error handling + automatic recovery |

---

## Appendix A — Revision History

| Version | Date | Author | Changes |
|---|---|---|---|
| 0.1.0 | 2026-03-22 | Gui | Initial release — T1–T5 hardware validation results |
