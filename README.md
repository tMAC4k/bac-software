# Build a CubeSat – Software

[![Coverity Scan](https://scan.coverity.com/projects/33005/badge.svg)](https://scan.coverity.com/projects/buildacubesat)

Software, firmware, and development tooling for the Build a CubeSat (BAC) project.

This repository contains **Rocinante** (**Roci** for short), the BAC flight
software stack: the MCU node firmware, the SBC flight software, and the shared
inter-node protocol that ties them together, plus the development tooling used
to build and test it all.

Subscribe to the [YouTube channel](https://www.youtube.com/@buildacubesat) for regular updates and [join the Discord](https://discord.gg/yeusgM75ys) for current discussions in the `#flight-software` and `#ground-segment` channels.


## Repository Structure

This is a monorepo containing all spacecraft software, organized around the
node classes of the BAC architecture. Each top-level directory is a node
class (or the glue between them), so the mental model from the videos carries
straight over to the code. Each node class has its own build system:
West/Zephyr for the small nodes, F Prime/Zephyr for the medium-node proof of
concept, and CMake/F Prime plus Yocto for the large node.

```
bac-software/
├── small-node/          MCU firmware — Zephyr RTOS on STM32F405
│   ├── app/             Application source (EPS node, CSP + CAN)
│   ├── boards/          Custom board definitions (BAC EPS, WeAct, SparkFun)
│   ├── docs/            System-level engineering documents
│   ├── west.yml         West manifest (Zephyr, libcsp, HALs)
│   └── zephyr/          Zephyr module glue
│
├── large-node/          SBC software — NASA F Prime on Yocto Linux (CM5)
│   ├── fprime/          F Prime project root
│   │   ├── lib/fprime/  NASA F Prime v4.1.1 (submodule)
│   │   └── BacSbc/      Deployment (CspBridge, HkCollector, CamCapture)
│   ├── yocto/           Yocto BSP layer for CM5 carrier board
│   │   └── meta-bac/    Machine config, kernel config, recipes
│   └── docs/            SBC-specific documentation
│
├── medium-node/         Isolated F Prime + Zephyr MCU simulation
│   ├── renode/          STM32H743 platform shim, launch script, smoke test
│   ├── patches/         Pinned reference-project adaptation
│   └── tools/           Setup, build, run, and test commands
│
├── shared/              The inter-node contract (MCU ↔ SBC)
│   └── include/bac/     CSP port numbers, node IDs, message structs
│
├── ground/              Ground station software (future)
│
├── scripts/             Development tools (hooks, linters)
└── CONTRIBUTING.md      Contribution workflow and branch policy
```

### Why this layout

Rocinante spans the node classes of the BAC architecture. The classes that
exist in code today each map to one top-level directory:

| Node class | Role today | Hardware | OS / framework | Build system | Directory |
|------------|-----------|----------|----------------|--------------|-----------|
| Small node | EPS (more MCU nodes planned) | STM32F405 | Zephyr RTOS, custom app | West + CMake | `small-node/` |
| Medium node | isolated framework proof of concept | STM32H743 (Renode) | Zephyr + F Prime | West + CMake | `medium-node/` |
| Large node | SBC, the Dev Kit OBC | Raspberry Pi CM5 | Yocto Linux + NASA F Prime | Yocto + CMake | `large-node/` |

The medium-node directory currently proves that F Prime can initialize and
run on a higher-end STM32 under Zephyr in Renode. CSP/CAN and mission-specific
components remain future work.

The node classes are kept in one repository because:

1. **Shared protocol definitions** — `shared/include/bac/` contains CSP port
   numbers, node addresses, and message structures used by both sides.
   A single source of truth prevents ID drift between MCU and SBC firmware.
2. **Atomic changes** — a protocol change that touches both MCU and SBC lands
   in one commit / one PR, so the two sides never go out of sync.
3. **Independent builds** — each node class has its own workspace and build
   output. Small-node Zephyr, medium-node F Prime/Zephyr, and large-node
   F Prime/Yocto dependencies do not interfere with one another.

### [small-node/](small-node/)
MCU firmware running Zephyr RTOS on STM32F405. Communicates over CAN 2.0B
using libcsp (CubeSat Space Protocol). Built with West + CMake. Includes the
custom **EPS Main Board** target (`boards/bac/eps_stm32f405`) and its EPS node
application (CSP address 4): power-rail control with PGOOD-gated power-up,
BQ25306 charger control, NOMINAL/SAFE mode with autonomous FDIR recovery,
telecommands and parameter read, RTC time distribution, housekeeping,
external watchdog kick, and a bench interface (Zephyr shell plus CSP-over-UART)
for operating the board without CAN.

### [medium-node/](medium-node/)
An isolated F Prime-on-Zephyr proof of concept targeting an STM32H743 in
Renode. It pins the upstream F Prime Zephyr reference, initializes a real F
Prime topology, and includes reproducible setup/build/run scripts plus an
automated boot test. CSP/CAN integration is the next planned increment.

### [large-node/](large-node/)
SBC software running NASA F Prime (v4.1.1) on a minimal Yocto Linux image for
the Raspberry Pi CM5 carrier board. Talks to the CAN bus through the
`Roci.CspInterface` transport driver (libcsp over an MCP251863 SPI-to-CAN
controller); the `CspBridge` component decodes incoming housekeeping,
heartbeats and alerts, and sends telecommands, time, SYNC and parameter reads
down to the MCU nodes. `HkCollector` reads the carrier's local I2C sensors.
Integrated ground station support via fprime-gds. The systemd image boots
standalone on the CM5 from eMMC, updates over the air via RAUC, and the flight
software has unit tests on the native target. Remaining: the `CamCapture`
libcamera pipeline, and `can0` bring-up on the real BAC carrier (the stock IO
board has no CAN controller). See [large-node/README.md](large-node/README.md).

### [shared/](shared/)
The contract between nodes: CSP port assignments, node ID allocations, and
the wire-format message structures, owned by no single node. Both build
systems include this directory, so a protocol change that touches both sides
lands in one commit and the nodes cannot drift apart.

### ground/
Reserved for future ground station software — telemetry processing,
command uplink, and mission simulation. *(Not yet implemented.)*

### [CONTRIBUTING.md](CONTRIBUTING.md)
Contribution workflow and branch policy.


## Project Status

The flight software is in active development, moving from proof of concept to
bench validation on the Dev Kit hardware.

- Communication protocol: CSP over redundant CAN, with a BAC-defined service set (heartbeat, housekeeping, time, telecommands, parameters, SYNC, alerts) on top (see [TN-001](small-node/docs/BAC-FSW-TN-001.md)).
- MCU firmware: the EPS node application is code-complete on the custom EPS Main Board (`eps_stm32f405`) and boots on v2r3 hardware; bench validation of the power, safe-mode, RTC and command paths is in progress (issue #96).
- SBC software: NASA F Prime on a systemd Yocto image, booting standalone on the Raspberry Pi CM5 (eMMC) with WiFi, a live GDS link, and RAUC over-the-air updates. The MCU uplink and housekeeping paths are implemented and unit-tested; `can0` and `CamCapture` are the remaining bring-up items.
- No stable flight release yet.
- Interfaces and internal APIs are subject to change.

This repository should not be considered flight-ready.


## Documentation

| Document | Description |
|----------|-------------|
| [BAC-FSW-SDD-001](small-node/docs/BAC-FSW-SDD-001.md) | Flight Software Architecture |
| [BAC-FSW-TN-001](small-node/docs/BAC-FSW-TN-001.md) | Communication Protocol Trade Study |
| [BAC-FSW-TP-001](small-node/docs/BAC-FSW-TP-001.md) | CSP over CAN PoC Test Procedure |
| [BAC-FSW-QA-001](small-node/docs/BAC-FSW-QA-001.md) | Code Quality and Static Analysis Guide |
| [BAC-FSW-TR-001](small-node/docs/BAC-FSW-TR-001.md) | CSP over CAN PoC Test Report (T1-T5) |
| [BAC-SBC-SDD-001](large-node/docs/BAC-SBC-SDD-001.md) | SBC Software Design Description |
| [BAC-SBC-TN-001](large-node/docs/BAC-SBC-TN-001.md) | SBC Software Platform Trade Study |
| [BAC-SBC-SUM-001](large-node/docs/BAC-SBC-SUM-001.md) | SBC Build, Flash and Bring-up Guide |


## Code Quality

All code is checked automatically via pre-commit hooks. The project enforces:

- **MISRA-C:2012** (Zephyr's 147-rule subset) via cppcheck
- **CERT-C** secure coding via clang-tidy
- **JPL D-60411 Rule 14** nesting depth ≤ 4 levels via `scripts/check-nesting.py`
- **JPL Power of 10** design rules via compiler flags and code review
- **Zephyr coding style** (Linux kernel style) via clang-format

See [BAC-FSW-QA-001](small-node/docs/BAC-FSW-QA-001.md) for full details, tool versions, and installation instructions.

Quick setup:

```bash
pip install --user pre-commit
# cppcheck and clang-tidy/clang-format are native tools — install via:
#   Debian/Ubuntu: sudo apt install cppcheck clang-tidy clang-format
#   macOS:         brew install cppcheck llvm
./scripts/setup-hooks.sh
```


## Building the Small-Node Firmware

The small-node firmware uses Zephyr RTOS with the West meta-tool. The
repository does not vendor Zephyr or its HALs; they are pulled on demand into
an in-repo workspace whose contents are excluded from version control.

First-time setup:

```bash
pip install --user west
./scripts/setup-workspace.sh
```

This runs `west init -l small-node` and `west update`, pinning Zephyr and
all modules to the revisions declared in `small-node/west.yml`. The
resulting `zephyr/` and `modules/` directories live at the repo root and are
covered by `.gitignore`.

After the workspace is initialized, build a board target with:

```bash
west build -b weact_stm32f405_core small-node/app
```

To re-sync after the manifest changes (e.g. after pulling new commits that
bump Zephyr), rerun `west update` or the setup script.


## Development Workflow

- The `main` branch represents the current working baseline.
- All changes are merged via Pull Requests.
- Direct pushes to `main` are disabled.

See [CONTRIBUTING.md](CONTRIBUTING.md) for full workflow details.


## Versioning

This project follows Semantic Versioning ([SemVer 2.0.0](https://semver.org/spec/v2.0.0.html)).

Until version 1.0.0:
- Breaking changes may occur between minor releases.
- Interfaces are not guaranteed to remain stable.

Stable releases will be tagged once a validated flight baseline exists.


## License

Source code in this repository is licensed under the [MIT License](LICENSE).

Note: Hardware, CAD, and documentation repositories are licensed separately.

## Disclaimer

This software is experimental and under active development.

It has not been flight-qualified, formally verified, or validated for
mission-critical or safety-critical applications.

Use in hardware testing, high-altitude balloon flights, suborbital and orbital missions,
or other real-world systems is done at the user's own risk.

The authors and contributors assume no liability for damages or failures
resulting from its use.

## Supporting This Project

The most impactful way to support this project is by contributing to the code.

If you’d like to support the _Build a CubeSat_ project financially, consider these options:

*   [Patreon](https://www.patreon.com/buildacubesat)
*   [KoFi](https://ko-fi.com/buildacubesat)
*   [PayPal](https://tinyurl.com/bac-donate)
