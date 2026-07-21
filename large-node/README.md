# SBC — Single Board Computer

NASA F Prime (v4.1.1) flight software on Yocto Linux for the Raspberry Pi CM5
carrier board.

## Status

The CM5 image builds and runs on hardware. The F Prime flight software is
cross-compiled for aarch64, packaged into a **systemd Yocto image**, and boots
**standalone from the CM5 eMMC** (no USB stick): WiFi associates, `bac-sbc`
autostarts via systemd and connects to the ground data system (GDS) with live
telemetry. The image updates over the air with **RAUC** A/B slots.

CAN transport (libcsp SocketCAN) lives in the `Roci.CspInterface` driver. On
top of it, `CspBridge` decodes MCU housekeeping, heartbeats and alerts and
sends telecommands, time, SYNC and parameter reads down to the nodes;
`HkCollector` reads the carrier's local I2C sensors (INA260, BNO086). The
components have unit tests on the native target. Remaining items: `can0`
bring-up on the real BAC carrier (the stock CM4 IO board has no MCP251863), and
the `CamCapture` libcamera pipeline.

Earlier milestone: native x86 build + fprime-gds integration validated
(12/12 command tests). Hardware-dependent code compiles in stub mode natively.

## Documentation

| Document | ID | Description |
|----------|----|-------------|
| [Software Design Description](docs/BAC-SBC-SDD-001.md) | BAC-SBC-SDD-001 | Components, topology, data flow, shared headers, open items |
| [Platform Trade Study](docs/BAC-SBC-TN-001.md) | BAC-SBC-TN-001 | cFS vs F Prime vs custom evaluation and recommendation |
| [Build, Flash and Bring-up Guide](docs/BAC-SBC-SUM-001.md) | BAC-SBC-SUM-001 | Step-by-step: clone, cross-compile, Yocto build, flash, boot on CM5, eMMC deploy |

## Architecture

```mermaid
graph TD
    subgraph COMPONENTS["F PRIME COMPONENTS"]
        CSPI["Roci.CspInterface<br>CSP transport driver"]
        CSP["CspBridge<br>protocol logic"]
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
    CSP <--> CSPI
    CSPI --> SOCK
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
    CSPI["Roci.CspInterface<br>libcsp / SocketCAN"]
    BRIDGE["CspBridge"]
    FPRIME["F Prime<br>Components"]
    HKAPP["HkCollector"]
    CAMAPP["CamCapture"]
    FRAMER["FrameAccumulator"]
    GND["fprime-gds<br>Ground"]

    MCU1 -->|CSP| TCAN
    MCU2 -->|CSP| TCAN
    TCAN --> MCP --> CSPI
    CSPI <-->|ports| BRIDGE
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
large-node/
├── fprime/                      F Prime project root
│   ├── settings.ini             fprime-util project config
│   ├── CMakeLists.txt           Root CMake (components + deployment)
│   ├── Main.cpp                 Deployment entry point
│   ├── lib/
│   │   └── fprime/              NASA F Prime v4.1.1 (submodule)
│   └── BacSbc/
│       ├── Components/
│       │   ├── CspInterface/    CSP transport driver (libcsp + SocketCAN)
│       │   ├── CspBridge/       CSP protocol logic (decode + MCU uplink)
│       │   ├── HkCollector/     Housekeeping (I2C: INA260 x2, BNO086)
│       │   └── CamCapture/      Camera capture (libcamera CSI)
│       └── Top/                 Topology (instances, connections, defs)
├── yocto/
│   └── meta-bac/                Yocto BSP layer
│       ├── conf/
│       │   ├── layer.conf       Layer metadata
│       │   └── machine/bac-cm5-carrier.conf  Machine (BCM2712, systemd, CAN/WiFi/sensors)
│       ├── recipes-bac/
│       │   ├── fprime/          Package prebuilt BacSbc + bac-sbc.service + /cf
│       │   ├── network/         bac-net: static IP, CAN, WiFi (networkd + wpa)
│       │   └── e2fsck-conf/     broken_system_clock for the RTC-less CM5
│       ├── recipes-core/
│       │   └── systemd/         networkd/resolved PACKAGECONFIG bbappend
│       └── recipes-kernel/
│           └── linux/           Kernel config fragments (CAN, I2C, CSI)
├── docs/
└── README.md
```

> libcsp is statically linked into `BacSbc`, not a separate Yocto recipe.
> Generated outputs are not committed: `large-node/fprime/build-artifacts/`,
> `large-node/fprime/lib/libcsp-aarch64/`, and `large-node/fprime/fprime-venv/`.

## Build (Native Development)

```bash
# Prerequisites: Python 3, pip, CMake >= 3.16, GCC/G++
pip install fprime-tools fprime-gds

cd large-node/fprime

# Generate and build
fprime-util generate
fprime-util build

# Run with F Prime Ground Data System
fprime-gds --framing-selection fprime
```

The `--framing-selection fprime` flag is required because the deployment uses
the ComFprime subtopology for framing/deframing.

## Build and run on the CM5

Full procedure (clone, aarch64 cross-compile, libcsp, Yocto image, flash, boot,
eMMC deploy, GDS) is in **[BAC-SBC-SUM-001](docs/BAC-SBC-SUM-001.md)**. Summary:

```bash
# 1. cross-compile the flight software for aarch64 (CM5)
cd large-node/fprime && . fprime-venv/bin/activate
export ARM_TOOLS_PATH=/opt/toolchains
fprime-util generate aarch64-linux && fprime-util build aarch64-linux

# 2. build the systemd Yocto image (MACHINE=bac-cm5-carrier) in the Yocto workspace
bitbake core-image-minimal      # -> ...rootfs.wic.bz2

# 3. flash, boot the CM5, then deploy to eMMC (see SUM-001)
```

The `bac-fprime` recipe packages the **prebuilt** aarch64 `BacSbc`, so the
cross-compile (step 1) must run before the image build (step 2).

## Custom Components

| Component | Priority | Purpose |
|-----------|----------|---------|
| `Roci.CspInterface` | passive | CSP transport driver (libcsp + SocketCAN), served over ports |
| `CspBridge` | 40 | CSP protocol logic: decode MCU housekeeping/heartbeat/alerts, send telecommands/time/SYNC/parameters |
| `HkCollector` | 50 | Collects HK from local I2C sensors (INA260, BNO086) |
| `CamCapture` | 90 | Captures images from dual CSI cameras |

### Framework Components (via F Prime v4 Subtopologies)

| Subtopology | Components |
|-------------|------------|
| CdhCore | CommandDispatcher, CmdSequencer, EventManager, TlmSend, Health, ChronoTime, RateGroupDriver, RateGroups |
| ComFprime | FrameAccumulator, FprimeDeframer, FprimeRouter |
| FileHandling | FileDownlink, FileUplink, FileManager |

## Development Sequence

1. ~~F Prime scaffold~~: complete (FPP models, C++ implementations, topology)
2. ~~Native build + fprime-gds~~: complete (12/12 command tests passing)
3. ~~CspBridge with libcsp/SocketCAN~~: complete (statically linked, aarch64) (#64)
4. ~~Yocto image + boot on CM5~~: complete (systemd, WiFi, eMMC standalone, GDS link) (#65–#70)
5. ~~RAUC A/B over-the-air updates~~: complete (firmware/tryboot backend) (#84)
6. ~~HkCollector integration~~: complete (local I2C sensors INA260 + BNO086) (#88, #93)
7. ~~MCU uplink + CspInterface driver~~: complete (telecommands, time, SYNC, parameters; unit-tested) (#107, #109)
8. **CAN interface bring-up**: `can0` via the MCP251863 SPI overlay, on the real BAC carrier (#71)
9. **End-to-end test**: STM32 MCU ↔ CAN ↔ CM5 SBC (issue #96 bench)
10. **CamCapture integration**: CSI cameras via libcamera (#72)
