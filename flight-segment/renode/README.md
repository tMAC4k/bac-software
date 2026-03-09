# Renode — MCU Simulation

Renode platform, scripts, and automated tests for simulating the BAC CubeSat
MCU nodes (STM32F405) without physical hardware.

## Status

**Blocked** — Zephyr boots correctly in Renode, but CAN communication fails
due to Renode's incomplete bxCAN (STMCAN) initialization model.  See
[Limitations](#limitations) for details and tracking issues.

## Documentation

| Document | ID | Description |
|----------|----|-------------|
| [PoC Test Procedure](../docs/BAC-FSW-TP-001.md) | BAC-FSW-TP-001 | Test definitions (T1–T5) that the Robot Framework tests validate |

## Quick Start

```bash
# Prerequisites: Renode >= 1.15, west, Zephyr SDK 0.17.x

# Build firmware for both nodes (from bac-software/ root)
west build -b micromod_stm32f405 flight-segment/app \
    -d flight-segment/app/build_node_a \
    -- -DOVERLAY_CONFIG=node_a.conf -DPython3_EXECUTABLE=$(which python3.11)
west build -b micromod_stm32f405 flight-segment/app \
    -d flight-segment/app/build_node_b \
    -- -DOVERLAY_CONFIG=node_b.conf -DPython3_EXECUTABLE=$(which python3.11)

# Run dual-node CAN simulation (from flight-segment/)
cd flight-segment
renode renode/scripts/dual-node.resc
(monitor) start

# Run automated tests
pip install robotframework
renode-test renode/tests/t1_can_raw.robot
```

## Directory Layout

```
renode/
├── README.md
├── platforms/
│   └── micromod_stm32f405.repl       Extends stm32f4.repl (CCM RAM, Cortex-M4F, 168 MHz)
├── scripts/
│   ├── single-node.resc              1 MCU — debug and unit testing
│   ├── dual-node.resc                2 MCUs via virtual CAN bus (PoC T1–T5)
│   └── dual-node-socketcan.resc      2 MCUs + SocketCAN bridge to host
├── tests/
│   ├── t1_can_raw.robot              T1: Raw CAN TX/RX (100 frames)
│   ├── t2_csp_ping.robot             T2: CSP Ping (10 exchanges)
│   ├── t3_heartbeat.robot            T3: Heartbeat 2 Hz
│   ├── t4_fragmented.robot           T4: Fragmented HK 64B
│   └── t5_bus_error.robot            T5: Bus Error Recovery
└── tools/
    └── setup-vcan.sh                 Create vcan0 interface on host Linux
```

## Simulation Modes

| Script | Nodes | CAN | Use case |
|--------|-------|-----|----------|
| `single-node.resc` | 1 | No | Debug, unit tests, GDB attach |
| `dual-node.resc` | 2 | CANHub | PoC tests T1–T5 (no host integration) |
| `dual-node-socketcan.resc` | 2 | CANHub + vcan0 | SBC integration, Wireshark monitoring |

## Platform

The `micromod_stm32f405.repl` extends Renode's official `stm32f4.repl` with
STM32F405-specific overrides:

| Override | Value | Notes |
|----------|-------|-------|
| CPU | `cortex-m4f` | F405 has hardware FPU |
| Systick | 168 MHz | Default stm32f4.repl uses 72 MHz |
| Flash | 1 MB | F405 has 1 MB (default is 2 MB) |
| SRAM | 128 KB | F405 has 128 KB (default is 256 KB) |
| CCM RAM | 64 KB @ 0x10000000 | Not in default stm32f4.repl |

Peripherals inherited from stm32f4.repl: CAN1, CAN2, USART1-3, UART4-5,
SPI1-3, I2C1-3, DMA1-2, GPIO A-F, RTC, RCC, IWDG, RNG, EXTI, timers.

## Automated Tests

| Test | Description | Timeout |
|------|-------------|---------|
| `t1_can_raw.robot` | Raw CAN TX/RX — 100 frames between 2 nodes | 120 s |
| `t2_csp_ping.robot` | CSP ping — 10 request/reply exchanges | 120 s |
| `t3_heartbeat.robot` | Heartbeat 2 Hz — validates 20+ exchanges | 300 s |
| `t4_fragmented.robot` | Fragmented HK — 64-byte CSP packets over CAN | 120 s |
| `t5_bus_error.robot` | Bus error recovery — CAN error state monitoring | 300 s |

Tests validate UART output patterns from the firmware (e.g., `T1 PASS`).

## Limitations

### Blocker: bxCAN Initialization (STMCAN)

Renode's STMCAN peripheral model does not implement the bxCAN initialization
handshake (MCR.INRQ → MSR.INAK).  The Zephyr `can_stm32_bxcan` driver writes
MCR.INRQ=1 to enter init mode and polls MSR.INAK — Renode never sets INAK,
so the driver times out with `Failed to enter init mode`.

**Impact**: All CAN-dependent functionality fails (T1–T5 tests, CSP, libcsp).
Zephyr itself boots correctly and non-CAN peripherals work.

**Tracking**:
- Renode issue [#643](https://github.com/renode/renode/issues/643) — STM32F103 CAN
- Renode issue [#660](https://github.com/renode/renode/issues/660) — FDCAN CCCR_INIT

**Possible fixes** (future work):
1. Contribute STMCAN INRQ/INAK fix to Renode upstream
2. Create a custom C# peripheral wrapper
3. Use Renode's Python peripheral API to replace STMCAN

### Other limitations

- Not cycle-accurate — functional emulation only
- CAN error injection (BUS_OFF) depends on STMCAN model completeness
- Virtual time != wall clock — external tools may need adjusted timeouts
- SocketCAN bridge requires Linux `vcan` kernel module (not available in stock WSL2)
- picolibc module required (`CONFIG_PICOLIBC_USE_MODULE=y`) due to SDK 0.17.0 missing `struct itimerspec`
