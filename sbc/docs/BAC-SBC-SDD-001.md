# BAC-SBC-SDD-001 — SBC Software Design Description

| Field | Value |
|-------|-------|
| **Document ID** | BAC-SBC-SDD-001 |
| **Version** | 0.2.0 (draft) |
| **Status** | Scaffold |

## 1. Purpose

This document describes the software architecture of the Single Board Computer
(SBC) subsystem of the BAC CubeSat. The SBC runs NASA F Prime on a minimal
Yocto Linux image on the Raspberry Pi CM5 carrier board.

## 2. Hardware Context

| Component | Part | Interface |
|-----------|------|-----------|
| Processor | Raspberry Pi CM5 (BCM2712, Cortex-A76 × 4, 2.4 GHz) | — |
| CAN controller | MCP251863T-H/SS | SPI0, GPIO25 (INT) |
| IMU | BNO086 | I2C |
| Current monitor (main) | INA260 | I2C |
| Current monitor (aux) | INA260 | I2C |
| Camera 0 | CSI (payload) | MIPI CSI-2 |
| Camera 1 | CSI (star tracker) | MIPI CSI-2 |
| Storage | eMMC / SD | — |

## 3. Software Stack

```
┌─────────────────────────────────────┐
│  BAC F' Components (CspBridge,      │
│  HkCollector, CamCapture)           │
├─────────────────────────────────────┤
│  F Prime Framework Components       │
│  (CmdDisp, TlmChan, ActiveLogger,  │
│  FileDownlink, Health, RateGroups)  │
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

- **RX path**: child task blocks on `csp_accept()` → deserialize → F Prime port call
- **TX path**: F Prime port call → serialize → `csp_send()` via SocketCAN
- **Stack size**: 64 KiB (handles libcsp worker thread)
- **FPP model**: commands (NOOP, RESET_COUNTERS), telemetry (rxCount, txCount, errCount, lastRxNode), events (CONNECTED, DISCONNECTED, PACKET_RX, PACKET_TX, ERROR)

### 4.2 HkCollector (Priority 50)

Collects housekeeping telemetry from:
- MCU heartbeats and HK packets (forwarded by CspBridge)
- Local I2C sensors: INA260 × 2 (voltage, current, power), BNO086 (orientation, temp)

Scheduled by the 1 Hz rate group. Publishes telemetry channels for downlink.

- **FPP model**: commands (NOOP, RESET, POLL_SENSORS), telemetry (mainVoltage/Current/Power, auxVoltage/Current/Power, imuQuat[W/X/Y/Z], imuTemp, mcuHbCount), events (SENSOR_READ_OK, SENSOR_READ_FAIL, MCU_HEARTBEAT_RX)

### 4.3 CamCapture (Priority 90)

Captures images from dual CSI cameras via libcamera. Triggered by ground
command or scheduled by the 0.1 Hz rate group.

- Stores images to `/cf/images/`
- Lower priority to avoid interfering with time-critical tasks
- **FPP model**: commands (CAPTURE, SET_CAMERA), telemetry (captureCount, lastCaptureTime, lastFileSize), events (CAPTURE_START, CAPTURE_COMPLETE, CAPTURE_FAIL)

### 4.4 Framework Components

| Component | Source | Purpose |
|-----------|--------|---------|
| CmdDispatcher | F Prime | Routes commands to target components |
| CmdSequencer | F Prime | Executes stored command sequences |
| ActiveLogger | F Prime | Collects and stores events |
| PassiveTextLogger | F Prime | Human-readable event text output |
| TlmChan | F Prime | Collects and buffers telemetry channels |
| FileDownlink | F Prime | Transfers files to ground station |
| FileUplink | F Prime | Receives files from ground station |
| FileManager | F Prime | On-board file management operations |
| Health | F Prime | Component health monitoring (FDIR) |
| RateGroupDriver | F Prime | Drives rate groups from timer tick |
| ActiveRateGroup (×2) | F Prime | 1 Hz (HK), 0.1 Hz (camera) task groups |
| PosixTime | F Prime | System time source (POSIX clock) |
| LinuxTimer | F Prime | Timer tick generation on Linux |
| Framer / Deframer | F Prime | Ground communication framing |

## 5. Component Base ID Allocation

| Base ID | Component | Type |
|---------|-----------|------|
| 0x0100 | CmdDispatcher | Framework |
| 0x0200 | CmdSequencer | Framework |
| 0x0300 | ActiveLogger | Framework |
| 0x0400 | PassiveTextLogger | Framework |
| 0x0500 | TlmChan | Framework |
| 0x0600 | FileDownlink | Framework |
| 0x0700 | FileUplink | Framework |
| 0x0800 | FileManager | Framework |
| 0x0900 | Health | Framework |
| 0x0A00 | RateGroupDriver | Framework |
| 0x0B00 | ActiveRateGroup (1 Hz) | Framework |
| 0x0C00 | ActiveRateGroup (0.1 Hz) | Framework |
| 0x0D00 | PosixTime | Framework |
| 0x0E00 | LinuxTimer | Framework |
| 0x0F00 | Framer | Framework |
| 0x1000 | Deframer | Framework |
| 0x1100 | CspBridge | BAC custom |
| 0x1200 | HkCollector | BAC custom |
| 0x1300 | CamCapture | BAC custom |

## 6. Data Flow

```
MCU-1 ──CAN──→ MCP251863 ──SPI──→ SocketCAN ──→ libcsp ──→ CspBridge
                                                                │
                                                    F Prime Component Graph
                                                                │
                              ┌──────────────┬──────────────┬───┘
                              ▼              ▼              ▼
                         HkCollector    CamCapture      Framer ──→ fprime-gds
```

## 7. Ground Interface

F Prime provides an integrated ground data system (fprime-gds) that
connects to the deployment via the Framer/Deframer components. This
replaces the cFS ci_lab/to_lab pattern with a native ground tool.

- **Uplink**: fprime-gds → Deframer → CmdDispatcher → target component
- **Downlink**: TlmChan/ActiveLogger → Framer → fprime-gds
- **File transfer**: FileUplink/FileDownlink ↔ fprime-gds file browser

## 8. Open Items

- [ ] CSP node address for SBC: currently `BAC_NODE_SBC = 1` (shared/include/bac/node_ids.h)
- [ ] BNO086 Linux driver selection (HID vs custom I2C)
- [ ] Image format and compression strategy for CamCapture
- [ ] FDIR behavior when CspBridge loses CAN connectivity
- [ ] Watchdog timer configuration for F Prime process
- [ ] fprime-gds transport selection (TCP vs serial for ground link)
