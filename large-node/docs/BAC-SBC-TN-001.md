# SBC Software Platform Trade Study

**Document ID:** BAC-SBC-TN-001
**Version:** 0.3.0 (Draft)
**Date:** 2026-06-09
**Status:** Draft — decision implemented (F Prime on meta-bac Yocto, validated on CM5)
**License:** CC BY-SA 4.0

---

## Table of Contents

1. [Introduction](#1-introduction)
2. [Requirements](#2-requirements)
3. [Candidate Platforms](#3-candidate-platforms)
   - 3.1 NASA cFS (Core Flight System)
   - 3.2 Yocto/Buildroot + libcsp (Custom)
   - 3.3 KubOS / Cube-OS
   - 3.4 NASA F Prime (F´)
4. [Evaluation](#4-evaluation)
   - 4.1 Evaluation Criteria
   - 4.2 Comparison Matrix
   - 4.3 Analysis
   - 4.4 CSP Integration Comparison
   - 4.5 Long-Term Sustainability Assessment
5. [Recommendation](#5-recommendation)
6. [Architecture Decision — Component Selection](#6-architecture-decision--component-selection)
   - 6.1 Flight Software Framework: NASA F Prime
   - 6.2 Linux Distribution: Yocto
   - 6.3 CSP Bridge Architecture
   - 6.4 Yocto BSP Layer: meta-bac
7. [Implementation Roadmap](#7-implementation-roadmap)
- [Appendix A — F Prime Component Architecture](#appendix-a--f-prime-component-architecture)
- [Appendix B — Rejected Alternatives](#appendix-b--rejected-alternatives)
- [Appendix C — References](#appendix-c--references)
- [Appendix D — Revision History](#appendix-d--revision-history)

---

## 1. Introduction

### 1.1 Purpose

This document evaluates candidate software platforms for the BAC CubeSat Single Board Computer (SBC). The SBC runs on a Raspberry Pi CM5 mounted on a custom carrier board and serves as the central flight computer — routing all inter-node communication, managing mission scheduling, collecting telemetry, capturing camera images, and handling ground station links.

The evaluation considers flight heritage, CSP integration, long-term maintainability, and alignment with the existing MCU firmware architecture (Zephyr RTOS + libcsp on STM32F405).

### 1.2 Context

The BAC CubeSat uses a hybrid CSP + SpaceCAN-derived service architecture (BAC-FSW-TN-001) for inter-node communication over CAN 2.0B. The MCU nodes run Zephyr RTOS with libcsp. The SBC must bridge this CSP traffic into its own application framework while providing standard flight software services (scheduling, telemetry storage, FDIR, file transfer).

The CM5 carrier board (v1r1) provides:

| Component | Part | Interface |
|-----------|------|-----------|
| CAN controller | MCP251863T-H/SS | SPI0, GPIO25 (INT) |
| IMU | BNO086 | I2C |
| Current monitors | INA260 × 2 | I2C |
| Cameras | Dual CSI (payload + star tracker) | MIPI CSI-2 |
| Storage | eMMC / SD | — |

> **v2r1 (planned):** the current monitors move to an INA228 + 20 mΩ shunt
> (bac-hardware #44). The **BNO086 IMU is retained** (active part vs the NRND
> BNO055, stronger SH-2 fusion, mag-independent modes for detumble), moved off
> I2C to SPI/UART and read by an F´ component via CEVA's SH-2 driver. The
> MCP251863 CAN controller is unchanged (#46).

### 1.3 Applicable Documents

| ID | Document | Source |
|----|----------|--------|
| AD-1 | BAC-FSW-SDD-001 — Flight Software Architecture | BAC Project |
| AD-2 | BAC-FSW-TN-001 — Communication Protocol Trade Study | BAC Project |
| AD-3 | BAC-FSW-TP-001 — CSP over CAN PoC Test Procedure | BAC Project |
| AD-4 | cFS Overview — Core Flight System | NASA GSFC |
| AD-5 | KubOS Documentation | KubOS Preservation Group |
| AD-6 | Yocto Project Reference Manual | Yocto Project |
| AD-7 | libcsp Documentation | libcsp.github.io |

### 1.4 Definitions and Acronyms

| Term | Definition |
|------|------------|
| cFE | Core Flight Executive (cFS executive services layer) |
| cFS | Core Flight System (NASA's open-source flight software framework) |
| CSP | CubeSat Space Protocol |
| OSAL | Operating System Abstraction Layer (cFS component) |
| PSP | Platform Support Package (cFS hardware abstraction) |
| SB | Software Bus (cFS message routing mechanism) |
| BSP | Board Support Package |

---

## 2. Requirements

Derived from BAC-FSW-SDD-001 and the CM5 carrier board capabilities.

| ID | Requirement | Priority |
|----|-------------|----------|
| SBC-01 | Bridge CSP traffic between CAN bus (MCU nodes) and SBC applications | Mandatory |
| SBC-02 | Provide mission scheduling (time-based command dispatch) | Mandatory |
| SBC-03 | Store and forward housekeeping telemetry | Mandatory |
| SBC-04 | Support ground command ingest and telemetry downlink | Mandatory |
| SBC-05 | Capture images from dual CSI cameras | Mandatory |
| SBC-06 | Read local I2C sensors (INA260, BNO086) | Mandatory |
| SBC-07 | FDIR — detect and respond to MCU node failures | Mandatory |
| SBC-08 | Run on ARM64 Linux (Raspberry Pi CM5) | Mandatory |
| SBC-09 | Open-source license compatible with project (Apache-2.0 / MIT) | Mandatory |
| SBC-10 | Active maintenance with community/institutional support through 2035 | Desired |
| SBC-11 | Flight heritage on real missions | Desired |
| SBC-12 | Minimal image footprint (< 200 MB) | Desired |
| SBC-13 | SocketCAN support for MCP251xFD SPI CAN controller | Mandatory |

---

## 3. Candidate Platforms

### 3.1 NASA cFS (Core Flight System)

**Source:** NASA Goddard Space Flight Center
**Repository:** https://github.com/nasa/cFS
**License:** Apache-2.0
**Heritage:** GOES-R, LRO, GPM, MMS, and dozens more — the most widely deployed open-source flight software framework.

#### 3.1.1 Architecture

cFS is a layered framework with message-based inter-application communication:

```mermaid
graph TD
    subgraph APPS["APPLICATION LAYER"]
        A1["Mission Apps"]
        A2["Lab Apps<br>(ci_lab, to_lab, sch_lab)"]
    end

    subgraph CFE["cFE CORE"]
        ES["Executive Services"]
        SB["Software Bus"]
        EVS["Event Services"]
        TBL["Table Services"]
        TIME["Time Services"]
    end

    subgraph ABS["ABSTRACTION LAYERS"]
        OSAL["OSAL<br>POSIX / VxWorks / RTEMS"]
        PSP["PSP<br>Platform-specific I/O"]
    end

    subgraph OS["HOST OS"]
        LINUX["Linux / VxWorks / RTEMS"]
    end

    A1 & A2 --> SB
    SB --> ES & EVS & TBL & TIME
    ES & EVS & TBL & TIME --> OSAL
    OSAL --> PSP --> LINUX

    style APPS fill:#4a90d9,stroke:#2c5f8a,color:#fff
    style CFE fill:#5ba55b,stroke:#3a7a3a,color:#fff
    style ABS fill:#f0ad4e,stroke:#c77c25,color:#000
    style OS fill:#555,stroke:#333,color:#fff
```

**Key characteristics:**
- Applications communicate exclusively via the Software Bus (publish/subscribe)
- Applications are dynamically loaded `.so` modules
- Configuration via tables (loadable at runtime, no recompile)
- OSAL provides OS-independent API (POSIX, VxWorks, RTEMS)
- PSP handles platform-specific hardware initialization

#### 3.1.2 Raspberry Pi Support

NASA's Pi-Sat project demonstrated cFS running on Raspberry Pi hardware. Multiple community projects provide build scripts and Docker environments for ARM/ARM64 targets. cFS builds natively on any Linux system with CMake ≥ 3.10 and a C compiler.

#### 3.1.3 CSP Integration

cFS does **not** include native CSP/libcsp support. Integration requires a custom bridge application that:

1. Initializes libcsp with a SocketCAN interface
2. Runs a CSP listener task (`csp_accept()`) in a cFE child task
3. Translates incoming CSP packets to cFS SB messages
4. Translates outgoing SB messages to CSP packets

This is a one-time implementation effort of moderate complexity.

---

### 3.2 Yocto/Buildroot + libcsp (Custom Stack)

**Source:** Community — Yocto Project + libcsp
**License:** GPL (Linux kernel) + MIT (libcsp)
**Heritage:** libcsp flown on AAUSAT3 (2013) and GomSpace missions. No heritage as a complete framework.

#### 3.2.1 Architecture

A minimal Linux image with libcsp running directly as the application framework:

```mermaid
graph TD
    subgraph APPS["CUSTOM FLIGHT APPS"]
        D1["HK Daemon"]
        D2["FDIR Daemon"]
        D3["Camera Daemon"]
        D4["Telemetry Logger"]
    end

    subgraph LIBCSP["libcsp"]
        CSP["CSP Router<br>SocketCAN + KISS"]
    end

    subgraph OS["MINIMAL LINUX"]
        SOCK["SocketCAN"]
        I2C["I2C"]
        CAM["libcamera"]
    end

    D1 & D2 & D3 & D4 --> CSP
    CSP --> SOCK & I2C & CAM

    style APPS fill:#4a90d9,stroke:#2c5f8a,color:#fff
    style LIBCSP fill:#5ba55b,stroke:#3a7a3a,color:#fff
    style OS fill:#555,stroke:#333,color:#fff
```

**Key characteristics:**
- Direct CSP integration — no bridge needed
- Each flight app is a standalone Linux daemon communicating via CSP
- No standardized inter-app communication framework
- All flight services (scheduling, telemetry DB, FDIR, file transfer) must be built from scratch
- Smallest possible image footprint (~32-64 MB)

#### 3.2.2 CSP Integration

Native. libcsp runs directly on Linux with SocketCAN. The MCU and SBC speak the same protocol with zero translation.

---

### 3.3 KubOS / Cube-OS

**Source:** Kubos Corporation (defunct) / KubOS Preservation Group / Cube-OS
**Repository:** https://github.com/Cube-OS / https://kubos-preservation-group.github.io/
**License:** Apache-2.0
**Heritage:** Flown on one mission (~2018). First documented use of Rust in aerospace.

#### 3.3.1 Architecture

Custom Linux distribution with microservice-based flight applications:

```mermaid
graph TD
    subgraph SVCS["MISSION SERVICES"]
        SH["Shell Service"]
        FS["File Service"]
        TDB["Telemetry DB"]
        MON["Monitor Service"]
    end

    subgraph API["COMMUNICATION"]
        GQL["GraphQL API"]
        UDP["UDP Transport"]
    end

    subgraph OS["KUBOS LINUX"]
        BLD["Buildroot-based"]
        WDG["Hardware Watchdog"]
        OTA["OTA Update"]
    end

    SH & FS & TDB & MON --> GQL
    GQL --> UDP --> BLD

    style SVCS fill:#4a90d9,stroke:#2c5f8a,color:#fff
    style API fill:#f0ad4e,stroke:#c77c25,color:#000
    style OS fill:#555,stroke:#333,color:#fff
```

**Key characteristics:**
- Purpose-built for CubeSats (telemetry DB, file service, shell service, monitor)
- GraphQL API for inter-service communication
- Buildroot-based Linux distribution
- Mixed Rust/Python implementation
- Historical libcsp support (v1.2.0 documentation), current status unclear

#### 3.3.2 Maintenance Concern

Kubos Corporation is no longer active. The KubOS Preservation Group maintains a community fork, but with limited contributors. The Cube-OS project is a derivative with its own development trajectory. Neither has guaranteed institutional backing through 2035.

---

### 3.4 NASA F Prime (F´)

**Source:** NASA Jet Propulsion Laboratory (JPL)
**Repository:** https://github.com/nasa/fprime
**License:** Apache-2.0
**Heritage:** Mars Ingenuity helicopter, ISS ASTROBEE, CADRE lunar rovers, HPSC SmallSat missions, and multiple CubeSat missions.

#### 3.4.1 Architecture

F Prime is a component-based framework with strongly-typed port connections:

```mermaid
graph TD
    subgraph COMP["F PRIME COMPONENTS"]
        C1["Mission Components<br>(FPP-modeled)"]
        C2["Framework Components<br>(CmdDisp, TlmChan, Health, ...)"]
    end

    subgraph FW["F PRIME FRAMEWORK"]
        FPP["FPP Modeling Language<br>(autocoder → C++)"]
        PORTS["Typed Port Connections"]
        OS_LAYER["Os Layer<br>(POSIX / Baremetal)"]
    end

    subgraph GDS["GROUND DATA SYSTEM"]
        FPGDS["fprime-gds<br>(integrated)"]
    end

    subgraph OS["HOST OS"]
        LINUX["Linux / VxWorks / Baremetal"]
    end

    C1 & C2 --> PORTS
    PORTS --> FPP
    FPP --> OS_LAYER
    OS_LAYER --> LINUX
    C2 --> FPGDS

    style COMP fill:#4a90d9,stroke:#2c5f8a,color:#fff
    style FW fill:#5ba55b,stroke:#3a7a3a,color:#fff
    style GDS fill:#8e6bb5,stroke:#5e3d85,color:#fff
    style OS fill:#555,stroke:#333,color:#fff
```

**Key characteristics:**
- Components communicate via strongly-typed port connections (compile-time checked)
- FPP modeling language auto-generates C++ base classes, serialization, dictionaries
- Integrated ground data system (fprime-gds) — no separate ground tool needed
- Native Linux/Raspberry Pi support (Tier 1 target)
- Active component tasks with priority-based scheduling
- Built-in file transfer, command sequencing, health monitoring, telemetry

#### 3.4.2 Raspberry Pi Support

F Prime has **Tier 1 Raspberry Pi support**. The official tutorials use Raspberry Pi as the reference Linux target. The F Prime cross-compilation toolchain supports aarch64-linux-gnu natively. Multiple JPL missions have validated F Prime on ARM Linux.

#### 3.4.3 CSP Integration

F Prime does **not** include native CSP/libcsp support. Integration requires a custom CspBridge component that:

1. Initializes libcsp with a SocketCAN interface
2. Runs a child task (`Os::Task`) blocking on `csp_accept()`
3. Translates incoming CSP packets to F Prime port calls
4. Translates outgoing port calls to CSP packets

This effort is comparable to the cFS bridge (~500-800 lines of C++), with the additional benefit of compile-time type safety via FPP-modeled ports.

#### 3.4.4 Ground Data System

F Prime includes fprime-gds, an integrated ground station tool that provides:
- Real-time telemetry display and plotting
- Command sending with argument validation
- Event log viewing with filtering
- File upload/download browser
- Dictionary-driven (auto-generated from FPP models)

This eliminates the need for separate ground station development or third-party tools like COSMOS.

---

## 4. Evaluation

### 4.1 Evaluation Criteria

| ID | Criterion | Weight | Rationale |
|----|-----------|--------|-----------|
| C-01 | Flight heritage | High | Real-mission validation reduces risk |
| C-02 | CSP integration effort | Medium | Must bridge MCU ↔ SBC communication |
| C-03 | Ready-made flight services | High | Scheduling, telemetry, FDIR, file transfer |
| C-04 | ARM64 / CM5 support | Mandatory | Must run on target hardware |
| C-05 | Long-term maintenance | High | Project launches NET 2035 |
| C-06 | Community and documentation | High | Open-source project needs accessible onboarding |
| C-07 | License compatibility | Mandatory | Must be compatible with Apache-2.0 |
| C-08 | Image footprint | Low | CM5 has ample storage; not a primary concern |
| C-09 | Learning curve | Medium | Community project with varying skill levels |

### 4.2 Comparison Matrix

| Criterion | NASA cFS | Yocto + libcsp | KubOS | **NASA F Prime** |
|-----------|----------|----------------|-------|------------------|
| **C-01 Flight heritage** | Dozens of missions (GOES-R, LRO, GPM, MMS) | libcsp only (AAUSAT3, GomSpace) | 1 mission (~2018) | **Ingenuity, ASTROBEE, CADRE, CubeSats** |
| **C-02 CSP integration** | Bridge app required (~2-4 weeks) | Native (zero effort) | Partial (v1.2.0, untested recently) | **Bridge component required (~2-4 weeks)** |
| **C-03 Flight services** | Complete (SCH, HK, EVS, TBL, CF, LC) | None — build from scratch | Partial (telemetry DB, file svc) | **Complete (CmdSeq, Health, FileDown/Up, TlmChan, RateGroups)** |
| **C-04 ARM64 support** | Yes (Pi-Sat, community builds) | Yes (Yocto meta-raspberrypi) | Untested on CM5 | **Tier 1 (RPi is reference target)** |
| **C-05 Maintenance** | NASA-backed, active (cFS Gov 2026) | Yocto + libcsp both active | Uncertain (preservation group) | **NASA JPL-backed, very active** |
| **C-06 Community/docs** | Large (NASA workshops, Pi-Sat tutorials) | Separate communities | Small (Discord) | **Large (JPL tutorials, university programs, Discord)** |
| **C-07 License** | Apache-2.0 | GPL + MIT | Apache-2.0 | **Apache-2.0** |
| **C-08 Footprint** | ~100-150 MB | ~32-64 MB | ~80-120 MB | **~80-120 MB** |
| **C-09 Learning curve** | Steep (cFE concepts, SB, tables) | Medium (custom architecture) | Medium (GraphQL, services) | **Moderate (FPP is intuitive, good tutorials)** |

### 4.3 Analysis

#### 4.3.1 NASA cFS — Strengths and Weaknesses

**Strengths:**
- **Unmatched flight heritage.** cFS has flown on more missions than any other open-source flight software framework. When the BAC project undergoes mission review, "we use NASA cFS" carries significant credibility.
- **Complete flight services out of the box.** Scheduling (SCH), housekeeping (HK), event services (EVS), table management (TBL), file transfer (CF/CFDP), limit checking (LC), and stored commands (SC) are all available as tested, documented applications.
- **NASA institutional backing.** cFS is actively maintained by NASA Goddard's Flight Software Systems Branch. The cFS Gov (Alpha) release is planned for April 2026. This provides confidence in long-term support through the BAC launch timeline (NET 2035).
- **Software Bus architecture.** The publish/subscribe SB model decouples applications cleanly. Adding a new sensor or service requires only subscribing to existing messages — no modification of other apps.

**Weaknesses:**
- **No native CSP support.** Requires a custom `csp_bridge` application to translate between libcsp and the cFS Software Bus. This is a one-time implementation cost (~2-4 weeks), not a recurring burden.
- **Steep learning curve.** cFE concepts (message IDs, tables, startup scripts, OSAL) require upfront investment. Mitigated by NASA's extensive documentation and Pi-Sat tutorials.
- **Heavier footprint.** Larger than a minimal Yocto image, but the CM5 has ample storage and compute — this is not a practical constraint.

#### 4.3.2 Yocto + libcsp — Strengths and Weaknesses

**Strengths:**
- **Native CSP integration.** Zero translation layer — the SBC speaks the same protocol as the MCUs. This is the simplest path for CSP communication.
- **Minimal footprint.** A Buildroot/Yocto image can be as small as 32 MB. Boot time is fast, attack surface is minimal.
- **Maximum flexibility.** Complete control over every component. No framework constraints.

**Weaknesses:**
- **No flight services.** Every flight service (scheduling, telemetry storage, FDIR, file transfer, command dispatch) must be designed, implemented, tested, and maintained from scratch. For a community project with varying contributor availability, this is a significant risk.
- **No framework heritage.** While libcsp has flown, a custom Linux daemon architecture has no heritage as a complete flight software system. Each custom service is unvalidated.
- **You are the community.** With a custom framework, there is no external community to turn to for support, bug fixes, or feature development.

#### 4.3.3 KubOS — Strengths and Weaknesses

**Strengths:**
- **Purpose-built for CubeSats.** Telemetry database, file service, and shell service are pre-built and CubeSat-focused.
- **Has flown.** At least one confirmed space mission.

**Weaknesses:**
- **Company defunct.** Kubos Corporation is no longer active. The Preservation Group has limited resources and no institutional backing.
- **Uncertain CM5 support.** Never tested on Raspberry Pi CM5 or the BCM2712 SoC.
- **GraphQL overhead.** The GraphQL API layer adds complexity and latency for inter-service communication that is unnecessary in an embedded CubeSat context.
- **Sustainability risk.** With NET 2035, there is a real probability that KubOS/Cube-OS will be unmaintained before launch. Depending on a defunct company's software for a flight mission is a significant programmatic risk.

#### 4.3.4 NASA F Prime — Strengths and Weaknesses

**Strengths:**
- **Modern flight heritage.** F Prime powered the Mars Ingenuity helicopter — the first powered flight on another planet. It runs on the ISS ASTROBEE robots and the CADRE lunar rovers. This is recent, high-profile heritage that demonstrates the framework's maturity.
- **Tier 1 Raspberry Pi support.** F Prime's official tutorials use RPi as the reference Linux target. Cross-compilation to aarch64-linux-gnu is a first-class workflow. No community workarounds needed.
- **Integrated ground data system.** fprime-gds provides telemetry, commanding, event viewing, and file transfer out of the box — no separate ground tool development or third-party software required.
- **FPP modeling language.** Components are defined in FPP (F Prime Prime), which auto-generates C++ base classes, serialization code, and ground dictionaries. This eliminates boilerplate and catches interface errors at compile time.
- **Lower learning curve.** FPP is more intuitive than cFS concepts (message IDs, tables, startup scripts, OSAL). The component/port model is straightforward.
- **Active community and contributor interest.** A BAC community member with F Prime experience has volunteered to help with integration. The F Prime Discord and GitHub are active with both JPL engineers and university teams.
- **Complete flight services.** Like cFS, F Prime provides scheduling (RateGroups), health monitoring, file transfer (FileDownlink/FileUplink), command sequencing, telemetry collection, and event logging.

**Weaknesses:**
- **No native CSP support.** Same as cFS — requires a custom CspBridge component. The effort is comparable (~500-800 lines of C++).
- **Smaller heritage portfolio than cFS.** cFS has flown on more missions overall, though F Prime's heritage is more recent and includes high-profile JPL missions.
- **C++ codebase.** F Prime uses C++ (vs. cFS's C). This is a neutral trade-off — C++ provides better type safety and abstraction at the cost of slightly more complexity.

### 4.4 CSP Integration Comparison

The CSP integration path is a key differentiator. This section details how each platform connects to the MCU nodes:

```mermaid
graph LR
    subgraph MCU["MCU NODE (Zephyr)"]
        ZMCU["STM32F405<br>libcsp + bxCAN"]
    end

    subgraph CAN["CAN BUS"]
        BUS["CAN 2.0B<br>500 kbps"]
    end

    subgraph OBC_CFS["SBC — cFS Option"]
        MCP1["MCP251863<br>SocketCAN"]
        LCSP1["libcsp"]
        BR["csp_bridge<br>(custom app)"]
        SB1["cFS Software Bus"]
        APP1["cFS Apps"]
    end

    ZMCU -->|CSP| BUS
    BUS --> MCP1 --> LCSP1 --> BR --> SB1 --> APP1

    style MCU fill:#5ba55b,stroke:#3a7a3a,color:#fff
    style CAN fill:#f0ad4e,stroke:#c77c25,color:#000
    style OBC_CFS fill:#4a90d9,stroke:#2c5f8a,color:#fff
```

```mermaid
graph LR
    subgraph MCU["MCU NODE (Zephyr)"]
        ZMCU["STM32F405<br>libcsp + bxCAN"]
    end

    subgraph CAN["CAN BUS"]
        BUS["CAN 2.0B<br>500 kbps"]
    end

    subgraph OBC_CUSTOM["SBC — Custom Option"]
        MCP2["MCP251863<br>SocketCAN"]
        LCSP2["libcsp"]
        APP2["Custom Daemons<br>(no framework)"]
    end

    ZMCU -->|CSP| BUS
    BUS --> MCP2 --> LCSP2 --> APP2

    style MCU fill:#5ba55b,stroke:#3a7a3a,color:#fff
    style CAN fill:#f0ad4e,stroke:#c77c25,color:#000
    style OBC_CUSTOM fill:#d9534f,stroke:#a33a37,color:#fff
```

```mermaid
graph LR
    subgraph MCU["MCU NODE (Zephyr)"]
        ZMCU["STM32F405<br>libcsp + bxCAN"]
    end

    subgraph CAN["CAN BUS"]
        BUS["CAN 2.0B<br>500 kbps"]
    end

    subgraph OBC_FPRIME["SBC — F Prime Option"]
        MCP3["MCP251863<br>SocketCAN"]
        LCSP3["libcsp"]
        BR3["CspBridge<br>(custom component)"]
        PORTS3["F Prime<br>Port Graph"]
        APP3["F Prime<br>Components"]
    end

    ZMCU -->|CSP| BUS
    BUS --> MCP3 --> LCSP3 --> BR3 --> PORTS3 --> APP3

    style MCU fill:#5ba55b,stroke:#3a7a3a,color:#fff
    style CAN fill:#f0ad4e,stroke:#c77c25,color:#000
    style OBC_FPRIME fill:#8e6bb5,stroke:#5e3d85,color:#fff
```

The custom option has one fewer translation step (no framework bridge), but sacrifices all framework services. Both cFS and F Prime require a bridge of comparable complexity (~500-800 lines). F Prime's bridge benefits from compile-time type safety via FPP-modeled ports.

### 4.5 Long-Term Sustainability Assessment

With a NET 2035 launch target, the SBC software must remain maintainable for at least 9 years:

| Platform | Institutional Backing | Active Contributors | Risk Assessment |
|----------|----------------------|--------------------|--------------------|
| NASA cFS | NASA Goddard FSSWB | ~20 core + community | **Low risk** — NASA mission dependency guarantees maintenance |
| Yocto + libcsp | Yocto Project (Linux Foundation) + GomSpace | Thousands (Yocto) + ~5 (libcsp) | **Medium risk** — Yocto is solid, libcsp is small but stable |
| KubOS | None (company defunct) | ~3-5 volunteers | **High risk** — no institutional backing, may be abandoned |
| **NASA F Prime** | **NASA JPL (Section 347)** | **~15 core (JPL) + active community** | **Low risk** — active JPL missions depend on it; university adoption growing |

---

## 5. Recommendation

**Selected platform: NASA F Prime on Yocto Linux.**

> **Revision note (v0.2.0):** The original v0.1.0 recommendation was NASA cFS. After community feedback and further evaluation, the recommendation has been changed to NASA F Prime. The rationale is detailed below.

This is not F Prime _or_ Yocto — it is F Prime _running on_ Yocto. The combination provides:

1. **F Prime** handles all flight software services (scheduling, health monitoring, telemetry, FDIR, file transfer, event logging, command sequencing) with NASA JPL heritage and active institutional maintenance.

2. **Yocto** provides a minimal, reproducible Linux image with exactly the kernel modules and userspace packages needed (SocketCAN, libcamera, I2C drivers) — nothing more.

3. **libcsp** runs inside a custom `CspBridge` F Prime component, providing the translation between MCU CSP traffic and the F Prime component graph.

4. **fprime-gds** provides an integrated ground data system — no separate ground station tool needed.

```mermaid
graph TD
    subgraph DECISION["SELECTED ARCHITECTURE"]
        subgraph FPRIME["NASA F Prime v4.1.1"]
            CSP_BR["CspBridge<br>CSP ↔ F' ports"]
            BAC_HK["HkCollector<br>Housekeeping"]
            BAC_CAM["CamCapture<br>Camera"]
            FW_COMP["CmdDisp · TlmSend<br>Health · FileDown/Up<br>RateGroups · CmdSeq"]
            FRAMER["FrameAccumulator /<br>FprimeDeframer"]
        end

        subgraph GDS["GROUND SYSTEM"]
            FPGDS["fprime-gds<br>(integrated)"]
        end

        subgraph YOCTO["Yocto Linux (ARM64)"]
            SOCKETCAN["SocketCAN<br>mcp251xfd"]
            LIBCAMERA["libcamera<br>CSI"]
            I2CDRV["I2C drivers<br>INA260 · BNO086"]
        end

        subgraph LIBCSP_LAYER["libcsp"]
            CSP_LIB["CSP Router<br>CAN interface"]
        end
    end

    CSP_BR & BAC_HK & BAC_CAM --> FW_COMP
    FW_COMP --> FRAMER --> FPGDS
    CSP_BR --> CSP_LIB
    CSP_LIB --> SOCKETCAN
    BAC_CAM --> LIBCAMERA
    BAC_HK --> I2CDRV

    style FPRIME fill:#4a90d9,stroke:#2c5f8a,color:#fff
    style GDS fill:#8e6bb5,stroke:#5e3d85,color:#fff
    style YOCTO fill:#555,stroke:#333,color:#fff
    style LIBCSP_LAYER fill:#5ba55b,stroke:#3a7a3a,color:#fff
```

**Rationale summary:**

| Factor | Decision Driver |
|--------|----------------|
| This CubeSat **will fly** | Flight heritage matters — F Prime flew on Mars (Ingenuity), ISS, and lunar missions |
| NET 2035 | 9-year timeline requires institutional backing — F Prime has NASA JPL |
| Community project | Contributors need good documentation — F Prime has intuitive FPP, active Discord, university programs |
| Raspberry Pi support | F Prime has Tier 1 RPi support; cFS requires community workarounds |
| Integrated ground system | fprime-gds eliminates separate ground station development |
| CSP bridge cost | One-time ~500-800 LOC implementation, comparable for both cFS and F Prime |
| Ready-made services | Both cFS and F Prime provide complete flight services |
| Lower learning curve | FPP is more approachable than cFS concepts (MIDs, tables, OSAL) |
| Contributor availability | A community member with F Prime experience has volunteered to help |

**Why F Prime over cFS:**

Both cFS and F Prime are excellent, NASA-backed flight software frameworks with complete services and institutional maintenance. The deciding factors favoring F Prime were:

1. **Tier 1 Raspberry Pi support** — F Prime treats RPi as a first-class target. cFS requires community build scripts and PSP configuration.
2. **Integrated ground system** — fprime-gds provides commanding, telemetry, events, and file transfer out of the box. cFS requires separate ground tools (COSMOS, OpenC3, or custom).
3. **Lower barrier to entry** — FPP is more intuitive than cFS's message ID / table / startup script paradigm. For a community project with varying contributor experience levels, this matters.
4. **Community champion** — having a contributor with F Prime experience de-risks the integration phase.
5. **Modern heritage** — Ingenuity (Mars, 2021), ASTROBEE (ISS), CADRE (Moon, 2025) demonstrate F Prime on recent, high-profile missions.

---

## 6. Architecture Decision — Component Selection

### 6.1 Flight Software Framework: NASA F Prime

| Decision | Use NASA F Prime v4.1.1 as the SBC flight software framework |
|----------|--------------------------------------------------------------|
| **Alternatives considered** | NASA cFS, Yocto + libcsp (custom daemons), KubOS / Cube-OS |
| **Key factors** | Tier 1 RPi support, integrated ground system, lower learning curve, contributor availability |
| **Trade-off accepted** | Slightly smaller heritage portfolio than cFS + CSP bridge effort, in exchange for better RPi support, integrated ground tools, and more accessible framework |
| **Submodule** | nasa/fprime v4.1.1 (single submodule) |

### 6.2 Linux Distribution: Yocto

| Decision | Use Yocto Project with meta-raspberrypi for the CM5 Linux image |
|----------|------------------------------------------------------------------|
| **Alternatives considered** | Raspberry Pi OS (Debian), Buildroot, Ubuntu Core |
| **Key factors** | Reproducible builds, minimal footprint, official CM5 support, flight-appropriate |
| **Trade-off accepted** | Higher initial setup complexity than Raspberry Pi OS, in exchange for a minimal, deterministic, security-hardened image |
| **BSP layer** | `meta-bac` — machine definition, kernel configs, F Prime and libcsp recipes |

**Why not Raspberry Pi OS (Debian)?**
- Includes hundreds of unnecessary packages (desktop, networking services, package managers)
- Non-deterministic builds — apt updates can change the image between builds
- Not appropriate for a flight system where every byte should be accounted for

**Why not Buildroot?**
- Viable alternative, but Yocto has a larger ecosystem, better CM5 support via `meta-raspberrypi`, and is used in more aerospace and embedded production systems

### 6.3 CSP Bridge Architecture

| Decision | Implement CSP ↔ F Prime bridge as a custom component (`CspBridge`) |
|----------|----------------------------------------------------------------------|
| **Alternatives considered** | External daemon with IPC, kernel module, framework modification |
| **Key factors** | Clean separation, standard F Prime component lifecycle, no framework modifications |
| **Implementation** | Active component with two tasks: (1) main task processes commands from CmdDispatcher, (2) child task (`Os::Task`) blocking on `csp_accept()` |

The bridge translates between two message domains:

| Direction | Source | Translation | Destination |
|-----------|--------|-------------|-------------|
| MCU → SBC | CSP packet (port-addressed) | Deserialize → typed F Prime port call | F Prime component (via port connections) |
| SBC → MCU | F Prime port call | Serialize as CSP packet | CSP packet via SocketCAN |

Port-to-component mapping is configured at compile time using FPP-modeled ports and definitions from `shared/include/bac/`.

### 6.4 Yocto BSP Layer: meta-bac

The `meta-bac` layer provides everything needed to build a bootable, updatable
CM5 image with F Prime:

| Component | Recipe / Config | Purpose |
|-----------|-----------------|---------|
| Machine definition | `bac-cm5-carrier.conf` | Hardware features, kernel modules, DT overlays |
| Kernel: CAN | `bac-can.cfg` | `CONFIG_CAN_MCP251XFD=m`, SocketCAN stack |
| Kernel: sensors | `bac-sensors.cfg` | `CONFIG_SENSORS_INA2XX=m` (INA260 on v1r1; v2r1 → INA228, bac-hardware #44), I2C bus |
| Kernel: camera | `bac-camera.cfg` | `CONFIG_VIDEO_BCM2835_UNICAM=m`, V4L2 |
| Kernel: SquashFS | `squashfs.cfg` | `CONFIG_SQUASHFS`, so RAUC can mount plain bundles |
| F Prime | `bac-fprime` (#77) | Packages the prebuilt aarch64 BacSbc binary, autostarts via `bac-sbc.service` |
| Networking | `bac-net` (#78) | static IP (eth0), WiFi (wlan0), can0 bring-up via systemd-networkd |
| OTA | `rauc-rpi` + `bac-update-bundle` (#84) | RAUC A/B OTA with a custom Raspberry Pi firmware/tryboot backend |

> **libcsp:** no longer a Yocto recipe (the earlier `libcsp_git.bb` was removed
> in #75). libcsp (CSP v2, pinned `aceef30a`) is now a West module at
> `modules/lib/libcsp` and is cross-compiled and **statically linked** into the
> BacSbc binary, which `bac-fprime` then packages. See SDD-001 §10 and
> `large-node/fprime/README.md`.

> **Boot / OTA:** the image boots via the Raspberry Pi firmware bootloader (U-Boot
> does not work on the BCM2712/CM5) and updates A/B with RAUC + tryboot and
> automatic rollback. Full design in SDD-001 §10 and `recipes-bac/rauc-rpi/README.md`.

---

## 7. Implementation Roadmap

| Phase | Description | Status |
|-------|-------------|--------|
| **Phase 0** | F Prime scaffold — component FPP models, C++ scaffolds, project build | ✅ Complete |
| **Phase 1** | Native F Prime build — compile and run on x86_64 host with fprime-gds | ✅ Complete (12/12 tests) |
| **Phase 2** | CspBridge — libcsp v2 (static) + SocketCAN | ✅ Complete (#75) |
| **Phase 3** | Yocto image — aarch64 meta-bac image boots the CM5 | ✅ Complete (#76, #79) |
| **Phase 4** | End-to-end test — STM32 MCU ↔ CAN ↔ CM5 SBC | ⏳ Blocked: `can0` does not probe on the CM5 yet (#71) |
| **Phase 5** | HkCollector — local sensors (current monitor + IMU) | ⏳ Partial: INA260 via `ina2xx`; the **BNO086** IMU is read by an F´ component (CEVA SH-2), `bno055` autoload dropped. v2r1 keeps the BNO086 (SPI/UART) and moves current sensing to INA228 (#44) |
| **Phase 6** | CamCapture — CSI camera capture via libcamera | ⏳ TBD |
| **Phase 7** | fprime-gds — ground telemetry and commanding | ✅ Complete (#82) |
| **Phase 8** | OTA — RAUC A/B rootfs + rollback (firmware/tryboot) | ✅ Complete (#84, validated on CM5) |

---

## Appendix A — F Prime Component Architecture

The BAC SBC runs 3 custom F Prime components plus ~16 framework components:

**BAC custom components:**

| Component | Type | Priority | Stack | Role |
|-----------|------|----------|-------|------|
| `CspBridge` | Active | 40 | 64 KiB | CSP ↔ F Prime bridge (libcsp + SocketCAN) |
| `HkCollector` | Active | 50 | 32 KiB | Housekeeping collection (I2C + MCU HK) |
| `CamCapture` | Active | 90 | 64 KiB | Camera capture (libcamera CSI) |

**Priority rationale:**
- `CspBridge` (40) — highest BAC priority because all MCU communication depends on it. A delayed bridge means delayed telemetry and missed commands.
- `HkCollector` (50) — must run frequently to capture sensor data and forward MCU heartbeats.
- `CamCapture` (90) — lowest priority because image capture is bulk data, not time-critical. Must not interfere with communication or housekeeping.

**Component base ID allocation:**

| Base ID | Component | Type |
|---------|-----------|------|
| `0x0100` — `0x1000` | Framework components | See SDD-001 §5 |
| `0x1100` | CspBridge | BAC custom |
| `0x1200` | HkCollector | BAC custom |
| `0x1300` | CamCapture | BAC custom |

---

## Appendix B — Rejected Alternatives

### B.1 NASA cFS (Core Flight System)

**Previously selected (v0.1.0), replaced by F Prime (v0.2.0).** cFS remains an excellent flight software framework with unmatched heritage breadth. It was replaced because F Prime offers better Raspberry Pi support (Tier 1 vs community), an integrated ground system (fprime-gds vs external tools), a lower learning curve (FPP vs cFE concepts), and an available community contributor with F Prime experience. The CSP bridge effort is comparable for both frameworks.

cFS remains a valid fallback if F Prime proves unsuitable during integration.

### B.2 KubOS / Cube-OS

**Rejected** due to sustainability risk. The original company (Kubos Corporation) is defunct. The Preservation Group has limited resources and no institutional backing. Depending on volunteer-maintained software for a flight mission launching in 2035 is an unacceptable programmatic risk.

Additionally, the GraphQL API layer adds unnecessary complexity for an embedded CubeSat system where simple message passing (cFS SB) is more appropriate.

### B.3 Custom Yocto + libcsp (No Framework)

**Rejected** as the primary approach due to the scope of required flight services. Building scheduling, telemetry storage, FDIR, file transfer, event logging, and command dispatch from scratch represents a multi-year development effort for a community project — and every custom service is unvalidated.

However, Yocto itself is **adopted** as the Linux distribution layer underneath F Prime. libcsp is **adopted** as the CAN communication library inside the `CspBridge` component. The rejection is of the "no framework" approach, not of the individual components.

### B.4 Raspberry Pi OS (Debian)

**Not formally evaluated** as a flight software platform. Standard desktop Linux distributions include hundreds of unnecessary packages, do not produce reproducible builds, and are not appropriate for a flight system. Yocto provides a deterministic, minimal alternative.

### B.5 FreeRTOS on CM5

**Not evaluated.** The CM5 runs a quad-core Cortex-A76 at 2.4 GHz — a full Linux application processor. Running an RTOS designed for microcontrollers would waste the CM5's capabilities and eliminate access to the Linux driver ecosystem (SocketCAN, libcamera, I2C subsystem).

---

## Appendix C — References

| ID | Reference |
|----|-----------|
| R1 | NASA cFS GitHub — https://github.com/nasa/cFS |
| R2 | NASA Pi-Sat project — https://partnerships.gsfc.nasa.gov/celebrate-pi-day-with-nasa-goddard-and-discover-pi-sat/ |
| R3 | cFS on Raspberry Pi — https://github.com/pstakem/cFE-Cfs-on-Pi |
| R4 | KubOS Preservation Group — https://kubos-preservation-group.github.io/ |
| R5 | Cube-OS — https://github.com/Cube-OS |
| R6 | libcsp — https://github.com/libcsp/libcsp |
| R7 | Yocto meta-raspberrypi — https://github.com/agherzan/meta-raspberrypi |
| R8 | Buildroot for RPi — https://dev.to/pfs/custom-linux-image-for-raspberry-pi-5-a-guide-with-buildroot-bp3 |
| R9 | Yocto Project for CM5 — https://www.designnews.com/embedded-systems/mastering-custom-linux-for-raspberry-pi-5-a-yocto-project-guide-part-2 |
| R10 | NASA F Prime GitHub — https://github.com/nasa/fprime |
| R11 | F Prime Documentation — https://nasa.github.io/fprime/ |
| R12 | Mars Ingenuity Helicopter — https://mars.nasa.gov/technology/helicopter/ |
| R13 | fprime-gds Ground Data System — https://github.com/fprime-community/fprime-gds |

---

## Appendix D — Revision History

| Version | Date | Author | Changes |
|---------|------|--------|---------|
| 0.1.0 | 2026-03-04 | Gui (community) | Initial draft — platform evaluation and architecture selection |
| 0.2.0 | 2026-03-04 | Gui (community) | Added F Prime (§3.4), changed recommendation from cFS to F Prime (§5), updated architecture decisions (§6), moved cFS to rejected alternatives (§B.1) |
| 0.2.1 | 2026-03-07 | Gui (community) | Updated roadmap (Phase 0-1 complete), updated v4 component names in diagrams |
| 0.3.0 | 2026-06-09 | Gui (community) | Decision implemented: updated §6.4 meta-bac (libcsp now a West module + static link per #75, added bac-net/bac-fprime/RAUC rows, boot/OTA note) and §7 roadmap (Phases 2-3/7 complete #75/#76/#79/#82, Phase 4 blocked on can0 #71, added Phase 8 RAUC OTA #84) |
| 0.3.1 | 2026-06-12 | Gui (community) | Folded in the v2r1 carrier peripheral decisions: IMU BNO086 → BNO055 over UART (#45), current sensing INA260 → INA228 + 20 mΩ shunt (#44), MCP251863 CAN unchanged (#46). Updated §2 hardware table, §6.4 sensors and §7 Phase 5 |
| 0.3.2 | 2026-06-13 | Gui (community) | Reversed the IMU portion of 0.3.1: **keep the BNO086** (active vs NRND BNO055, stronger SH-2 fusion, mag-independent modes for detumble), read via an F´ component using CEVA's SH-2 driver, moved to SPI/UART. INA228 and MCP251863 decisions unchanged. Refs #86 |
