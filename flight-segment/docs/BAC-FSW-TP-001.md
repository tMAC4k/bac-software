# CSP over CAN Proof-of-Concept Test Procedure

**Document ID:** BAC-FSW-TP-001
**Version:** 0.1.0 (Draft)
**Date:** 2026-02-28
**Status:** Draft
**License:** CC BY-SA 4.0

---

## Table of Contents

1. [Introduction](#1-introduction)
2. [Hardware Setup](#2-hardware-setup)
3. [Software Setup](#3-software-setup)
4. [Board Definition](#4-board-definition)
5. [Application Architecture](#5-application-architecture)
6. [Test Procedures](#6-test-procedures)
7. [Monitoring and Verification](#7-monitoring-and-verification)
- [Appendix A — File Structure](#appendix-a--file-structure)
- [Appendix B — Kconfig Reference](#appendix-b--kconfig-reference)
- [Appendix C — Revision History](#appendix-c--revision-history)

---

## 1. Introduction

### 1.1 Purpose

This document defines the test procedure for the BAC CubeSat CSP over CAN proof-of-concept (PoC). The PoC validates the protocol decision from BAC-FSW-TN-001 (Hybrid CSP + SpaceCAN services) by exercising CAN bus communication, CSP transport, and baseline application services on target hardware.

### 1.2 Scope

The PoC covers six tests of increasing complexity:

| Test | Description | Protocol Layer |
|------|-------------|----------------|
| T1 | Raw CAN TX/RX | Zephyr CAN API (no CSP) |
| T2 | CSP Ping | CSP built-in service |
| T3 | Heartbeat 2 Hz / 10 min | Application service (CSP port 8) |
| T4 | Fragmented HK (64-byte) | CSP fragmentation (CFP) |
| T5 | Bus Error Recovery | CAN error management |
| T6 | CAN Pair Failover | Deferred — requires bacBus v4r1 hardware |

### 1.3 Reference Documents

| ID | Document | Source |
|----|----------|--------|
| RD-1 | BAC-FSW-SDD-001 — Flight Software Architecture | BAC Project |
| RD-2 | BAC-FSW-TN-001 — Communication Protocol Trade Study | BAC Project |
| RD-3 | CubeSat Space Protocol (CSP) v2.1 | libcsp |
| RD-4 | Zephyr RTOS v3.7.1 Documentation | Zephyr Project |

---

## 2. Hardware Setup

### 2.1 Required Components

| Qty | Component | Notes |
|-----|-----------|-------|
| 2 | SparkFun MicroMod STM32F405 Processor Board | bxCAN native |
| 2 | SparkFun MicroMod carrier board | USB-serial console |
| 2 | ATA6571 CAN transceiver breakout | External, 3.3 V logic |
| 2 | 120 ohm resistor | CAN bus termination |
| — | Jumper wires, breadboard | Point-to-point wiring |

### 2.2 Wiring Diagram

```
   Node A (CSP addr 2)                           Node B (CSP addr 3)
  +------------------+                           +------------------+
  |  STM32F405       |                           |  STM32F405       |
  |                  |                           |                  |
  |  PB9 (CAN1_TX)--+--+                   +--+--PB9 (CAN1_TX)  |
  |  PB8 (CAN1_RX)--+--+--+             +--+--+--PB8 (CAN1_RX)  |
  |                  |  |  |             |  |  |                  |
  +------------------+  |  |             |  |  +------------------+
                        |  |             |  |
                   +----+--+---+    +----+--+---+
                   |  ATA6571  |    |  ATA6571  |
                   |           |    |           |
                   |  CANH  ---+----+--  CANH   |
                   |  CANL  ---+----+--  CANL   |
                   |           |    |           |
                   +-----------+    +-----------+
                        |                |
                      [120R]           [120R]
                     (term.)           (term.)
```

### 2.3 Bus Parameters

- **Bitrate:** 500 kbps
- **CAN ID format:** 29-bit extended (CSP CFP v2)
- **Sample point:** 87.5%
- **Termination:** 120 ohm between CANH and CANL at each bus end
- **Console:** USART1 (PA9/PA10) via MicroMod USB-serial, 115200 baud

---

## 3. Software Setup

### 3.1 Prerequisites

| Tool | Version | Notes |
|------|---------|-------|
| Zephyr SDK | 0.16.8+ | ARM toolchain required |
| west | 1.3+ | Zephyr build/workspace tool |
| Python | 3.10+ | Required by Zephyr 3.7.x |
| CMake | 3.20+ | Build system |
| DFU-util / STM32CubeProgrammer / J-Link | — | For flashing firmware |

### 3.2 Workspace Initialization

The west manifest (`west.yml`) pulls Zephyr v3.7.1 and libcsp (pinned to commit `aceef30a`). Only essential modules are imported (cmsis, hal_stm32, picolibc, mbedtls) to keep `west update` fast.

```bash
cd flight-segment
west init -l .
west update
```

### 3.3 Build Commands

Each test is selected via Kconfig choice. Build separately for each node using overlay configs:

```bash
# General pattern
west build -b micromod_stm32f405 app -- \
  -DOVERLAY_CONFIG="<node>.conf" -DCONFIG_BAC_TEST_<Tn>=y

# Flash via DFU (default runner)
west flash
```

Node overlay configs:

| File | CSP Address | Peer Address | Role |
|------|-------------|--------------|------|
| `node_a.conf` | 2 | 3 | Server (listener) |
| `node_b.conf` | 3 | 2 | Client (sender) |

> **Note:** Addresses 2 and 3 are for PoC validation only. The operational 4-node system uses the allocation defined in BAC-FSW-TN-001 Appendix B: 1 = OBC, 2 = EPS, 3 = MCU-1, 4 = MCU-2.

---

## 4. Board Definition

A custom Zephyr board definition (`micromod_stm32f405`) is provided for the SparkFun MicroMod STM32F405 Processor Board, registered via `zephyr/module.yml`.

### 4.1 SoC Configuration

| Parameter | Value |
|-----------|-------|
| SoC | STM32F405RGT6 |
| Core | ARM Cortex-M4 (168 MHz) |
| Flash | 1 MB |
| SRAM | 192 KB (128 KB main + 64 KB CCM) |
| HSE | 8 MHz crystal |
| PLL | 8 MHz / 8 * 336 / 2 = 168 MHz |

### 4.2 Peripheral Configuration

| Peripheral | Pins | Function |
|------------|------|----------|
| USART1 | PA9 (TX), PA10 (RX) | Console (115200 baud) |
| CAN1 | PB8 (RX), PB9 (TX) | CAN bus (500 kbps, AF9) |
| GPIO | PA15 | STAT LED |

### 4.3 Flash Runners

Three flash runners are configured: DFU-util (default, USB bootloader), STM32CubeProgrammer (via SWD), and J-Link (via SWD).

---

## 5. Application Architecture

### 5.1 Overview

The PoC application (`app/`) uses a Kconfig choice to select exactly one test mode at build time. CSP initialization is conditionally compiled (only for T2-T5).

### 5.2 CSP Configuration

| Parameter | Value |
|-----------|-------|
| Node addresses | 2 (Node A), 3 (Node B) |

> **Note:** Addresses 2 and 3 are for PoC validation only. The operational 4-node system uses the allocation defined in BAC-FSW-TN-001 Appendix B: 1 = OBC, 2 = EPS, 3 = MCU-1, 4 = MCU-2.

| CAN interface | `csp_can_open_and_add_interface()` (Zephyr driver) |
| Router | Dedicated thread (priority 5, 1024-byte stack) |
| CSP port 8 | Heartbeat service |
| CSP port 11 | Housekeeping service |

### 5.3 Services

**Heartbeat (CSP port 8)**

- TX thread broadcasts at configurable interval (default 500 ms)
- 11-byte packed payload: `node_state` (u8), `error_count` (u16), `uptime_ms` (u32), `seq` (u32)
- RX thread monitors peer heartbeats, detects gaps after configurable miss threshold (default 3 = 1.5 s)
- Loss callback for FDIR integration

**Housekeeping (CSP port 11)**

- Request/response cycle matching SDD-001 MCU HK parameters
- 64-byte packed payload (forces CSP fragmentation over CAN)
- Mock sensor data for PoC validation (MCU temp, GNSS, IMU, bus V/I, FRAM, RTC)

---

## 6. Test Procedures

### 6.1 T1 — Raw CAN TX/RX

**Objective:** Validate CAN bus connectivity at 500 kbps using Zephyr CAN API directly (no CSP overhead).

**Procedure:**

1. Build and flash Node A (server):
   ```bash
   west build -b micromod_stm32f405 app -- \
     -DOVERLAY_CONFIG="node_a.conf" -DCONFIG_BAC_TEST_T1=y
   west flash
   ```
2. Build and flash Node B (client):
   ```bash
   west build -b micromod_stm32f405 app -- \
     -DOVERLAY_CONFIG="node_b.conf" -DCONFIG_BAC_TEST_T1=y
   west flash
   ```
3. Node A (server) adds an RX filter and waits for frames.
4. Node B (client) transmits 100 CAN frames with sequence numbers at 100 ms intervals.
5. Node A logs each received frame and reports final count.

**Success criteria:** 100/100 frames received without error.

### 6.2 T2 — CSP Ping

**Objective:** Validate CSP transport over CAN using the built-in ping service.

**Procedure:**

1. Build and flash Node A (server):
   ```bash
   west build -b micromod_stm32f405 app -- \
     -DOVERLAY_CONFIG="node_a.conf" -DCONFIG_BAC_TEST_T2=y
   west flash
   ```
2. Build and flash Node B (client):
   ```bash
   west build -b micromod_stm32f405 app -- \
     -DOVERLAY_CONFIG="node_b.conf" -DCONFIG_BAC_TEST_T2=y
   west flash
   ```
3. Node A binds to all ports and runs `csp_service_handler()` for built-in services.
4. Node B sends 10 pings via `csp_ping()` with 1 s timeout, logging round-trip time.

**Success criteria:** 10/10 pings return valid RTT, all below 50 ms.

### 6.3 T3 — Heartbeat 2 Hz / 10 min

**Objective:** Validate continuous heartbeat supervision over an extended window.

**Procedure:**

1. Build and flash both nodes with T3 config (use `node_a.conf` / `node_b.conf`):
   ```bash
   west build -b micromod_stm32f405 app -- \
     -DOVERLAY_CONFIG="node_a.conf" -DCONFIG_BAC_TEST_T3=y
   west flash  # Flash Node A

   west build -b micromod_stm32f405 app -- \
     -DOVERLAY_CONFIG="node_b.conf" -DCONFIG_BAC_TEST_T3=y
   west flash  # Flash Node B
   ```
2. Both nodes start heartbeat TX and RX threads.
3. Test runs for 10 minutes, reporting status every 60 seconds.
4. Sequence gaps are detected and counted.

**Success criteria:** Heartbeat counter increments without gaps over 10 minutes.

### 6.4 T4 — Fragmented HK (64-byte)

**Objective:** Validate CSP fragmentation (CFP) with a multi-frame housekeeping transfer.

**Procedure:**

1. Build and flash Node A as HK server, Node B as client (use respective overlays with `-DCONFIG_BAC_TEST_T4=y`).
2. Node A listens on CSP port 11, responds to HK requests with mock data.
3. Node B sends 5 HK requests at 2 s intervals.
4. Each received response is compared byte-by-byte against a locally generated expected packet.

**Success criteria:** All 5 requests return 64-byte packets with byte-level match.

### 6.5 T5 — Bus Error Recovery

**Objective:** Validate CAN bus error recovery after physical disconnect/reconnect.

**Procedure:**

1. Build and flash both nodes with T5 config.
2. Both nodes start heartbeat TX/RX and HK services.
3. Monitor CAN state via `can_get_state()` for 5 minutes.
4. During the test, **manually disconnect** and **reconnect** the CAN bus.
5. Monitor error counters (TX_ERR, RX_ERR) and CAN state transitions.
6. On BUS_OFF, the firmware calls `can_recover()` with a 2 s timeout.

**Success criteria:** Communication resumes within heartbeat timeout (1.5 s) after reconnect.

### 6.6 T6 — CAN Pair Failover (Deferred)

**Status:** Deferred — requires bacBus v4r1 hardware with dual ATA6571 transceivers per node (CAN1 + CAN2 on STM32F405).

The test stub logs a warning and exits. Implementation will follow when MCU carrier boards with dual CAN are available.

---

## 7. Monitoring and Verification

### 7.1 Serial Console

Connect to each node's serial console at 115200 baud:

```bash
# Linux
picocom -b 115200 /dev/ttyACM0   # Node A
picocom -b 115200 /dev/ttyACM1   # Node B
```

All tests produce structured log output with PASS/FAIL results.

### 7.2 Expected Results Summary

| Test | Success Criteria | Measurement |
|------|-----------------|-------------|
| T1 | 100/100 frames received | Frame count in UART log |
| T2 | 10/10 pings, RTT < 50 ms | RTT values in UART log |
| T3 | 10 min, 0 sequence gaps | Gap counter in UART log |
| T4 | 5/5 requests, byte-level match | Byte comparison in UART log |
| T5 | Resume within 1.5 s | CAN state transitions in UART log |
| T6 | Deferred | — |

### 7.3 Build Verification

All test configurations have been verified to compile successfully:

| Test | Flash Usage | RAM Usage |
|------|-------------|-----------|
| T1 | 52.8 KB (5.0%) | 21.1 KB (16.1%) |
| T2 | 53.8 KB (5.1%) | 22.3 KB (17.0%) |
| T3 | 55.8 KB (5.3%) | 23.5 KB (17.9%) |
| T4 | 53.8 KB (5.1%) | 22.8 KB (17.4%) |
| T5 | 57.0 KB (5.4%) | 25.2 KB (19.2%) |
| T6 | 52.5 KB (5.0%) | 21.1 KB (16.1%) |

Target: STM32F405RGT6 — 1 MB Flash, 128 KB SRAM, 64 KB CCM.

---

## Appendix A — File Structure

```
flight-segment/
├── west.yml                              # West manifest (Zephyr v3.7.1 + libcsp)
├── zephyr/
│   └── module.yml                        # Registers boards/ as custom board root
├── boards/
│   └── sparkfun/
│       └── micromod_stm32f405/           # Custom board definition
│           ├── board.yml
│           ├── board.cmake
│           ├── Kconfig.micromod_stm32f405
│           ├── Kconfig.defconfig
│           ├── micromod_stm32f405_defconfig
│           ├── micromod_stm32f405.dts
│           └── micromod_stm32f405-pinctrl.dtsi
├── app/                                  # PoC application
│   ├── CMakeLists.txt
│   ├── Kconfig
│   ├── prj.conf
│   ├── node_a.conf
│   ├── node_b.conf
│   └── src/
│       ├── main.c
│       ├── csp_setup.c/.h
│       ├── test_t1_can_raw.c/.h
│       ├── test_t2_csp_ping.c/.h
│       ├── test_t3_heartbeat.c/.h
│       ├── test_t4_fragmented.c/.h
│       ├── test_t5_bus_error.c/.h
│       ├── test_t6_failover.c/.h
│       └── services/
│           ├── heartbeat.c/.h
│           └── hk.c/.h
└── docs/
    ├── BAC-FSW-SDD-001.md
    ├── BAC-FSW-TN-001.md
    ├── BAC-FSW-TP-001.md                # This document
    └── BAC-FSW-QA-001.md                # Code quality and static analysis guide
```

---

## Appendix B — Kconfig Reference

### Test Selection

| Symbol | Description |
|--------|-------------|
| `BAC_TEST_T1` | T1: Raw CAN TX/RX |
| `BAC_TEST_T2` | T2: CSP Ping (requires LIBCSP) |
| `BAC_TEST_T3` | T3: Heartbeat (requires LIBCSP) |
| `BAC_TEST_T4` | T4: Fragmented HK (requires LIBCSP) |
| `BAC_TEST_T5` | T5: Bus Error Recovery (requires LIBCSP, selects CAN_MANUAL_RECOVERY_MODE) |
| `BAC_TEST_T6` | T6: CAN Failover (deferred stub) |

### Node Configuration

| Symbol | Type | Default | Range | Description |
|--------|------|---------|-------|-------------|
| `BAC_NODE_ADDRESS` | int | 2 | 1-30 | CSP node address |
| `BAC_PEER_ADDRESS` | int | 3 | 1-30 | CSP peer address |
| `BAC_NODE_ROLE_SERVER` | bool | y | — | Server (listener) role |
| `BAC_HEARTBEAT_INTERVAL_MS` | int | 500 | 100-5000 | Heartbeat interval (ms) |
| `BAC_HEARTBEAT_MISS_THRESHOLD` | int | 3 | 1-10 | Consecutive misses before loss |

---

## Appendix C — Revision History

| Version | Date | Author | Changes |
|---------|------|--------|---------|
| 0.1.0 | 2026-02-28 | BAC Contributors | Initial draft — PoC test procedures, hardware setup, build instructions |
