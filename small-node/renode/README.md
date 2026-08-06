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
| Robot Framework test harness | Done (keywords, testerId pattern) |
| Headless dual-node simulation | Done (dual-node-headless.resc) |
| CAN RX interrupt delivery | Done |
| T1 Raw CAN TX/RX | Passing |
| T2–T5 CSP/CAN tests | Passing |
| F' + MCU-1 + MCU-2 + EPS command/ack | **Done (T6 integration)** |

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
# From bac-software/ root; builds all ten T1-T5 role images plus EPS.
small-node/renode/tools/build-renode-images.sh
```

### Interactive simulation (headless, 3 terminals)

```bash
# Terminal 1 — Renode (stays running with interactive monitor)
cd small-node
renode --console --disable-xwt --plain \
    renode/scripts/dual-node-headless.resc
# Type 'start' in the Renode monitor

# Terminal 2 — MCU-1 UART (server, Node A)
nc localhost 3457

# Terminal 3 — MCU-2 UART (client, Node B)
nc localhost 3458
```

On the current Linux development machine, the automated T1 run takes about
15 seconds wall time. Interactive timing depends on logging and host load.

### GUI simulation

```bash
cd small-node
renode renode/scripts/dual-node.resc
# (monitor) start
```

### GUI simulation over VS Code Remote SSH

For a headless Linux host, the repository can run Renode in a private virtual
Xorg desktop and expose that desktop through noVNC. The VNC and HTTP listeners
bind to loopback only; VS Code forwards the web port through the authenticated
SSH connection.

From the repository root:

```bash
# First start installs user-local GUI dependencies without sudo, starts the
# virtual desktop, launches the dual-node simulation, and starts noVNC.
small-node/renode/tools/renode-gui-web.sh start

# Inspect or stop the managed processes.
small-node/renode/tools/renode-gui-web.sh status
small-node/renode/tools/renode-gui-web.sh stop
```

Open the forwarded URL printed by `status`:

```text
http://127.0.0.1:6080/vnc.html?autoconnect=1&resize=scale
```

The workspace marks port 6080 for automatic forwarding and browser opening.
The same commands are available from **Terminal → Run Task** as `Renode GUI:
Start`, `Renode GUI: Status`, and `Renode GUI: Stop`.

To use another Renode script, pass its path to `start` or `restart`:

```bash
small-node/renode/tools/renode-gui-web.sh restart \
    renode/scripts/dual-node-socketcan.resc
```

Runtime logs are stored under `$XDG_RUNTIME_DIR/bac-renode-gui`. The native
dependencies are unpacked under `$XDG_DATA_HOME/bac-renode-gui` (or
`~/.local/share/bac-renode-gui`) and do not modify system packages.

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

### EPS to F Prime integration over SocketCAN

The simulation-specific EPS overlay disables the unmodelled STM32 USB CDC
console and routes logging/shell traffic to UART4. It does not change the
physical-board firmware configuration.

Build the operational EPS image from the repository root:

```bash
export ZEPHYR_SDK_INSTALL_DIR="$HOME/.local/opt/zephyr-sdk-0.17.4"
.venv/bin/west build -p always -b eps_stm32f405 small-node/app \
    -d small-node/app/build_eps_renode -- \
    -DOVERLAY_CONFIG='eps_node.conf;eps_renode.conf' \
    -DDTC_OVERLAY_FILE=eps_renode.overlay \
    -DPython3_EXECUTABLE="$PWD/.venv/bin/python"
```

With `vcan0` up, use three terminals:

```bash
# Terminal 1: native GDS with the native build dictionary
cd large-node/fprime/BacSbc
../fprime-venv/bin/fprime-gds --no-app --gui-addr 127.0.0.1 \
    --dictionary ../build-artifacts/Linux/BacSbc/dict/BacSbcTopologyDictionary.json \
    --communication-selection ip --ip-address 0.0.0.0 --ip-port 50000
```

```bash
# Terminal 2: F Prime SBC process, CSP node 1
large-node/fprime/build-fprime-linux-csp/bin/Linux/BacSbc \
    -a 127.0.0.1 -p 50000 -c vcan0
```

```bash
# Terminal 3: simulated EPS, CSP node 4
cd small-node
renode --console --disable-xwt --plain \
    renode/scripts/eps-fprime-socketcan.resc
```

Open `http://127.0.0.1:5000`. The expected bridge telemetry is
`lastRxNode=4`, `aliveNodes=0x10`, a rising `rxCount`, and updated `epsHk`.
In another terminal, connect `nc localhost 3459`, then type `start` at the
Renode prompt to capture the complete UART4 boot log. CSP tracing is enabled
in this simulation build: `INP` and
`OUT` lines show source/destination nodes and ports, while the service log that
follows shows the decoded command or request. Off-board EPS sensors and PGOOD
inputs are not modelled, so sensor values are placeholders and the EPS will
autonomously enter SAFE mode; CSP heartbeat and HK transport remain live.

### Four-node F Prime integration

MCU-1 (CSP node 2) and MCU-2 (node 3) have minimal operational firmware that
starts the shared heartbeat, housekeeping, command, and SYNC services. Along
with the EPS (node 4), they can be connected to the native F' SBC (node 1) on
one simulated CAN bus.

Build the three firmware images from the repository root:

```bash
.venv/bin/west build -p always -b micromod_stm32f405 small-node/app \
    -d small-node/app/build_mcu1_renode -- \
    -DOVERLAY_CONFIG='mcu1_node.conf;mcu_renode.conf'
.venv/bin/west build -p always -b micromod_stm32f405 small-node/app \
    -d small-node/app/build_mcu2_renode -- \
    -DOVERLAY_CONFIG='mcu2_node.conf;mcu_renode.conf'
.venv/bin/west build -p always -b eps_stm32f405 small-node/app \
    -d small-node/app/build_eps_renode -- \
    -DOVERLAY_CONFIG='eps_node.conf;eps_renode.conf' \
    -DDTC_OVERLAY_FILE=eps_renode.overlay
```

With `vcan0`, GDS, and `BacSbc -c vcan0` running, launch the Renode side:

```bash
cd small-node
renode --console --disable-xwt --plain \
    renode/scripts/four-node-fprime-socketcan.resc
# Type: start
```

The node consoles are available at ports 3457 (MCU-1), 3458 (MCU-2), and
3459 (EPS). `BacSbc.cspBridge.SEND_MCU_CMD` can target `MCU1`, `MCU2`, or
`EPS`; a `NOP` command should produce an `MCU_CMD_ACK` event with status zero.

The T6 Robot test automates those three command paths. It expects the native
GDS and `BacSbc` processes to already be running and owns the Renode machines
for the duration of the test:

```bash
cd small-node
source ../.venv/bin/activate
~/.local/bin/renode-test renode/tests/t6_fprime_four_node.robot
```

For the GUI version, start the entire F' and four-node stack from the
repository root:

```bash
small-node/renode/tools/sbc-four-node-gui.sh start
small-node/renode/tools/sbc-four-node-gui.sh status
```

Open the two forwarded browser interfaces:

- `http://127.0.0.1:5000` for F Prime GDS.
- `http://127.0.0.1:6080/vnc.html?autoconnect=1&resize=scale` for the Renode
  monitor and separate MCU-1, MCU-2, and EPS UART analyzers.

The same controls are available from **Terminal → Run Task** under `SBC Four
Node GUI`. Stop the stack with:

```bash
small-node/renode/tools/sbc-four-node-gui.sh stop
```

#### Combined SBC/EPS GUI over VS Code Remote SSH

The complete integration can also be started as one managed GUI stack. It
provides two SSH-forwarded browser interfaces:

- `http://127.0.0.1:5000` — F Prime GDS for SBC commands, events, and telemetry.
- `http://127.0.0.1:6080/vnc.html?autoconnect=1&resize=scale` — Renode Monitor
  and the simulated EPS UART4 analyzer.

Because `vcan0` is a kernel network interface, create it once after each host
boot (or run the VS Code task `SBC EPS GUI: Setup vcan0 (sudo)`):

```bash
sudo small-node/renode/tools/setup-vcan.sh vcan0
```

Then start, inspect, or stop the complete stack from the repository root:

```bash
small-node/renode/tools/sbc-eps-gui.sh start
small-node/renode/tools/sbc-eps-gui.sh status
small-node/renode/tools/sbc-eps-gui.sh stop
```

The same operations are available under **Terminal → Run Task** as `SBC EPS
GUI: Start`, `SBC EPS GUI: Status`, and `SBC EPS GUI: Stop`. The start command
launches the virtual desktop, F Prime GDS, the native `BacSbc` process (CSP
node 1), and the Renode EPS simulation (CSP node 4). The Renode GUI variant is
`scripts/eps-fprime-socketcan-gui.resc`; it connects CAN1 to `vcan0` while
rendering UART4 in noVNC.

Integration logs are stored under `$XDG_RUNTIME_DIR/bac-sbc-eps-gui`, and the
virtual-desktop logs remain under `$XDG_RUNTIME_DIR/bac-renode-gui`.

### Automated tests

```bash
cd small-node
renode-test renode/tests/t1_can_raw.robot
renode-test renode/tests/t2_csp_ping.robot
renode-test renode/tests/t3_heartbeat.robot
renode-test renode/tests/t4_fragmented.robot
renode-test renode/tests/t5_bus_error.robot
renode-test renode/tests/eps_dual_can_init.robot

# Or run all suites in one Renode test process.
renode-test renode/tests/t[1-5]*.robot renode/tests/eps_dual_can_init.robot
```

## Directory Layout

```
renode/
├── README.md
├── peripherals/
│   └── BacStmCan.cs                   Repository-local STMCAN compatibility wrapper
├── platforms/
│   ├── bac_stmcan.repl               Replaces CAN1 with the compatibility model
│   ├── micromod_stm32f405.repl       Extends stm32f4.repl (CCM RAM, Cortex-M4F, 168 MHz)
│   └── eps_stm32f405.repl            Extends stm32f4.repl (CCM RAM, Cortex-M4F, 72 MHz)
├── scripts/
│   ├── single-node.resc              1 MCU (MicroMod) — debug and unit testing
│   ├── single-node-eps.resc          1 MCU (EPS Main Board v2r3) — EPS node app
│   ├── eps-fprime-socketcan.resc      EPS node 4 ↔ native F Prime node 1 via vcan0
│   ├── eps-fprime-socketcan-gui.resc  Same integration with UART4 GUI analyzer
│   ├── four-node-fprime-socketcan.resc F' node 1 ↔ MCU-1, MCU-2, and EPS
│   ├── four-node-fprime-socketcan-gui.resc Same topology with three GUI analyzers
│   ├── dual-node.resc                2 MCUs via virtual CAN bus (GUI mode)
│   ├── dual-node-headless.resc       2 MCUs headless — UART via TCP sockets
│   └── dual-node-socketcan.resc      2 MCUs + SocketCAN bridge to host
├── tests/
│   ├── t1_can_raw.robot              T1: Raw CAN TX/RX (100 frames)
│   ├── t2_csp_ping.robot             T2: CSP Ping (10 exchanges)
│   ├── t3_heartbeat.robot            T3: Heartbeat 2 Hz
│   ├── t4_fragmented.robot           T4: Fragmented HK 64B
│   ├── t5_bus_error.robot            T5: Bus Error Recovery
│   └── t6_fprime_four_node.robot     F' command/ack with all three MCU nodes
└── tools/
    ├── sbc-four-node-gui.sh          Start F', Renode, and three UART GUI windows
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
| `four-node-fprime-socketcan.resc` | F' + 3 MCUs | CANHub + vcan0 | TCP sockets (3457–3459) | Full command/ack integration |
| `four-node-fprime-socketcan-gui.resc` | F' + 3 MCUs | CANHub + vcan0 | GUI analyzers | Full integration over noVNC |

### Headless mode

The headless script uses `--console --disable-xwt --plain` to run Renode
without a GUI.  UART output is available via TCP sockets (`nc localhost 3457`
for MCU-1, `nc localhost 3458` for MCU-2). Enable peripheral debug logging in
the monitor with `logLevel -1 sysbus.can1` when needed.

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

The simulation loads `peripherals/BacStmCan.cs` and replaces the CAN1 and CAN2
instances from Renode's STM32F4 platform with `platforms/bac_stmcan.repl`.
CAN2 keeps CAN1 as its shared filter-bank master, matching the upstream
platform. This keeps the workaround entirely in the simulation and runs the
same ELF that is flashed to hardware.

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

T4 uses a 5 microsecond global quantum because Renode completes CAN
transmission without modeling physical wire time. The tighter scheduling lets
the receiving CPU drain the three-entry modeled bxCAN FIFO during each
nine-frame CSP/CFP response; this is why T4 takes longer in wall-clock time.

Related upstream model discussions include
[renode/renode#643](https://github.com/renode/renode/issues/643) and
[renode/renode#660](https://github.com/renode/renode/issues/660). The local
wrapper can be removed once upstream STMCAN handles both compatibility cases.

## Limitations
- Not cycle-accurate — functional emulation only
- CAN error injection (BUS_OFF) depends on STMCAN model completeness
- Virtual time != wall clock; performance depends on logging and host load
- SocketCAN bridge requires Linux `vcan` kernel module (not available in stock WSL2)
- picolibc module required (`CONFIG_PICOLIBC_USE_MODULE=y`) due to SDK 0.17.0 missing `struct itimerspec`
- WSL2 NTFS (drvfs) file stability — files on `/mnt/` may occasionally disappear; prefer native Linux filesystem for scripts
