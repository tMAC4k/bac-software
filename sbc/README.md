# SBC — Single Board Computer Software

NASA cFS (Core Flight System) v7.0.0 running on a minimal Yocto Linux image
for the Raspberry Pi CM5 carrier board.

## Overview

The SBC is the central flight computer. It routes all CSP messages between
MCU nodes, manages mission scheduling, stores telemetry, captures camera
images, and handles ground communication.

## Architecture

```mermaid
graph TD
    subgraph APPS["cFS APPLICATION LAYER"]
        CSP["csp_bridge<br>CSP ↔ SB"]
        HK["bac_hk<br>Housekeeping"]
        CAM["bac_cam<br>Camera"]
        CI["ci_lab<br>Cmd Ingest"]
        TO["to_lab<br>Tlm Output"]
        SCH["sch_lab<br>Scheduler"]
    end

    subgraph SB["cFS SOFTWARE BUS"]
        BUS["Message Routing<br>(publish / subscribe)"]
    end

    subgraph CFE["cFE CORE SERVICES"]
        ES["Executive<br>Services (ES)"]
        EVS["Event<br>Services (EVS)"]
        TBL["Table<br>Services (TBL)"]
        TIME["Time<br>Services (TIME)"]
    end

    subgraph OSAL_PSP["OSAL + PSP"]
        OSAL["OS Abstraction Layer<br>(POSIX threads, files, queues)"]
        PSP["Platform Support Package<br>(Linux / CM5)"]
    end

    subgraph LINUX["YOCTO LINUX (ARM64)"]
        SOCK["SocketCAN<br>mcp251xfd"]
        LCAM["libcamera<br>CSI driver"]
        I2CD["I2C<br>INA260 · BNO086"]
    end

    subgraph HW["CM5 CARRIER BOARD"]
        CAN["MCP251863<br>SPI → CAN 2.0B"]
        CSI["Dual CSI<br>Cameras"]
        SENS["I2C Sensors<br>IMU · Current"]
    end

    CSP & HK & CAM & CI & TO & SCH --> BUS
    BUS --> ES & EVS & TBL & TIME
    ES & EVS & TBL & TIME --> OSAL
    OSAL --> PSP
    PSP --> SOCK & LCAM & I2CD
    SOCK --> CAN
    LCAM --> CSI
    I2CD --> SENS

    style APPS fill:#4a90d9,stroke:#2c5f8a,color:#fff
    style SB fill:#5ba55b,stroke:#3a7a3a,color:#fff
    style CFE fill:#8e6bb5,stroke:#5e3d85,color:#fff
    style OSAL_PSP fill:#f0ad4e,stroke:#c77c25,color:#000
    style LINUX fill:#d9534f,stroke:#a33a37,color:#fff
    style HW fill:#555,stroke:#333,color:#fff
```

### Data Flow

```mermaid
graph LR
    MCU1["STM32<br>MCU-1"]
    MCU2["STM32<br>MCU-2"]
    TCAN["CAN Bus<br>500 kbps"]
    MCP["MCP251863<br>SPI CAN"]
    LIBCSP["libcsp<br>SocketCAN"]
    BRIDGE["csp_bridge"]
    SBUF["cFS<br>Software Bus"]
    BHKAPP["bac_hk"]
    BCAMAPP["bac_cam"]
    TOAPP["to_lab"]
    GND["Ground<br>Station"]

    MCU1 -->|CSP| TCAN
    MCU2 -->|CSP| TCAN
    TCAN --> MCP --> LIBCSP --> BRIDGE
    BRIDGE -->|publish| SBUF
    SBUF --> BHKAPP
    SBUF --> BCAMAPP
    SBUF --> TOAPP
    TOAPP -->|downlink| GND
    GND -->|uplink| SBUF

    style MCU1 fill:#5ba55b,stroke:#3a7a3a,color:#fff
    style MCU2 fill:#5ba55b,stroke:#3a7a3a,color:#fff
    style TCAN fill:#f0ad4e,stroke:#c77c25,color:#000
    style MCP fill:#f0ad4e,stroke:#c77c25,color:#000
    style LIBCSP fill:#d9534f,stroke:#a33a37,color:#fff
    style BRIDGE fill:#4a90d9,stroke:#2c5f8a,color:#fff
    style SBUF fill:#5ba55b,stroke:#3a7a3a,color:#fff
    style BHKAPP fill:#4a90d9,stroke:#2c5f8a,color:#fff
    style BCAMAPP fill:#4a90d9,stroke:#2c5f8a,color:#fff
    style TOAPP fill:#4a90d9,stroke:#2c5f8a,color:#fff
    style GND fill:#8e6bb5,stroke:#5e3d85,color:#fff
```

## Directory Layout

```
sbc/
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
cd sbc/cfs
make prep
make all
cd build/exe/cpu1
./core-cpu1
```

## Build (CM5 Cross-Compile)

```bash
# Requires: sudo apt install gcc-aarch64-linux-gnu
# Edit defs/targets.cmake: set cpu1_SYSTEM to "aarch64-linux-gnu"
cd sbc/cfs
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
