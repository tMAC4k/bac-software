# Renode — MCU Simulation

Renode platform, scripts, and automated tests for simulating the BAC CubeSat
MCU nodes (STM32F405) without physical hardware.

## Status

**Functional** — Zephyr boots correctly in Renode and the repository-local
`BacStmCan` compatibility wrapper supports bxCAN initialization and receive
callback dispatch without patching firmware binaries.

| Milestone | Status |
|-----------|--------|
| Zephyr boots in Renode | Done |
| bxCAN initialization handshake | Done (`BacStmCan`) |
| CAN filter callback dispatch | Done (`BacStmCan`) |
| CSP filter conflict fixed (T1 only) | Done |
| Robot Framework test harness | Done (keywords, testerId pattern) |
| Headless dual-node simulation | Done (dual-node-headless.resc) |
| CAN RX interrupt delivery | Done |
| T1 Raw CAN TX/RX | Passing |
| T2–T5 CSP/CAN tests | Passing |

## Documentation

| Document | ID | Description |
|----------|----|-------------|
| [PoC Test Procedure](../docs/BAC-FSW-TP-001.md) | BAC-FSW-TP-001 | Test definitions (T1–T5) that the Robot Framework tests validate |

## Quick Start

### Prerequisites

- Renode 1.16.1 (validated version; `renode` and `renode-test` on `PATH`)
- Zephyr SDK 0.17.x, west
- Python dependencies from Renode's `tests/requirements.txt`

### Build firmware

```bash
# From bac-software/ root
west build -b micromod_stm32f405 small-node/app \
    -d small-node/app/build_node_a \
    -- -DOVERLAY_CONFIG=node_a.conf -DPython3_EXECUTABLE=$(command -v python3)
west build -b micromod_stm32f405 small-node/app \
    -d small-node/app/build_node_b \
    -- -DOVERLAY_CONFIG=node_b.conf -DPython3_EXECUTABLE=$(command -v python3)
```

T2–T5 select their test mode through role-specific overlay files. The helper
below builds every image expected by the Robot suites:

```bash
build_renode_role() {
    west build -p always -b micromod_stm32f405 small-node/app \
        -d "small-node/app/$1" -- \
        -DOVERLAY_CONFIG="$2" \
        -DPython3_EXECUTABLE="$(command -v python3)"
}

build_renode_role build_t2_a weact_t2_server.conf
build_renode_role build_t2_b weact_t2_client.conf
build_renode_role build_t3_a weact_t3_a.conf
build_renode_role build_t3_b weact_t3_b.conf
build_renode_role build_t4_a weact_t4_server.conf
build_renode_role build_t4_b weact_t4_client.conf
build_renode_role build_t5_a weact_t5_a.conf
build_renode_role build_t5_b weact_t5_b.conf
```

### Interactive simulation (headless, 3 terminals)

```bash
# Terminal 1 — Renode (stays running with interactive monitor)
cd small-node
~/.local/renode/renode --console --disable-xwt --plain \
    renode/scripts/dual-node-headless.resc
# Type 'start' in the Renode monitor

# Terminal 2 — MCU-1 UART (server, Node A)
nc localhost 3457

# Terminal 3 — MCU-2 UART (client, Node B)
nc localhost 3458
```

The simulation takes ~3–4 minutes wall time for 16 virtual seconds.

### GUI simulation

```bash
cd small-node
renode renode/scripts/dual-node.resc
# (monitor) start
```

### EPS Main Board bring-up

```bash
# From bac-software/ root, build the EPS node app
west build -b eps_stm32f405 small-node/app \
    -d small-node/app/build_eps_node \
    -- -DOVERLAY_CONFIG=eps_node.conf -DPython3_EXECUTABLE=$(which python3.11)

# Launch the EPS single-node simulation (uart4 = J803 debug console)
cd small-node
renode renode/scripts/single-node-eps.resc
# (monitor) start
```

The simulation does not model the off-board sensors (TMP1075, INA219 x3,
ADS1113), so the firmware will report `-ENODEV` and fall back to the
placeholder values from `bac_hk_fill`. CSP and CAN1 init still run; the
rail-health monitor reads the PGOOD inputs at their Renode default
level (low), which exercises the PGOOD-loss FDIR path once on first
poll and then leaves `EPS_OK` low / LED in `SAFE` (fast blink). For a
nominal trace the PGOOD pins can be forced high in the Renode monitor
with `sysbus.gpioPortC WritePin 1 true; sysbus.gpioPortC WritePin 2 true`
before `start`.

### Automated tests

```bash
cd small-node
renode-test renode/tests/t1_can_raw.robot
renode-test renode/tests/t2_csp_ping.robot
renode-test renode/tests/t3_heartbeat.robot
renode-test renode/tests/t4_fragmented.robot
renode-test renode/tests/t5_bus_error.robot
```

## Directory Layout

```
renode/
├── README.md
├── peripherals/
│   └── BacStmCan.cs                   Repository-local STMCAN compatibility wrapper
├── platforms/
│   ├── micromod_stm32f405.repl       Extends stm32f4.repl (CCM RAM, Cortex-M4F, 168 MHz)
│   ├── eps_stm32f405.repl            Extends stm32f4.repl (CCM RAM, Cortex-M4F, 72 MHz)
│   └── bac_stmcan.repl               Replaces CAN1 with BacStmCan
├── scripts/
│   ├── single-node.resc              1 MCU (MicroMod) — debug and unit testing
│   ├── single-node-eps.resc          1 MCU (EPS Main Board v2r3) — EPS node app
│   ├── dual-node.resc                2 MCUs via virtual CAN bus (GUI mode)
│   ├── dual-node-headless.resc       2 MCUs headless — UART via TCP sockets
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

| Script | Nodes | CAN | UART | Use case |
|--------|-------|-----|------|----------|
| `single-node.resc` | 1 (MicroMod, 168 MHz) | No | GUI (usart1) | Debug, unit tests, GDB attach |
| `single-node-eps.resc` | 1 (EPS, 72 MHz) | No (libcsp+can1 init still runs) | GUI (uart4 J803) | EPS node app boot, sensor bring-up |
| `dual-node.resc` | 2 (MicroMod) | CANHub | GUI (showAnalyzer) | PoC tests T1–T5 with GUI |
| `dual-node-headless.resc` | 2 (MicroMod) | CANHub | TCP sockets (3457/3458) | Headless CI/WSL testing |
| `dual-node-socketcan.resc` | 2 (MicroMod) | CANHub + vcan0 | GUI | SBC integration, Wireshark |

### Headless mode

The headless script uses `--console --disable-xwt --plain` to run Renode
without a GUI.  UART output is available via TCP sockets (`nc localhost 3457`
for MCU-1, `nc localhost 3458` for MCU-2).  CAN debug logs appear in the Renode
console (Terminal 1).

Diagnostic macros are available in the Renode monitor:

| Macro | Description |
|-------|-------------|
| `candiag` | Pause and dump CAN registers (IER, FA1R, RF0R, filter banks) |

## Platforms

Two platform descriptions live in `platforms/`, both extending Renode's
official `stm32f4.repl` with STM32F405-specific overrides. They differ
only on the systick frequency, which mirrors the per-board DTS clock
configuration.

### `micromod_stm32f405.repl` (and shared with `stm32f405_core`)

Dev-kit class boards used during the PoC validation (T1–T5). Same
silicon (F405RGT6), 168 MHz SYSCLK.

| Override | Value | Notes |
|----------|-------|-------|
| CPU | `cortex-m4f` | F405 has hardware FPU |
| Systick | 168 MHz | Default stm32f4.repl uses 72 MHz |
| Flash | 1 MB | F405 has 1 MB (default is 2 MB) |
| SRAM | 128 KB | F405 has 128 KB (default is 256 KB) |
| CCM RAM | 64 KB @ 0x10000000 | Not in default stm32f4.repl |

### `eps_stm32f405.repl`

EPS Main Board v2r3 production target. Same silicon family (F405RGT7
vs RGT6, functionally compatible). The platform definition matches
the dev-kit overrides except for the systick frequency, which follows
the EPS DTS clock config (HSE 20 MHz → PLL → 72 MHz SYSCLK, traded for
lower dynamic power and reduced thermal load on the EPS board).

| Override | Value | Notes |
|----------|-------|-------|
| CPU | `cortex-m4f` | F405 has hardware FPU |
| Systick | 72 MHz | EPS DTS clock target (div-m=10, mul-n=72, div-p=2) |
| Flash | 1 MB | F405 has 1 MB |
| SRAM | 128 KB | F405 has 128 KB |
| CCM RAM | 64 KB @ 0x10000000 | Not in default stm32f4.repl |

External devices on the EPS board (TMP1075, INA219 x3, ADS1113,
TCAN334G x2, TPS3813K33 watchdog, TPS1HB08 load switch) are not
modelled in the .repl — they are off-chip peripherals reached through
the STM32 I2C / CAN / GPIO controllers that the upstream stm32f4.repl
already provides. The simulation boots fine; sensor reads return errors
which the firmware's `-ENODEV` fallbacks tolerate.

### Peripherals inherited from `stm32f4.repl`

CAN1, CAN2, USART1-3, UART4-5, SPI1-3, I2C1-3, DMA1-2, GPIO A-F, RTC,
RCC, IWDG, RNG, EXTI, timers.

## Automated Tests

| Test | Description | Timeout |
|------|-------------|---------|
| `t1_can_raw.robot` | Raw CAN TX/RX — 100 frames between 2 nodes | 300 s |
| `t2_csp_ping.robot` | CSP ping — 10 request/reply exchanges | 300 s |
| `t3_heartbeat.robot` | Heartbeat 2 Hz — validates 20+ exchanges | 300 s |
| `t4_fragmented.robot` | Fragmented HK — 64-byte CSP packets over CAN | 300 s |
| `t5_bus_error.robot` | Bus error recovery — CAN error state monitoring | 300 s |

Tests use Robot Framework and the `renode-test` runner. Each test creates two
machines with `BacStmCan`, connects them through a CANHub, and validates UART
output from unmodified Zephyr firmware.

### Robot Framework notes

- **Version**: the suite is validated with Renode 1.16.1 and the Python
  dependencies shipped in its `tests/requirements.txt`.
- **Keywords**: Test files define a `Setup Simulation` keyword for machine
  creation; the suite-level `Setup` comes from `renode-keywords.robot` (injected
  by `renode-test`) and starts the Renode remote server.
- **Terminal Tester**: Use `testerId=` (not `machine=`) with `Wait For Line On
  Uart`.  The tester ID is captured from `Create Terminal Tester`:
  ```robot
  ${mcu1_uart}=  Create Terminal Tester  sysbus.usart1  machine=mcu1  timeout=180
  Set Suite Variable  ${MCU1}  ${mcu1_uart}
  Wait For Line On Uart  T1 PASS  testerId=${MCU1}
  ```

## Renode bxCAN compatibility wrapper

The simulation loads `peripherals/BacStmCan.cs` and replaces the CAN1 instance
from Renode's STM32F4 platform with `platforms/bac_stmcan.repl`. This keeps the
workaround entirely in the simulation and runs the same ELF that is flashed to
hardware.

The wrapper addresses two STMCAN/Zephyr integration differences:

1. STM32 bxCAN resets with `MCR.SLEEP` set. Zephyr requests initialization
   before clearing sleep, while Renode 1.16.1 only acknowledges `MCR.INRQ` when
   sleep is already clear. The wrapper clears `MCR.SLEEP` on that write before
   delegating to STMCAN.
2. STMCAN generates `RDTR` before filter evaluation assigns
   `FilterMatchIndex`. Zephyr uses the RDTR filter-match index to locate the RX
   callback. The wrapper regenerates RDTR after a successful filter match.

No firmware function addresses, forced CAN register values, or test-specific
binary patches are required.

### CSP Filter Conflict (T1 only)

In Renode, the STMCAN model delivers each CAN frame to **one** filter callback
only.  If CSP is initialized before T1, CSP's catch-all CAN filter intercepts
Standard ID frames intended for T1's filter, discarding them ("discarding
Standard ID frame").

**Fix**: Skip CSP initialization when T1 is selected (in `app/src/main.c`):

```c
#if defined(CONFIG_LIBCSP) && !defined(CONFIG_BAC_TEST_T1)
```

This is safe for real hardware — T1 does not use CSP, and on real bxCAN multiple
filters coexist independently.  T2–T5 still initialize CSP normally.

## Limitations

- Not cycle-accurate — functional emulation only
- CAN error injection (BUS_OFF) depends on STMCAN model completeness
- Virtual time != wall clock — ~10-15x slower (16 s virtual ≈ 200 s wall)
- SocketCAN bridge requires Linux `vcan` kernel module (not available in stock WSL2)
- picolibc module required (`CONFIG_PICOLIBC_USE_MODULE=y`) due to SDK 0.17.0 missing `struct itimerspec`
- WSL2 NTFS (drvfs) file stability — files on `/mnt/` may occasionally disappear; prefer native Linux filesystem for scripts
