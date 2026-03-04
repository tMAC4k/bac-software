# OBC — On-Board Computer Software

NASA cFS (Core Flight System) v7.0.0 running on a minimal Yocto Linux image
for the Raspberry Pi CM5 carrier board.

## Overview

The OBC is the central flight computer. It routes all CSP messages between
MCU nodes, manages mission scheduling, stores telemetry, captures camera
images, and handles ground communication.

## Architecture

```
┌──────────────────────────────────────────────────┐
│                 cFS App Layer                     │
│  ┌───────────┐ ┌───────┐ ┌───────┐ ┌─────────┐  │
│  │csp_bridge │ │bac_hk │ │bac_cam│ │ sch_lab │  │
│  └─────┬─────┘ └───┬───┘ └───┬───┘ └────┬────┘  │
│        └───────────┴─────────┴───────────┘       │
│                 cFS Software Bus (SB)             │
├──────────────────────────────────────────────────┤
│  cFE Core  │  OSAL  │  PSP (Linux/CM5)           │
├──────────────────────────────────────────────────┤
│         Yocto Linux (ARM64, minimal)              │
│  SocketCAN (mcp251xfd) │ libcamera │ I2C drivers  │
└──────────────────────────────────────────────────┘
```

## Directory Layout

```
obc/
├── cfs/                         cFS workspace
│   ├── cfe/                     NASA cFE v7.0.0 (submodule)
│   ├── osal/                    NASA OSAL v7.0.0 (submodule)
│   ├── psp/                     NASA PSP v7.0.0 (submodule)
│   ├── apps/
│   │   ├── ci_lab/              Command Ingest Lab (submodule)
│   │   ├── to_lab/              Telemetry Output Lab (submodule)
│   │   ├── sch_lab/             Scheduler Lab (submodule)
│   │   ├── csp_bridge/          CSP ↔ cFS SB bridge (BAC custom)
│   │   ├── bac_hk/              Housekeeping collection (BAC custom)
│   │   └── bac_cam/             Camera capture (BAC custom)
│   ├── defs/                    Mission definitions
│   │   ├── targets.cmake        CPU and app list config
│   │   ├── cpu1_cfe_es_startup.scr  App load order and priorities
│   │   ├── default_osconfig.cmake   OSAL tuning
│   │   ├── global_build_options.cmake  Compiler flags
│   │   └── toolchain-aarch64-linux-gnu.cmake  CM5 cross-compile
│   ├── CMakeLists.txt           Top-level cFS build
│   └── Makefile                 GNU make convenience wrapper
├── yocto/
│   └── meta-bac/                Yocto BSP layer
│       ├── conf/
│       │   ├── layer.conf       Layer metadata
│       │   └── machine/bac-cm5-carrier.conf  Machine definition
│       ├── recipes-bac/
│       │   ├── cfs/             cFS build recipe
│       │   └── libcsp/          libcsp build recipe
│       └── recipes-kernel/
│           └── linux/           Kernel config fragments (CAN, I2C, CSI)
├── docs/
└── README.md
```

## Build (Native Development)

```bash
cd obc/cfs
make prep
make all
cd build/exe/cpu1
./core-cpu1
```

## Build (CM5 Cross-Compile)

```bash
# Requires: sudo apt install gcc-aarch64-linux-gnu
# Edit defs/targets.cmake: set cpu1_SYSTEM to "aarch64-linux-gnu"
cd obc/cfs
make BUILDTYPE=release prep
make all
```

## Custom Applications

| App | Priority | Purpose |
|-----|----------|---------|
| `csp_bridge` | 40 | Bridges CSP packets (MCU ↔ SB) via libcsp/SocketCAN |
| `bac_hk` | 50 | Collects HK from MCU nodes + local I2C sensors |
| `bac_cam` | 90 | Captures images from dual CSI cameras |
| `ci_lab` | 60 | Ground command ingest (NASA lab app) |
| `to_lab` | 70 | Telemetry output to ground (NASA lab app) |
| `sch_lab` | 80 | Time-based scheduler (NASA lab app) |

## Status

Scaffold phase — app structure and build system are in place.
The cFS framework compiles natively. Full implementation pending:

- [ ] libcsp integration in `csp_bridge` (needs Yocto image)
- [ ] I2C sensor drivers in `bac_hk` (needs CM5 hardware)
- [ ] libcamera integration in `bac_cam` (needs CM5 + CSI cameras)
- [ ] Yocto image build and validation on CM5 carrier board
