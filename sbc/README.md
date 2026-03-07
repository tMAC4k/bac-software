# SBC — Single Board Computer

NASA F Prime (v4.1.1) flight software on Yocto Linux for the Raspberry Pi CM5
carrier board.

## Status

Phase 1 complete — native x86 build and fprime-gds integration validated
(12/12 command tests passing). Hardware-dependent code (libcsp, libcamera, I2C)
compiles in stub mode for native builds.

## Documentation

| Document | ID | Description |
|----------|----|-------------|
| [Software Design Description](docs/BAC-SBC-SDD-001.md) | BAC-SBC-SDD-001 | Components, topology, data flow, shared headers, open items |
| [Platform Trade Study](docs/BAC-SBC-TN-001.md) | BAC-SBC-TN-001 | cFS vs F Prime vs custom evaluation and recommendation |

## Architecture

```mermaid
graph TD
    subgraph COMPONENTS["F PRIME COMPONENTS"]
        CSP["CspBridge<br>CSP ↔ F' ports"]
        HK["HkCollector<br>Housekeeping"]
        CAM["CamCapture<br>Camera"]
        CMD["CommandDispatcher"]
        SEQ["CmdSequencer"]
        EVT["EventManager"]
        TLM["TlmSend"]
        FDL["FileDownlink"]
        HLTH["Health"]
        RG1["RateGroup<br>1 Hz"]
        RG01["RateGroup<br>0.1 Hz"]
    end

    subgraph GROUND["GROUND INTERFACE"]
        FRAMER["FrameAccumulator /<br>FprimeDeframer"]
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
    FRAMER["FrameAccumulator"]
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
│   ├── CMakeLists.txt           Root CMake (components + deployment)
│   ├── Main.cpp                 Deployment entry point
│   ├── lib/
│   │   └── fprime/              NASA F Prime v4.1.1 (submodule)
│   └── BacSbc/
│       ├── Components/
│       │   ├── CspBridge/       CSP ↔ F Prime bridge (libcsp + SocketCAN)
│       │   ├── HkCollector/     Housekeeping (I2C: INA260 x2, BNO086)
│       │   └── CamCapture/      Camera capture (libcamera CSI)
│       └── Top/                 Topology (instances, connections, defs)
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
fprime-gds --framing-selection fprime
```

The `--framing-selection fprime` flag is required because the deployment uses
the ComFprime subtopology for framing/deframing.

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

### Framework Components (via F Prime v4 Subtopologies)

| Subtopology | Components |
|-------------|------------|
| CdhCore | CommandDispatcher, CmdSequencer, EventManager, TlmSend, Health, ChronoTime, RateGroupDriver, RateGroups |
| ComFprime | FrameAccumulator, FprimeDeframer, FprimeRouter |
| FileHandling | FileDownlink, FileUplink, FileManager |

## Development Sequence

1. ~~F Prime scaffold~~ — complete (FPP models, C++ implementations, topology)
2. ~~Native build + fprime-gds~~ — complete (12/12 command tests passing)
3. **CspBridge implementation** — libcsp integration on Linux host
4. **Yocto image** — boot CM5 with minimal Linux + F Prime
5. **End-to-end test** — STM32 MCU ↔ CAN ↔ CM5 SBC
6. **HkCollector integration** — I2C sensors on CM5 carrier board
7. **CamCapture integration** — CSI cameras via libcamera
