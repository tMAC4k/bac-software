# BAC-SBC-SDD-001 — SBC Software Design Description

**Document ID:** BAC-SBC-SDD-001
**Version:** 0.5.0 (Draft)
**Date:** 2026-03-07
**Status:** Draft — Phase 1 Complete (native build + fprime-gds validated)
**License:** CC BY-SA 4.0

---

## Table of Contents

1. [Purpose](#1-purpose)
2. [Hardware Context](#2-hardware-context)
3. [Software Stack](#3-software-stack)
4. [F Prime Component Descriptions](#4-f-prime-component-descriptions)
5. [Component Base ID Allocation](#5-component-base-id-allocation)
6. [Topology Connections](#6-topology-connections)
7. [Data Flow](#7-data-flow)
8. [Shared Headers](#8-shared-headers)
9. [Ground Interface](#9-ground-interface)
10. [Open Items](#10-open-items)
- [Appendix A — Revision History](#appendix-a--revision-history)

---

## 1. Purpose

This document describes the software architecture of the Single Board Computer
(SBC) subsystem of the BAC CubeSat. The SBC runs NASA F Prime (v4.x) on a minimal
Yocto Linux image on the Raspberry Pi CM5 carrier board.

## 2. Hardware Context

| Component | Part | Interface | I2C Address |
|-----------|------|-----------|-------------|
| Processor | Raspberry Pi CM5 (BCM2712, Cortex-A76 × 4, 2.4 GHz) | — | — |
| CAN controller | MCP251863T-H/SS | SPI0, GPIO25 (INT) | — |
| IMU | BNO086 | I2C bus 1 | 0x4A |
| Current monitor (main) | INA260 | I2C bus 1 | 0x40 |
| Current monitor (aux) | INA260 | I2C bus 1 | 0x41 |
| Camera 0 | CSI (payload) | MIPI CSI-2 | — |
| Camera 1 | CSI (star tracker) | MIPI CSI-2 | — |
| Storage | eMMC / SD | — | — |

I2C addresses are defined in `shared/include/bac/i2c_addrs.h` and must match
the carrier board schematic (bac-hardware).

## 3. Software Stack

```
┌─────────────────────────────────────┐
│  BAC F' Components (CspBridge,      │
│  HkCollector, CamCapture)           │
├─────────────────────────────────────┤
│  F Prime v4 Subtopologies           │
│  (CdhCore, ComFprime, FileHandling) │
├─────────────────────────────────────┤
│  F Prime OS Layer (POSIX)           │
├─────────────────────────────────────┤
│  Yocto Linux 6.x (ARM64)            │
│  SocketCAN │ libcamera │ I2C │ SPI  │
├─────────────────────────────────────┤
│  BCM2712 Hardware                    │
└─────────────────────────────────────┘
```

## 4. F Prime Component Descriptions

### 4.1 CspBridge (Priority 40)

Bridges CubeSat Space Protocol traffic between the CAN bus (MCU nodes)
and the F Prime component framework. Uses libcsp with SocketCAN backend.

- **RX path**: child task (`Os::Task`) blocks on `csp_accept()` → route by CSP port → deserialize → log/forward
- **TX path**: `sendCspPacket()` → `csp_connect()` → `csp_send()` via SocketCAN
- **Packet routing**: switch on destination port — heartbeat (13), HK (10), FDIR (14), power alert (17)
- **FDIR**: tracks per-node heartbeat sequence numbers; emits NODE_LOST event on timeout
- **Conditional compilation**: `BAC_HAS_LIBCSP` guard — stub mode for native x86 builds
- **Stack size**: 64 KiB (handles libcsp worker thread)
- **FPP model**: commands (NOOP, RESET_COUNTERS), telemetry (rxCount, txCount, errCount, lastRxNode), events (CONNECTED, DISCONNECTED, PACKET_RX, PACKET_TX, ERROR, NODE_LOST), ports (schedIn, pingIn/pingOut)

### 4.2 HkCollector (Priority 50)

Collects housekeeping telemetry from:
- Local I2C sensors: INA260 × 2 (voltage, current, power), BNO086 (orientation, temp)
- MCU heartbeats and HK packets (forwarded by CspBridge)

Scheduled by the 1 Hz rate group. Publishes telemetry channels for downlink.

- **INA260 reads**: Linux I2C userspace API (`/dev/i2c-N`), registers 0x01 (current, 1.25 mA/LSB), 0x02 (voltage, 1.25 mV/LSB), 0x03 (power, 10 mW/LSB)
- **BNO086**: SH-2 protocol over I2C — driver selection is an open item (HID vs custom I2C)
- **Conditional compilation**: `__linux__` guard for I2C syscalls
- **FPP model**: commands (NOOP, RESET, POLL_SENSORS), telemetry (mainVoltage/Current/Power, auxVoltage/Current/Power, imuQuat[W/X/Y/Z], imuTemp, mcuHbCount), events (SENSOR_READ_OK, SENSOR_READ_FAIL, MCU_HEARTBEAT_RX), ports (schedIn, pingIn/pingOut)

### 4.3 CamCapture (Priority 90)

Captures images from dual CSI cameras via libcamera. Triggered by ground
command or scheduled by the 0.1 Hz rate group.

- Stores images to `/cf/images/` as RAW sensor data
- Filename convention: `cam<id>_<epoch>_<seq>.raw`
- Creates storage directory on init if it does not exist
- Conditional compilation: `BAC_HAS_LIBCAMERA` guard
- Lower priority to avoid interfering with time-critical tasks
- **FPP model**: commands (CAPTURE, SET_CAMERA), telemetry (captureCount, lastCaptureTime, lastFileSize), events (CAPTURE_START, CAPTURE_COMPLETE, CAPTURE_FAIL), ports (schedIn, pingIn/pingOut)

### 4.4 Framework Components (via Subtopologies)

F Prime v4 provides reusable subtopologies that bundle related framework
components. The BacSbc deployment imports three subtopologies:

| Subtopology | Components Provided | Purpose |
|-------------|-------------------|---------|
| Svc.CdhCore | CommandDispatcher, CmdSequencer, EventManager, TlmSend, Health, ChronoTime, RateGroupDriver, RateGroups | Core C&DH services |
| Svc.ComFprime | FrameAccumulator, FprimeDeframer, FprimeRouter | Ground comm framing/deframing |
| Svc.FileHandling | FileDownlink, FileUplink, FileManager | On-board file operations |

Pattern specifiers auto-wire command, event, telemetry, time, and health
connections for all components (both subtopology-provided and custom).

## 5. Component Base ID Allocation

| Base ID | Component | Type |
|---------|-----------|------|
| (subtopology-managed) | CdhCore instances | Framework |
| (subtopology-managed) | ComFprime instances | Framework |
| (subtopology-managed) | FileHandling instances | Framework |
| 0x1100 | CspBridge | BAC custom |
| 0x1200 | HkCollector | BAC custom |
| 0x1300 | CamCapture | BAC custom |

Framework component base IDs are managed internally by the subtopologies
and do not need explicit allocation.

## 6. Topology Connections

The deployment topology (`topology.fpp`) uses v4 subtopology imports and
pattern specifiers to define connections:

| Mechanism | Description |
|-----------|-------------|
| Pattern: command | Auto-wires command dispatch for all registered components |
| Pattern: event | Auto-wires event routing to EventManager |
| Pattern: telemetry | Auto-wires telemetry routing to TlmSend |
| Pattern: time | Auto-wires time source (ChronoTime) for all components |
| Pattern: health | Auto-wires health ping for all active components |
| Explicit: RateGroups | Connects rate group driver → rate groups → scheduled components |
| Explicit: Health | Connects health pings for BAC custom components (cspBridge, hkCollector, camCapture) |

Rate group schedule:
- **1 Hz**: hkCollector, cspBridge, health, fileDownlink, tlmSend
- **0.1 Hz**: camCapture

## 7. Data Flow

```
MCU-1 ──CAN──→ MCP251863 ──SPI──→ SocketCAN ──→ libcsp ──→ CspBridge
                                                                │
                                                    F Prime Component Graph
                                                                │
                              ┌──────────────┬──────────────┬───┘
                              ▼              ▼              ▼
                         HkCollector    CamCapture    ComFprime ──→ fprime-gds
```

## 8. Shared Headers

All CSP protocol definitions are in `shared/include/bac/`:

| Header | Contents |
|--------|----------|
| `node_ids.h` | CSP node addresses (SBC=1, MCU1=2, MCU2=3, EPS=4, GND=16) |
| `csp_ports.h` | CSP port assignments (HK=10, CMD=11, TLM=12, HB=13, FDIR=14, FILE=15, TIME=16, PWR_ALERT=17) |
| `msg_defs.h` | Packed message structs (heartbeat 11B, basic HK 23B, full MCU HK 64B, FDIR 12B, time 10B, power alert 10B, telecommand 20B), enums |
| `i2c_addrs.h` | I2C device addresses (INA260 main 0x40, aux 0x41, BNO086 0x4A) and register addresses |

## 9. Ground Interface

F Prime provides an integrated ground data system (fprime-gds) that
connects to the deployment via the ComFprime subtopology components.

- **Uplink**: fprime-gds → FprimeDeframer → FprimeRouter → CommandDispatcher → target component
- **Downlink**: TlmSend/EventManager → FrameAccumulator → fprime-gds
- **File transfer**: FileUplink/FileDownlink ↔ fprime-gds file browser

The deployment uses `fprime` framing (not the default `space-packet-space-data-link`).
Launch GDS with: `fprime-gds --framing-selection fprime`

## 10. Open Items

- [ ] BNO086 Linux driver selection (HID vs custom I2C via SH-2 protocol)
- [ ] Image format and compression strategy for CamCapture
- [ ] FDIR behavior when CspBridge loses CAN connectivity (NODE_LOST event exists, autonomous safing TBD)
- [ ] Watchdog timer configuration for F Prime process
- [ ] fprime-gds transport selection (TCP vs serial for ground link)
- [ ] INA260 and BNO086 I2C addresses — verify against carrier board schematic
- [ ] CspBridge → HkCollector data forwarding (typed F Prime port for MCU HK packets)
- [ ] Validate v4 subtopology names and accessor syntax (Svc.CdhCore, Svc.ComFprime, etc.)
- [ ] Validate autocoded function API (configureTopology, setBaseIds, etc.)

---

## Appendix A — Revision History

| Version | Date | Author | Changes |
|---------|------|--------|---------|
| 0.1.0 | 2026-03-04 | Gui (community) | Initial draft — component descriptions and topology |
| 0.2.0 | 2026-03-04 | Gui (community) | Added shared headers section, data flow diagram |
| 0.3.0 | 2026-03-05 | Gui (community) | Added hardware context table, I2C address references |
| 0.4.0 | 2026-03-06 | Gui (community) | Migrated to F Prime v4 patterns — subtopologies, v4 component names, pattern specifiers |
| 0.5.0 | 2026-03-07 | Gui (community) | Phase 1 validated (native build + fprime-gds, 12/12 tests). Added ToC, header fields, framing note, revision history |
