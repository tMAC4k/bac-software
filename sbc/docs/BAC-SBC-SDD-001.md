# BAC-SBC-SDD-001 — SBC Software Design Description

| Field | Value |
|-------|-------|
| **Document ID** | BAC-SBC-SDD-001 |
| **Version** | 0.1.0 (draft) |
| **Status** | Scaffold |

## 1. Purpose

This document describes the software architecture of the Single Board Computer
(SBC) subsystem of the BAC CubeSat. The SBC runs NASA cFS on a minimal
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
│  BAC cFS Apps (csp_bridge, bac_hk,  │
│  bac_cam, ci_lab, to_lab, sch_lab)  │
├─────────────────────────────────────┤
│  cFE Services (ES, SB, EVS, TBL,   │
│  TIME)                              │
├─────────────────────────────────────┤
│  OSAL (POSIX)  │  PSP (Linux)       │
├─────────────────────────────────────┤
│  Yocto Linux 6.x (ARM64)            │
│  SocketCAN │ libcamera │ I2C │ SPI  │
├─────────────────────────────────────┤
│  BCM2712 Hardware                    │
└─────────────────────────────────────┘
```

## 4. cFS Application Descriptions

### 4.1 csp_bridge (Priority 40)

Bridges CubeSat Space Protocol traffic between the CAN bus (MCU nodes)
and the cFS Software Bus. Uses libcsp with SocketCAN backend.

- **RX path**: `csp_accept()` → deserialize → `CFE_SB_TransmitMsg()`
- **TX path**: `CFE_SB_ReceiveBuffer()` → serialize → `csp_send()`
- **Stack size**: 32 KiB (handles libcsp worker thread)

### 4.2 bac_hk (Priority 50)

Collects housekeeping telemetry from:
- MCU heartbeats and HK packets (via SB, forwarded by csp_bridge)
- Local I2C sensors: INA260 × 2 (voltage, current, power), BNO086 (orientation, temp)

Publishes consolidated `BAC_HK_TlmPkt_t` on SB for downlink.

### 4.3 bac_cam (Priority 90)

Captures images from dual CSI cameras via libcamera. Triggered by ground
command or scheduled by sch_lab.

- Stores images to `/cf/images/` (cFE virtual filesystem)
- Publishes `BAC_CAM_ImgMeta_t` (filename, size, timestamp) on SB
- Lower priority to avoid interfering with time-critical tasks

## 5. Message ID Allocation

| MID | Direction | App | Description |
|-----|-----------|-----|-------------|
| 0x1900 | CMD | csp_bridge | Commands |
| 0x1901 | CMD | csp_bridge | Send HK request |
| 0x0900 | TLM | csp_bridge | HK telemetry |
| 0x1910 | CMD | bac_hk | Commands |
| 0x1911 | CMD | bac_hk | Send HK request |
| 0x0910 | TLM | bac_hk | HK telemetry |
| 0x1920 | CMD | bac_cam | Commands |
| 0x1921 | CMD | bac_cam | Send HK request |
| 0x0920 | TLM | bac_cam | Image metadata |

## 6. Data Flow

```
MCU-1 ──CAN──→ MCP251863 ──SPI──→ SocketCAN ──→ libcsp ──→ csp_bridge
                                                                │
                                                          cFS Software Bus
                                                                │
                              ┌──────────┬──────────┬───────────┘
                              ▼          ▼          ▼
                           bac_hk    bac_cam     to_lab ──→ Ground
```

## 7. Open Items

- [ ] CSP node address for SBC: currently `BAC_NODE_SBC = 1` (shared/include/bac/node_ids.h)
- [ ] MID allocation scheme needs review with Manuel
- [ ] BNO086 Linux driver selection (HID vs custom I2C)
- [ ] Image format and compression strategy for bac_cam
- [ ] FDIR behavior when csp_bridge loses CAN connectivity
- [ ] Watchdog timer configuration for cFS process
