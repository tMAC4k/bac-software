# SBC — Single Board Computer Software

NASA F Prime (v4.1.1) running on a minimal Yocto Linux image for the
Raspberry Pi CM5 carrier board.

## Overview

The SBC is the central flight computer. It routes all CSP messages between
MCU nodes, manages mission scheduling, stores telemetry, captures camera
images, and handles ground communication via fprime-gds.

## Architecture

```mermaid
graph TD
    subgraph COMPONENTS["F PRIME COMPONENTS"]
        CSP["CspBridge<br>CSP ↔ F' ports"]
        HK["HkCollector<br>Housekeeping"]
        CAM["CamCapture<br>Camera"]
        CMD["CmdDispatcher"]
        SEQ["CmdSequencer"]
        EVT["ActiveLogger"]
        TLM["TlmChan"]
        FDL["FileDownlink"]
        HLTH["Health"]
        RG1["RateGroup<br>1 Hz"]
        RG01["RateGroup<br>0.1 Hz"]
    end

    subgraph GROUND["GROUND INTERFACE"]
        FRAMER["Framer /<br>Deframer"]
        GDS["fprime-gds"]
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

    CSP & HK & CAM & CMD & SEQ & EVT & TLM & FDL & HLTH --> RG1
    RG1 --> HK
    RG01 --> CAM
    FRAMER --> GDS
    CSP --> SOCK
    CAM --> LCAM
    HK --> I2CD
    SOCK --> CAN
    LCAM --> CSI
    I2CD --> SENS

    style COMPONENTS fill:#4a90d9,stroke:#2c5f8a,color:#fff
    style GROUND fill:#8e6bb5,stroke:#5e3d85,color:#fff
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
    BRIDGE["CspBridge"]
    FPRIME["F Prime<br>Components"]
    HKAPP["HkCollector"]
    CAMAPP["CamCapture"]
    FRAMER["Framer"]
    GND["fprime-gds<br>Ground"]

    MCU1 -->|CSP| TCAN
    MCU2 -->|CSP| TCAN
    TCAN --> MCP --> LIBCSP --> BRIDGE
    BRIDGE --> FPRIME
    FPRIME --> HKAPP
    FPRIME --> CAMAPP
    FPRIME --> FRAMER
    FRAMER -->|downlink| GND
    GND -->|uplink| FPRIME

    style MCU1 fill:#5ba55b,stroke:#3a7a3a,color:#fff
    style MCU2 fill:#5ba55b,stroke:#3a7a3a,color:#fff
    style TCAN fill:#f0ad4e,stroke:#c77c25,color:#000
    style MCP fill:#f0ad4e,stroke:#c77c25,color:#000
    style LIBCSP fill:#d9534f,stroke:#a33a37,color:#fff
    style BRIDGE fill:#4a90d9,stroke:#2c5f8a,color:#fff
    style FPRIME fill:#5ba55b,stroke:#3a7a3a,color:#fff
    style HKAPP fill:#4a90d9,stroke:#2c5f8a,color:#fff
    style CAMAPP fill:#4a90d9,stroke:#2c5f8a,color:#fff
    style FRAMER fill:#8e6bb5,stroke:#5e3d85,color:#fff
    style GND fill:#8e6bb5,stroke:#5e3d85,color:#fff
```

## Directory Layout

```
sbc/
├── fprime/                      F Prime project root
│   ├── settings.ini             fprime-util project config
│   ├── CMakeLists.txt           Root CMake build
│   ├── project.cmake            Library config (libcsp linkage)
│   ├── lib/
│   │   └── fprime/              NASA F Prime v4.1.1 (submodule)
│   ├── config/                  F Prime config overrides (if needed)
│   └── BacSbc/                  Deployment
│       ├── Components/
│       │   ├── CspBridge/       CSP ↔ F Prime bridge (libcsp + SocketCAN)
│       │   ├── HkCollector/     Housekeeping (I2C: INA260 x2, BNO086)
│       │   └── CamCapture/      Camera capture (libcamera CSI)
│       ├── Top/                 Deployment topology
│       └── CMakeLists.txt       Deployment build
├── yocto/
│   └── meta-bac/                Yocto BSP layer
│       ├── conf/
│       │   ├── layer.conf       Layer metadata
│       │   └── machine/bac-cm5-carrier.conf  Machine definition
│       ├── recipes-bac/
│       │   ├── fprime/          F Prime build recipe
│       │   └── libcsp/          libcsp build recipe
│       └── recipes-kernel/
│           └── linux/           Kernel config fragments (CAN, I2C, CSI)
├── docs/
└── README.md
```

## Build (Native Development)

```bash
# Prerequisites: Python 3, pip, CMake >= 3.16, GCC/G++
pip install fprime-tools fprime-gds

cd sbc/fprime

# Generate and build
fprime-util generate
fprime-util build

# Run with F Prime Ground Data System
fprime-gds -d BacSbc/
```

## Build (CM5 Cross-Compile via Yocto)

```bash
# The Yocto meta-bac layer provides the bac-fprime recipe.
# Build within a Yocto environment:
bitbake bac-fprime
```

## Custom Components

| Component | Priority | Purpose |
|-----------|----------|---------|
| `CspBridge` | 40 | Bridges CSP packets (MCU ↔ F') via libcsp/SocketCAN |
| `HkCollector` | 50 | Collects HK from MCU nodes + local I2C sensors |
| `CamCapture` | 90 | Captures images from dual CSI cameras |

### Framework Components (from F Prime)

CmdDispatcher, CmdSequencer, ActiveLogger, PassiveTextLogger, TlmChan,
FileDownlink, FileUplink, FileManager, Health, RateGroupDriver,
ActiveRateGroup (1 Hz + 0.1 Hz), PosixTime, LinuxTimer, Framer, Deframer.

## Status

Scaffold phase — component FPP models and C++ scaffolds are in place.
The F Prime framework compiles natively. Full implementation pending:

- [ ] libcsp integration in `CspBridge` (needs Yocto image)
- [ ] I2C sensor drivers in `HkCollector` (needs CM5 hardware)
- [ ] libcamera integration in `CamCapture` (needs CM5 + CSI cameras)
- [ ] Yocto image build and validation on CM5 carrier board
- [ ] fprime-gds ground station integration
