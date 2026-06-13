# Build a CubeSat – Software

[![Coverity Scan](https://scan.coverity.com/projects/33005/badge.svg)](https://scan.coverity.com/projects/buildacubesat)

Software, firmware, and development tooling for the Build a CubeSat (BAC) project.

This repository contains flight-segment software, inter-node communication architecture, and supporting utilities used during development.

Subscribe to the [YouTube channel](https://www.youtube.com/@buildacubesat) for regular updates and [join the Discord](https://discord.gg/yeusgM75ys) for current discussions in the `#flight-software` and `#ground-segment` channels.


## Repository Structure

This is a monorepo containing all spacecraft software — MCU firmware and
SBC flight software — with shared protocol definitions to keep both sides
in sync. Each subsystem has its own build system: West/Zephyr for the MCUs,
CMake/F Prime for the SBC, and Yocto for the SBC Linux image.

```
bac-software/
├── flight-segment/          MCU firmware — Zephyr RTOS on STM32F405
│   ├── app/                 Application source (CSP + CAN PoC)
│   ├── boards/              Custom board definitions (BAC EPS, WeAct, SparkFun)
│   ├── docs/                System-level engineering documents
│   ├── west.yml             West manifest (Zephyr, libcsp, HALs)
│   └── zephyr/              Zephyr module glue
│
├── sbc/                     SBC software — NASA F Prime on Yocto Linux (CM5)
│   ├── fprime/              F Prime project root
│   │   ├── lib/fprime/      NASA F Prime v4.1.1 (submodule)
│   │   └── BacSbc/          Deployment (CspBridge, HkCollector, CamCapture)
│   ├── yocto/               Yocto BSP layer for CM5 carrier board
│   │   └── meta-bac/        Machine config, kernel config, recipes
│   └── docs/                SBC-specific documentation
│
├── shared/                  Shared definitions (MCU ↔ SBC)
│   └── include/bac/         CSP port numbers, node IDs, message structs
│
├── ground-segment/          Ground station software (future)
│
├── scripts/                 Development tools (hooks, linters)
├── utilities/               Non-flight helpers (KiCad exporters, etc.)
└── CONTRIBUTING.md          Contribution workflow and branch policy
```

### Why this layout

The CubeSat has two compute tiers that share a CAN bus via CSP:

| Node | Hardware | OS | Build system | Directory |
|------|----------|----|--------------|-----------|
| MCU-1 / MCU-2 | STM32F405 | Zephyr RTOS | West + CMake | `flight-segment/` |
| SBC | Raspberry Pi CM5 | Yocto Linux + NASA F Prime | Yocto + CMake | `sbc/` |

They are kept in one repository because:

1. **Shared protocol definitions** — `shared/include/bac/` contains CSP port
   numbers, node addresses, and message structures used by both sides.
   A single source of truth prevents ID drift between MCU and SBC firmware.
2. **Atomic changes** — a protocol change that touches both MCU and SBC lands
   in one commit / one PR, so the two sides never go out of sync.
3. **Independent builds** — West/Zephyr only touches `flight-segment/` and its
   dependencies; F Prime/Yocto only touches `sbc/`. Neither build system interferes
   with the other.

### [flight-segment/](flight-segment/)
MCU firmware running Zephyr RTOS on STM32F405. Communicates over CAN 2.0B
using libcsp (CubeSat Space Protocol). Built with West + CMake. Includes the
custom **EPS Main Board** target (`boards/bac/eps_stm32f405`) and its EPS node
application (CSP address 4, heartbeat to the SBC, housekeeping responder,
external watchdog kick, FDIR alerts).

### [sbc/](sbc/)
SBC software running NASA F Prime (v4.1.1) on a minimal Yocto Linux image for
the Raspberry Pi CM5 carrier board. Receives CSP messages from the MCUs via an
MCP251863 SPI-to-CAN controller and bridges them into the F Prime component
graph through a custom `CspBridge` component. Includes integrated ground
station support via fprime-gds. *(In progress: the systemd image boots
standalone on the CM5 from eMMC, WiFi associates, and F Prime autostarts and
links to the GDS with live telemetry. CAN, camera and sensors are the remaining
items, tracked under the CM5-FPrime milestone. See [sbc/README.md](sbc/README.md).)*

### [shared/](shared/)
Header files shared between MCU firmware and SBC software — CSP port
assignments, node ID allocations, and common message structure definitions.
Both build systems include this directory so changes propagate to all nodes
automatically. *(Not yet implemented.)*

### ground-segment/
Reserved for future ground station software — telemetry processing,
command uplink, and mission simulation. *(Not yet implemented.)*

### [utilities/](utilities/)
Non-flight development tools (KiCad rendering helpers, etc.).

### [CONTRIBUTING.md](CONTRIBUTING.md)
Contribution workflow and branch policy.


## Project Status

The flight software is currently in PoC validation phase.

- Communication protocol decided: **Hybrid CSP + SpaceCAN services** (see [TN-001](flight-segment/docs/BAC-FSW-TN-001.md)).
- MCU firmware: CSP over CAN PoC on STM32F405 (see [TP-001](flight-segment/docs/BAC-FSW-TP-001.md)), with a custom EPS Main Board (`eps_stm32f405`) and EPS node application in progress.
- SBC software: NASA F Prime on a systemd Yocto image, booting standalone on the Raspberry Pi CM5 (eMMC) with WiFi and a live GDS link; CAN, camera and sensors in progress (CM5-FPrime milestone).
- No stable flight release yet.
- Interfaces and internal APIs are subject to change.

This repository should not be considered flight-ready.


## Documentation

| Document | Description |
|----------|-------------|
| [BAC-FSW-SDD-001](flight-segment/docs/BAC-FSW-SDD-001.md) | Flight Software Architecture |
| [BAC-FSW-TN-001](flight-segment/docs/BAC-FSW-TN-001.md) | Communication Protocol Trade Study |
| [BAC-FSW-TP-001](flight-segment/docs/BAC-FSW-TP-001.md) | CSP over CAN PoC Test Procedure |
| [BAC-FSW-QA-001](flight-segment/docs/BAC-FSW-QA-001.md) | Code Quality and Static Analysis Guide |
| [BAC-FSW-TR-001](flight-segment/docs/BAC-FSW-TR-001.md) | CSP over CAN PoC Test Report (T1-T5) |
| [BAC-SBC-SDD-001](sbc/docs/BAC-SBC-SDD-001.md) | SBC Software Design Description |
| [BAC-SBC-TN-001](sbc/docs/BAC-SBC-TN-001.md) | SBC Software Platform Trade Study |
| [BAC-SBC-SUM-001](sbc/docs/BAC-SBC-SUM-001.md) | SBC Build, Flash and Bring-up Guide |


## Code Quality

All code is checked automatically via pre-commit hooks. The project enforces:

- **MISRA-C:2012** (Zephyr's 147-rule subset) via cppcheck
- **CERT-C** secure coding via clang-tidy
- **JPL D-60411 Rule 14** nesting depth ≤ 4 levels via `scripts/check-nesting.py`
- **JPL Power of 10** design rules via compiler flags and code review
- **Zephyr coding style** (Linux kernel style) via clang-format

See [BAC-FSW-QA-001](flight-segment/docs/BAC-FSW-QA-001.md) for full details, tool versions, and installation instructions.

Quick setup:

```bash
pip install --user pre-commit
# cppcheck and clang-tidy/clang-format are native tools — install via:
#   Debian/Ubuntu: sudo apt install cppcheck clang-tidy clang-format
#   macOS:         brew install cppcheck llvm
./scripts/setup-hooks.sh
```


## Building the Flight Segment

The flight-segment firmware uses Zephyr RTOS with the West meta-tool. The
repository does not vendor Zephyr or its HALs; they are pulled on demand into
an in-repo workspace whose contents are excluded from version control.

First-time setup:

```bash
pip install --user west
./scripts/setup-workspace.sh
```

This runs `west init -l flight-segment` and `west update`, pinning Zephyr and
all modules to the revisions declared in `flight-segment/west.yml`. The
resulting `zephyr/` and `modules/` directories live at the repo root and are
covered by `.gitignore`.

After the workspace is initialized, build a board target with:

```bash
west build -b weact_stm32f405_core flight-segment/app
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
