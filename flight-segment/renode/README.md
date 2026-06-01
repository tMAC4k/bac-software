# Renode — MCU Simulation

Renode platform, scripts, and automated tests for simulating the BAC CubeSat
MCU nodes (STM32F405) without physical hardware.

## Status

**In Progress** — Zephyr boots correctly in Renode.  CAN frames transit the
virtual bus and pass through the bxCAN filter, but the CAN RX interrupt does
not reach the firmware callback.  Investigation ongoing.

| Milestone | Status |
|-----------|--------|
| Zephyr boots in Renode | Done |
| Binary patch bypasses bxCAN init handshake | Done |
| CSP filter conflict fixed (T1 only) | Done |
| Robot Framework test harness | Done (keywords, testerId pattern) |
| Headless dual-node simulation | Done (dual-node-headless.resc) |
| CAN RX interrupt delivery | **Investigating** |
| T1 Raw CAN TX/RX passes | Blocked on RX interrupt |
| T2–T5 tests pass | Blocked on T1 |

## Documentation

| Document | ID | Description |
|----------|----|-------------|
| [PoC Test Procedure](../docs/BAC-FSW-TP-001.md) | BAC-FSW-TP-001 | Test definitions (T1–T5) that the Robot Framework tests validate |

## Quick Start

### Prerequisites

- Renode >= 1.15 (portable Linux package at `~/.local/renode/`)
- Zephyr SDK 0.17.x, west
- Robot Framework 6.1 (required by Renode 1.15.3; version 7.x is incompatible)

### Build firmware

```bash
# From bac-software/ root
west build -b micromod_stm32f405 flight-segment/app \
    -d flight-segment/app/build_node_a \
    -- -DOVERLAY_CONFIG=node_a.conf -DPython3_EXECUTABLE=$(which python3.11)
west build -b micromod_stm32f405 flight-segment/app \
    -d flight-segment/app/build_node_b \
    -- -DOVERLAY_CONFIG=node_b.conf -DPython3_EXECUTABLE=$(which python3.11)
```

### Interactive simulation (headless, 3 terminals)

```bash
# Terminal 1 — Renode (stays running with interactive monitor)
cd flight-segment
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
cd flight-segment
renode renode/scripts/dual-node.resc
# (monitor) start
```

### EPS Main Board bring-up

```bash
# From bac-software/ root, build the EPS node app
west build -b eps_stm32f405 flight-segment/app \
    -d flight-segment/app/build_eps_node \
    -- -DOVERLAY_CONFIG=eps_node.conf -DPython3_EXECUTABLE=$(which python3.11)

# Launch the EPS single-node simulation (uart4 = J803 debug console)
cd flight-segment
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
pip install robotframework==6.1
renode-test renode/tests/t1_can_raw.robot
```

## Directory Layout

```
renode/
├── README.md
├── platforms/
│   ├── micromod_stm32f405.repl       Extends stm32f4.repl (CCM RAM, Cortex-M4F, 168 MHz)
│   └── eps_stm32f405.repl            Extends stm32f4.repl (CCM RAM, Cortex-M4F, 72 MHz)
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
| `canfix` | Force-configure CAN filter (pass-all) and enable RX interrupt |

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

Tests use Robot Framework and the `renode-test` runner.  Each test creates two
machines, patches the bxCAN init function (see below), connects them via a
CANHub, and validates UART output patterns from the firmware.

### Robot Framework notes

- **Version**: Renode 1.15.3 requires `robotframework==6.1` (version 7.x breaks
  the remote keyword library listener).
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

## Workarounds

### Binary Patching: bxCAN Init Handshake

Renode's STMCAN model does not implement the MCR.INRQ → MSR.INAK handshake.
The Zephyr `can_stm32_bxcan` driver writes MCR.INRQ=1 and polls MSR.INAK —
Renode never sets INAK, so the driver times out.

**Workaround**: Patch `can_stm32_enter_init_mode()` in the loaded ELF to
immediately return 0 (`movs r0, #0; bx lr` = `0x47702000`):

```
sysbus WriteDoubleWord <addr> 0x47702000
```

The patch address changes on every firmware rebuild.  Find it with:

```bash
arm-zephyr-eabi-nm app/build_node_a/zephyr/zephyr.elf | grep enter_init
arm-zephyr-eabi-nm app/build_node_b/zephyr/zephyr.elf | grep enter_init
```

Current addresses (after CSP filter fix rebuild):

| Node | Address |
|------|---------|
| Node A (server) | `0x08002a14` |
| Node B (client) | `0x08002a38` |

These addresses are set as defaults in the `.resc` scripts and `.robot` test
files via `$patch_addr_a` / `$patch_addr_b` variables.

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

## Current Investigation: CAN RX Interrupt

CAN frames arrive at the STMCAN model and pass the filter (Renode logs
`Message received RIR=20000000`), but the firmware's RX callback is never
invoked (reports `received 0/100 frames`).

Possible causes under investigation:

1. **CAN_IER.FMPIE0 not set** — The FIFO 0 message pending interrupt may not
   be enabled if the init flow was disrupted by the binary patch.
2. **NVIC IRQ 20 not firing** — The STMCAN model may not correctly assert the
   CAN1_RX0 interrupt line after enqueuing a message.
3. **Filter match index mismatch** — The FMI field in CAN_RDTR may not match
   the driver's internal filter ID mapping.

Use the `candiag` macro in headless mode to inspect register state.

## Limitations

### Partially resolved: bxCAN initialization

The binary patching workaround bypasses the INRQ/INAK handshake.  CAN frames
now transit the virtual bus and pass filters.  The remaining issue is interrupt
delivery (see above).

**Tracking**:
- Renode issue [#643](https://github.com/renode/renode/issues/643) — STM32F103 CAN
- Renode issue [#660](https://github.com/renode/renode/issues/660) — FDCAN CCCR_INIT

**Possible upstream fixes** (future work):
1. Contribute STMCAN INRQ/INAK fix to Renode upstream
2. Create a custom C# peripheral wrapper
3. Use Renode's Python peripheral API to replace STMCAN

### Other limitations

- Not cycle-accurate — functional emulation only
- CAN error injection (BUS_OFF) depends on STMCAN model completeness
- Virtual time != wall clock — ~10-15x slower (16 s virtual ≈ 200 s wall)
- SocketCAN bridge requires Linux `vcan` kernel module (not available in stock WSL2)
- picolibc module required (`CONFIG_PICOLIBC_USE_MODULE=y`) due to SDK 0.17.0 missing `struct itimerspec`
- WSL2 NTFS (drvfs) file stability — files on `/mnt/` may occasionally disappear; prefer native Linux filesystem for scripts
